/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The composite signals of the PPU, as look-up tables.  The PPU outputs a 12-phase square wave per color, so the signal of a
 *	9-bit PPU output index (emphasis, level, and color) at any moment depends only on the index and the phase modulo 12 (and, for PAL,
 *	on whether the scanline is even or odd).  There are 2 tables:  one shared by NTSC-M and NTSC-J and one shared by every PAL variant
 *	(PAL, Dendy, PAL-M, and PAL-N).  The values are the voltages of CUtilities::m_fNtscLevels and CUtilities::m_fPalLevels, before any
 *	normalization, so that every filter, the signal exporter, and audio interference can share them.
 */

#include "LSNPpuSignalTables.h"
#include "../Utilities/LSNUtilities.h"

namespace lsn {

	// == Members.
	/** The tables (CUtilities::m_fNtscLevels and CUtilities::m_fPalLevels are constant-initialized, so they are ready first). */
	CPpuSignalTables::LSN_TABLES CPpuSignalTables::m_tTables;

	CPpuSignalTables::LSN_TABLES::LSN_TABLES() {
		for ( size_t I = 0; I < LSN_INDICES; ++I ) {
			for ( uint32_t P = 0; P < LSN_PHASES; ++P ) {
				fNtsc[I][P] = fNtsc[I][P+LSN_PHASES] = ComputeSignal( uint16_t( I ), P, CUtilities::m_fNtscLevels, false );
				fPal[0][I][P] = fPal[0][I][P+LSN_PHASES] = ComputeSignal( uint16_t( I ), P, CUtilities::m_fPalLevels, true );
				fPal[1][I][P] = fPal[1][I][P+LSN_PHASES] = ComputeSignal( uint16_t( I ), P, CUtilities::m_fPalLevels, false );
			}
		}
		for ( size_t I = LSN_INDICES; I < LSN_ENTRIES; ++I ) {
			for ( uint32_t P = 0; P < LSN_PHASES; ++P ) {
				fNtsc[I][P] = fNtsc[I][P+LSN_PHASES] = ComputeSpecial( uint16_t( I ), P, false, false );
				fPal[0][I][P] = fPal[0][I][P+LSN_PHASES] = ComputeSpecial( uint16_t( I ), P, true, true );
				fPal[1][I][P] = fPal[1][I][P+LSN_PHASES] = ComputeSpecial( uint16_t( I ), P, true, false );
			}
		}
	}

	// == Functions.
	/**
	 * Computes the signal of an index at a phase (how the tables are built).
	 *
	 * \param _ui16Pixel The 9-bit PPU output index, or LSN_SYNC, LSN_BLANK, or LSN_BURST.
	 * \param _ui32Phase The phase, 0 to 11.
	 * \param _pfLevels The 16 output levels (CUtilities::m_fNtscLevels or CUtilities::m_fPalLevels).
	 * \param _bMirror If true, the colors are mirrored around color 5 (the phase alternation of the even scanlines of PAL).
	 * \return Returns the signal, in volts.
	 */
	float CPpuSignalTables::ComputeSignal( uint16_t _ui16Pixel, uint32_t _ui32Phase, const float * _pfLevels, bool _bMirror ) {
		if ( _ui16Pixel >= LSN_INDICES ) { return ComputeSpecial( _ui16Pixel, _ui32Phase, _pfLevels == CUtilities::m_fPalLevels, _bMirror ); }
		const uint32_t ui32Color = _ui16Pixel & 0x0F;
		const uint32_t ui32Level = (ui32Color >= 0xE) ? 1 : (_ui16Pixel >> 4) & 3;
		const uint32_t ui32Emphasis = (_ui16Pixel >> 6) & 7;
		auto aInColorPhase = [&]( uint32_t _ui32Color ) {
			const uint32_t ui32Phased = _bMirror ? (LSN_PHASES + 5 - _ui32Color) % LSN_PHASES : _ui32Color;
			return (ui32Phased + _ui32Phase) % LSN_PHASES < 6;
		};
		const uint32_t ui32Atten = ((ui32Color < 0xE) &&
			(((ui32Emphasis & 1) && aInColorPhase( 0xC )) ||
			((ui32Emphasis & 2) && aInColorPhase( 0x4 )) ||
			((ui32Emphasis & 4) && aInColorPhase( 0x8 )))) ? 8 : 0;
		const float fLow = _pfLevels[ui32Level+ui32Atten];
		const float fHigh = _pfLevels[4+ui32Level+ui32Atten];
		if ( ui32Color == 0 ) { return fHigh; }
		if ( ui32Color > 12 ) { return fLow; }
		return aInColorPhase( ui32Color ) ? fHigh : fLow;
	}

	/**
	 * Computes the signal of LSN_SYNC, LSN_BLANK, or LSN_BURST at a phase.
	 *
	 * \param _ui16Index LSN_SYNC, LSN_BLANK, or LSN_BURST.
	 * \param _ui32Phase The phase, 0 to 11.
	 * \param _bPal True for the PAL levels and burst, false for NTSC.
	 * \param _bMirror If true, the burst is mirrored around color 5 (the phase alternation of the even scanlines of PAL).
	 * \return Returns the signal.
	 */
	float CPpuSignalTables::ComputeSpecial( uint16_t _ui16Index, uint32_t _ui32Phase, bool _bPal, bool _bMirror ) {
		switch ( _ui16Index ) {
			case LSN_SYNC : { return _bPal ? m_fPalSync : m_fNtscSync; }
			case LSN_BURST : {
				const uint32_t ui32Color = _bPal ? 7 : 8;
				const uint32_t ui32Phased = _bMirror ? (LSN_PHASES + 5 - ui32Color) % LSN_PHASES : ui32Color;
				const bool bHigh = (ui32Phased + _ui32Phase) % LSN_PHASES < 6;
				if ( _bPal ) { return bHigh ? m_fPalBurstHigh : m_fPalBurstLow; }
				return bHigh ? m_fNtscBurstHigh : m_fNtscBurstLow;
			}
			default : { return _bPal ? m_fPalBlank : m_fNtscBlank; }
		}
	}

