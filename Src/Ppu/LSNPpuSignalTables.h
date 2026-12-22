/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The composite signals of the PPU, as look-up tables.  The PPU outputs a 12-phase square wave per color, so the signal of a
 *	9-bit PPU output index (emphasis, level, and color) at any moment depends only on the index and the phase modulo 12 (and, for PAL,
 *	on whether the scanline is even or odd).  There are 2 tables:  one shared by NTSC-M and NTSC-J and one shared by every PAL variant
 *	(PAL, Dendy, PAL-M, and PAL-N).  The values are the voltages of CUtilities::m_fNtscLevels and CUtilities::m_fPalLevels, before any
 *	normalization, so that every filter, the signal exporter, and audio interference can share them.  After the 512 indices come 3 entries
 *	for the parts of a scanline that the PPU does not draw:  sync, blanking, and color burst (LSN_SYNC, LSN_BLANK, and LSN_BURST).
 *
 * Each entry holds 2 periods (24 signals), so the signals of a run starting at any phase are contiguous:  any run of up to 13 signals
 *	starting at phase P is entries P onward, with no wrapping and no division.  The 8 signals of an NTSC dot always start at phase 0, 4,
 *	or 8, so each entry is also the 3 runs of 8 signals of a dot, 16-byte aligned.  The tables are built once, before main(), so reading them
 *	needs no guard.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "../Utilities/LSNSse4Neon.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace lsn {

	/**
	 * Class CPpuSignalTables
	 * \brief The composite signals of the PPU, as look-up tables.
	 *
	 * Description: The composite signals of the PPU, as look-up tables.  The PPU outputs a 12-phase square wave per color, so the signal of
	 *	a 9-bit PPU output index (emphasis, level, and color) at any moment depends only on the index and the phase modulo 12 (and, for
	 *	PAL, on whether the scanline is even or odd).  There are 2 tables:  one shared by NTSC-M and NTSC-J and one shared by every PAL
	 *	variant (PAL, Dendy, PAL-M, and PAL-N).  The values are the voltages of CUtilities::m_fNtscLevels and CUtilities::m_fPalLevels,
	 *	before any normalization, so that every filter, the signal exporter, and audio interference can share them.
	 */
	class CPpuSignalTables {
	public :
		// == Enumerations.
		/** Sizes of the tables. */
		enum LSN_SIZES : size_t {
			LSN_INDICES												= 512,												/**< The number of 9-bit PPU output indices. */
			LSN_SYNC												= LSN_INDICES,										/**< The entry of the sync level. */
			LSN_BLANK												= LSN_INDICES + 1,									/**< The entry of the blanking level. */
			LSN_BURST												= LSN_INDICES + 2,									/**< The entry of the color burst (color 8 on NTSC, color 7 with the PAL phase alternation on PAL). */
			LSN_ENTRIES												= LSN_INDICES + 3,									/**< The number of entries in each table. */
			LSN_PHASES												= 12,												/**< The number of phases in 1 period of the color subcarrier. */
			LSN_ENTRY												= LSN_PHASES * 2,									/**< The signals per entry (2 periods, so that any run of up to 13 signals starting at any phase is contiguous). */
		};


		// == Members.
		/** The NTSC sync level, in volts (2C02, measured by lidnariq; https://www.nesdev.org/wiki/NTSC_video). */
		static constexpr float										m_fNtscSync = 0.048f;
		/** The NTSC blanking level, in volts (the level of color $1D). */
		static constexpr float										m_fNtscBlank = 0.312f;
		/** The NTSC color-burst low level, in volts. */
		static constexpr float										m_fNtscBurstLow = 0.148f;
		/** The NTSC color-burst high level, in volts. */
		static constexpr float										m_fNtscBurstHigh = 0.524f;
		/** The PAL blanking level (the level of color $1D, which the 2C07 also uses for black; the units of CUtilities::m_fPalLevels). */
		static constexpr float										m_fPalBlank = 0.0f;
		/** The PAL sync level:  the NTSC sync level relative to blanking, times 1.3947 (the least-squares slope from CUtilities::m_fNtscLevels to
		 *	CUtilities::m_fPalLevels). */
		static constexpr float										m_fPalSync = -0.3682f;
		/** The PAL color-burst low level (scaled from NTSC like m_fPalSync). */
		static constexpr float										m_fPalBurstLow = -0.2287f;
		/** The PAL color-burst high level (scaled from NTSC like m_fPalSync). */
		static constexpr float										m_fPalBurstHigh = 0.2957f;


		// == Functions.
		/**
		 * Gets the NTSC table (NTSC-M and NTSC-J):  LSN_ENTRIES entries of LSN_ENTRY signals.  Signal P (0 to 23) of the entry of index X
		 *	(at Ntsc() + X * LSN_ENTRY + P) is the signal of X at phase P modulo 12.
		 *
		 * \return Returns the NTSC table.
		 */
		static inline const float *									Ntsc() { return m_tTables.fNtsc[0]; }

		/**
		 * Gets the PAL table (PAL, Dendy, PAL-M, and PAL-N) of a scanline:  LSN_ENTRIES entries of LSN_ENTRY signals.  Signal P (0 to 23)
		 *	of the entry of index X (at Pal() + X * LSN_ENTRY + P) is the signal of X at phase P modulo 12.
		 *
		 * \param _sRowIdx The scanline index (only whether it is even or odd matters).
		 * \return Returns the PAL table of the scanline.
		 */
		static inline const float *									Pal( size_t _sRowIdx ) { return m_tTables.fPal[_sRowIdx&1][0]; }

		/**
		 * Gets the entry of an index (a 9-bit PPU output index or LSN_SYNC, LSN_BLANK, or LSN_BURST) in a table.
		 *
		 * \param _pfTable The table (Ntsc() or Pal()).
		 * \param _sIndex The index, less than LSN_ENTRIES.
		 * \return Returns the LSN_ENTRY signals of the index.
		 */
		static inline const float *									Entry( const float * _pfTable, size_t _sIndex ) { return _pfTable + _sIndex * LSN_ENTRY; }

		/**
		 * Gets the signal of a 9-bit PPU output index at a phase.
		 *
		 * \param _pfTable The table (Ntsc() or Pal()).
		 * \param _ui16Pixel The 9-bit PPU output index.
		 * \param _ui32Phase The phase (any value; only the phase modulo 12 matters).
		 * \return Returns the signal, in volts.
		 */
		static inline float											Signal( const float * _pfTable, uint16_t _ui16Pixel, uint32_t _ui32Phase ) {
			return _pfTable[size_t(_ui16Pixel&(LSN_INDICES-1))*LSN_ENTRY+_ui32Phase%LSN_PHASES];
		}

		/**
		 * Copies the 8 signals of an NTSC pixel (one PPU dot) starting at a phase.  The source is 16-byte aligned when the phase is a
		 *	multiple of 4 (which it always is for NTSC dots), and the copy has no branches.
		 *
		 * \param _pfDst The destination.
		 * \param _pfSrc The source (Ntsc() + index * LSN_ENTRY + phase).
		 */
		static inline void											Copy8( float * _pfDst, const float * _pfSrc ) {
#ifdef LSN_SSE4_1_OR_NEON
			_mm_storeu_ps( _pfDst, _mm_loadu_ps( _pfSrc ) );
			_mm_storeu_ps( _pfDst + 4, _mm_loadu_ps( _pfSrc + 4 ) );
#else
			std::memcpy( _pfDst, _pfSrc, sizeof( float ) * 8 );
#endif	// #ifdef LSN_SSE4_1_OR_NEON
		}

		/**
		 * Copies a run of signals of an entry, starting at a phase.  The signals are copied in groups of 4, so up to 3 signals past
		 *	_sCount are also written (the caller overwrites them or has room for them).  The loop counts depend only on _sCount, so when
		 *	_sCount is the same for every call (the signals per pixel) the branches are always predicted.
		 *
		 * \param _pfDst The destination.
		 * \param _pfEntry The entry (Ntsc() or Pal() + index * LSN_ENTRY).
		 * \param _ui32Phase The phase of the first signal, 0 to 11.
		 * \param _sCount The number of signals to copy.
		 */
		static inline void											CopyRun( float * _pfDst, const float * _pfEntry, uint32_t _ui32Phase, size_t _sCount ) {
			const float * pfSrc = _pfEntry + _ui32Phase;
			while ( _sCount >= LSN_PHASES ) {
				Copy4( _pfDst, pfSrc );
				Copy4( _pfDst + 4, pfSrc + 4 );
				Copy4( _pfDst + 8, pfSrc + 8 );
				_pfDst += LSN_PHASES;
				_sCount -= LSN_PHASES;
			}
			for ( size_t I = 0; I < _sCount; I += 4 ) {
				Copy4( _pfDst + I, pfSrc + I );
			}
		}

		/**
		 * Copies 4 signals.
		 *
		 * \param _pfDst The destination.
		 * \param _pfSrc The source.
		 */
		static inline void											Copy4( float * _pfDst, const float * _pfSrc ) {
#ifdef LSN_SSE4_1_OR_NEON
			_mm_storeu_ps( _pfDst, _mm_loadu_ps( _pfSrc ) );
#else
			std::memcpy( _pfDst, _pfSrc, sizeof( float ) * 4 );
#endif	// #ifdef LSN_SSE4_1_OR_NEON
		}

		/**
		 * Advances a phase by a number of signals modulo 12, without a division or a branch.
		 *
		 * \param _ui32Phase The phase, 0 to 11.
		 * \param _ui32Step The number of signals modulo 12 (0 to 11).
		 * \return Returns (_ui32Phase + _ui32Step) % 12.
		 */
		static inline uint32_t										AdvancePhase( uint32_t _ui32Phase, uint32_t _ui32Step ) {
			const uint32_t ui32Phase = _ui32Phase + _ui32Step;
			return ui32Phase - (uint32_t( LSN_PHASES ) & (0U - uint32_t( ui32Phase >= LSN_PHASES )));
		}

		/**
		 * Computes the signal of an index at a phase (how the tables are built).
		 *
		 * \param _ui16Pixel The 9-bit PPU output index, or LSN_SYNC, LSN_BLANK, or LSN_BURST.
		 * \param _ui32Phase The phase, 0 to 11.
		 * \param _pfLevels The 16 output levels (CUtilities::m_fNtscLevels or CUtilities::m_fPalLevels).
		 * \param _bMirror If true, the colors are mirrored around color 5 (the phase alternation of the even scanlines of PAL).
		 * \return Returns the signal, in volts.
		 */
		static float												ComputeSignal( uint16_t _ui16Pixel, uint32_t _ui32Phase, const float * _pfLevels, bool _bMirror );

		/**
		 * Computes the signal of LSN_SYNC, LSN_BLANK, or LSN_BURST at a phase.
		 *
		 * \param _ui16Index LSN_SYNC, LSN_BLANK, or LSN_BURST.
		 * \param _ui32Phase The phase, 0 to 11.
		 * \param _bPal True for the PAL levels and burst, false for NTSC.
		 * \param _bMirror If true, the burst is mirrored around color 5 (the phase alternation of the even scanlines of PAL).
		 * \return Returns the signal.
		 */
		static float												ComputeSpecial( uint16_t _ui16Index, uint32_t _ui32Phase, bool _bPal, bool _bMirror );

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
		static void													FinishSignals( float * _pfSignals, const float * _pfEnd, float _fScale, float _fBias, float _fNoiseScale );


	protected :
		// == Types.
		/**
		 * Struct LSN_TABLES
		 * \brief The tables.
		 *
		 * Description: The tables.
		 */
#pragma warning( push )
#pragma warning( disable : 4324 )	// warning C4324: 'lsn::CPpuSignalTables::LSN_TABLES': structure was padded due to alignment specifier
		struct LSN_TABLES {
			LSN_TABLES();


			// == Members.
			LSN_ALIGN( 64 )
			float													fNtsc[LSN_ENTRIES][LSN_ENTRY];						/**< The NTSC (NTSC-M and NTSC-J) signals of each index. */
			LSN_ALIGN( 64 )
			float													fPal[2][LSN_ENTRIES][LSN_ENTRY];					/**< The PAL signals of each index on even ([0]) and odd ([1]) scanlines. */
		};
#pragma warning( pop )


		// == Members.
		/** The tables. */
		static LSN_TABLES											m_tTables;
	};

}	// namespace lsn