	/**
	 * Converts a run of table signals (volts) to a filter's range and adds noise, in 1 pass:
	 *	Signal * _fScale + Noise * _fNoiseScale + _fBias.  The signals are processed in groups of 16 (1 noise buffer), so the run is
	 *	rounded up to a multiple of 16.
	 *
	 * \param _pfSignals The first signal.
	 * \param _pfEnd The end of the signals.
	 * \param _fScale The scale applied to the signals.
	 * \param _fBias The bias added after scaling.
	 * \param _fNoiseScale The scale applied to the noise.
	 */
	void CPpuSignalTables::FinishSignals( float * _pfSignals, const float * _pfEnd, float _fScale, float _fBias, float _fNoiseScale ) {
		uint32_t & ui32ThreadRand = CUtilities::RandState();
		uint32_t ui32Rand = ui32ThreadRand;
#ifdef __AVX512F__
		if ( CUtilities::IsAvx512FSupported() ) {
			const __m512 vScale = _mm512_set1_ps( _fScale );
			const __m512 vBias = _mm512_set1_ps( _fBias );
			const __m512 vNoiseScale = _mm512_set1_ps( _fNoiseScale );
			while ( _pfSignals < _pfEnd ) {
				const __m512 vNoise = _mm512_add_ps( _mm512_mul_ps( _mm512_load_ps( CUtilities::m_fNoiseBuffers[LSN_NOISE_BUFFER( CUtilities::Rand( ui32Rand ) )] ), vNoiseScale ), vBias );
				_mm512_storeu_ps( _pfSignals, _mm512_add_ps( _mm512_mul_ps( _mm512_loadu_ps( _pfSignals ), vScale ), vNoise ) );
				_pfSignals += 16;
			}
			ui32ThreadRand = ui32Rand;
			return;
		}
#endif	// #ifdef __AVX512F__
#ifdef __AVX__
		if LSN_LIKELY( CUtilities::IsAvxSupported() ) {
			const __m256 vScale = _mm256_set1_ps( _fScale );
			const __m256 vBias = _mm256_set1_ps( _fBias );
			const __m256 vNoiseScale = _mm256_set1_ps( _fNoiseScale );
			while ( _pfSignals < _pfEnd ) {
				const float * pfNoise = CUtilities::m_fNoiseBuffers[LSN_NOISE_BUFFER( CUtilities::Rand( ui32Rand ) )];
				const __m256 vNoise0 = _mm256_add_ps( _mm256_mul_ps( _mm256_load_ps( pfNoise ), vNoiseScale ), vBias );
				const __m256 vNoise1 = _mm256_add_ps( _mm256_mul_ps( _mm256_load_ps( pfNoise + 8 ), vNoiseScale ), vBias );
				_mm256_storeu_ps( _pfSignals, _mm256_add_ps( _mm256_mul_ps( _mm256_loadu_ps( _pfSignals ), vScale ), vNoise0 ) );
				_mm256_storeu_ps( _pfSignals + 8, _mm256_add_ps( _mm256_mul_ps( _mm256_loadu_ps( _pfSignals + 8 ), vScale ), vNoise1 ) );
				_pfSignals += 16;
			}
			ui32ThreadRand = ui32Rand;
			return;
		}
#endif	// #ifdef __AVX__
#ifdef LSN_SSE4_1_OR_NEON
		if LSN_LIKELY( CUtilities::IsSse4OrNeonSupported() ) {
			const __m128 vScale = _mm_set1_ps( _fScale );
			const __m128 vBias = _mm_set1_ps( _fBias );
			const __m128 vNoiseScale = _mm_set1_ps( _fNoiseScale );
			while ( _pfSignals < _pfEnd ) {
				const float * pfNoise = CUtilities::m_fNoiseBuffers[LSN_NOISE_BUFFER( CUtilities::Rand( ui32Rand ) )];
				for ( size_t I = 0; I < 16; I += 4 ) {
					const __m128 vNoise = _mm_add_ps( _mm_mul_ps( _mm_load_ps( pfNoise + I ), vNoiseScale ), vBias );
					_mm_storeu_ps( _pfSignals + I, _mm_add_ps( _mm_mul_ps( _mm_loadu_ps( _pfSignals + I ), vScale ), vNoise ) );
				}
				_pfSignals += 16;
			}
			ui32ThreadRand = ui32Rand;
			return;
		}
#endif	// #ifdef LSN_SSE4_1_OR_NEON
		while ( _pfSignals < _pfEnd ) {
			const float * pfNoise = CUtilities::m_fNoiseBuffers[LSN_NOISE_BUFFER( CUtilities::Rand( ui32Rand ) )];
			for ( size_t I = 0; I < 16; ++I ) {
				_pfSignals[I] = _pfSignals[I] * _fScale + (pfNoise[I] * _fNoiseScale + _fBias);
			}
			_pfSignals += 16;
		}
		ui32ThreadRand = ui32Rand;
	}

}	// namespace lsn
