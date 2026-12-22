/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Signal interference in the APU's audio:  the PPU's composite video signal and the mains hum of the power supply leaking
 *	into the audio.  Every dot is decimated through a Kaiser-windowed sinc filter to 1 sample per block of 12 or 16 dots, using
 *	precomputed running sums of the contributions of the dots across each block, and the samples are interpolated back to the APU rate.
 */

#include "LSNSignalInterference.h"
#include "../Ppu/LSNPpuSignalExport.h"
#include "../Ppu/LSNPpuSignalTables.h"
#include "../Utilities/LSNUtilities.h"

#include <cmath>
#include <mutex>
#include <numbers>
#include <numeric>

namespace lsn {

	namespace {

		/** The tables of each timing, shared while any system uses them. */
		struct LSN_TABLE_CACHE {
			std::mutex									mMutex;											/**< Guards the entries. */
			std::weak_ptr<const void>					wpTables[4];									/**< The tables of NTSC (8/24), PAL-M and PAL-N (8/24 PAL), PAL (10/32), and Dendy (10/30). */
		};

		/**
		 * Gets the table cache.
		 *
		 * \return Returns the table cache.
		 */
		LSN_TABLE_CACHE &									TableCache() {
			static LSN_TABLE_CACHE tcCache;
			return tcCache;
		}

		/**
		 * The zeroth-order modified Bessel function of the first kind (for the Kaiser window).
		 *
		 * \param _dX The input.
		 * \return Returns I0( _dX ).
		 */
		double												BesselI0( double _dX ) {
			double dSum = 1.0, dTerm = 1.0;
			const double dHalf = _dX * 0.5;
			for ( int I = 1; I < 64; ++I ) {
				dTerm *= (dHalf / I) * (dHalf / I);
				dSum += dTerm;
				if ( dTerm < dSum * 1.0e-17 ) { break; }
			}
			return dSum;
		}

	}

	// == Functions.
	/**
	 * Prepares for a region.  The tables are not built until Tick() first needs them.
	 *
	 * \param _pmRegion The region of the PPU.
	 * \param _ui32CpuDiv The master clocks per CPU cycle of the region.
	 */
	void CSignalInterference::SetRegion( LSN_PPU_METRICS _pmRegion, uint32_t _ui32CpuDiv ) {
		if ( _pmRegion != m_pmRegion || _ui32CpuDiv != m_ui32CpuDiv ) {
			Release();
			m_vMap.clear();
		}
		m_pmRegion = _pmRegion;
		m_ui32CpuDiv = _ui32CpuDiv;
	}

	/**
	 * Releases the tables (when the system is no longer running or the interference is disabled), so that only the running region
	 *	keeps its tables in memory.
	 */
	void CSignalInterference::Release() {
		m_pfTable = nullptr;
		m_pfStep = nullptr;
		m_fLevel = 0.0f;
		m_ptTables.reset();
		m_bSynced = false;
	}

	/**
	 * Gets the mains frequency of a region:  60 Hz for NTSC-M (North America), NTSC-J (Japan; western Japan, where Nintendo is, uses
	 *	60 Hz), and PAL-M (Brazil), and 50 Hz for PAL, Dendy, and PAL-N.
	 *
	 * \param _pmRegion The region.
	 * \return Returns the mains frequency of the region, in Hz.
	 */
	double CSignalInterference::MainsHz( LSN_PPU_METRICS _pmRegion ) {
		switch ( _pmRegion ) {
			case LSN_PM_PAL : {}				LSN_FALLTHROUGH
			case LSN_PM_DENDY : {}				LSN_FALLTHROUGH
			case LSN_PM_PALN : { return 50.0; }
			default : { return 60.0; }
		}
	}

	/**
	 * Builds (or shares) the tables and the dot map of the region.
	 *
	 * \return Returns true if the tables are ready.
	 */
	bool CSignalInterference::Acquire() {
		CPpuSignalExport::LSN_TIMING tTiming;
		if ( !CPpuSignalExport::Timing( m_pmRegion, tTiming ) ) { return false; }
		try {
			constexpr uint32_t ui32Width = 341;
			constexpr uint32_t ui32SyncDot = 277;
			if ( m_vMap.size() != size_t( ui32Width ) * tTiming.ui32Lines ) {
				m_vMap.resize( size_t( ui32Width ) * tTiming.ui32Lines );
				const uint16_t ui16Delay = tTiming.b2C07 ? 2 : 0;
				for ( uint32_t Y = 0; Y < tTiming.ui32Lines; ++Y ) {
					for ( uint32_t X = 0; X < ui32Width; ++X ) {
						uint32_t ui32Row = (X >= ui32SyncDot) ? Y + 1 : Y;
						if ( ui32Row == tTiming.ui32Lines ) { ui32Row = 0; }
						const uint32_t ui32Pos = (X >= ui32SyncDot) ? (X - ui32SyncDot) : (X + (ui32Width - ui32SyncDot));
						const uint16_t ui16Odd = (tTiming.bPal && (ui32Row & 1)) ? uint16_t( LSN_ODD ) : uint16_t( 0 );
						uint16_t ui16Code;
						switch ( CPpuSignalExport::DotKind( tTiming, ui32Row, ui32Pos ) ) {
							case CPpuSignalExport::LSN_DK_SYNC : { ui16Code = uint16_t( CPpuSignalTables::LSN_SYNC ) | ui16Odd; break; }
							case CPpuSignalExport::LSN_DK_BURST : { ui16Code = uint16_t( CPpuSignalTables::LSN_BURST ) | ui16Odd; break; }
							case CPpuSignalExport::LSN_DK_PULSE : { ui16Code = uint16_t( LSN_DYNAMIC | LSN_GREY ) | ui16Odd; break; }
							case CPpuSignalExport::LSN_DK_BORDER : { ui16Code = uint16_t( LSN_DYNAMIC ) | ui16Odd; break; }
							case CPpuSignalExport::LSN_DK_PICTURE : { ui16Code = uint16_t( LSN_DYNAMIC | ui16Delay ) | ui16Odd; break; }
							default : { ui16Code = LSN_SKIP; }
						}
						if ( X == 0 && (Y == 240 || Y == tTiming.ui32Lines - 1) ) {
							if ( ui16Code == LSN_SKIP ) { ui16Code = uint16_t( CPpuSignalTables::LSN_BLANK ) | ui16Odd; }
							ui16Code |= (Y == 240) ? uint16_t( LSN_FETCH_STOP ) : uint16_t( LSN_FETCH_START );
						}
						m_vMap[size_t( Y )*ui32Width+X] = ui16Code;
					}
				}
			}

			const uint32_t ui32Spd = tTiming.ui32SamplesPerDot;
			const uint32_t ui32Spc = m_ui32CpuDiv * 2;
			size_t sKey;
			if ( !tTiming.bPal ) { sKey = 0; }
			else if ( ui32Spd == 8 ) { sKey = 1; }
			else if ( ui32Spc == 32 ) { sKey = 2; }
			else { sKey = 3; }

			const double dSampleRate = double( tTiming.ui64Master ) * 2.0 / double( tTiming.ui64MasterDiv );
			std::shared_ptr<const LSN_TABLES> ptTables;
			{
				LSN_TABLE_CACHE & tcCache = TableCache();
				std::lock_guard<std::mutex> lgLock( tcCache.mMutex );
				ptTables = std::static_pointer_cast<const LSN_TABLES>( tcCache.wpTables[sKey].lock() );
				if ( !ptTables ) {
					auto ptNew = std::make_shared<LSN_TABLES>();
					if ( !BuildTables( tTiming.bPal, ui32Spd, ui32Spc, dSampleRate, (*ptNew) ) ) { return false; }
					ptTables = ptNew;
					tcCache.wpTables[sKey] = std::static_pointer_cast<const void>( ptTables );
				}
			}
			m_ptTables = ptTables;
			m_pfTable = m_ptTables->pfTable;
			m_pfStep = m_ptTables->pfStep;
			m_ui32Variants = m_ptTables->ui32Variants;
			m_ui32ParityMask = m_ptTables->ui32Parities - 1;
			m_ui32BlockDots = m_ptTables->ui32BlockDots;
			m_ui32BlockCycles = m_ptTables->ui32BlockCycles;
			m_fInvBlockCycles = 1.0f / float( m_ui32BlockCycles );
			m_ui32BlockPhase = 0;
			m_ui32Lines = tTiming.ui32Lines;
			const double dOutputHz = dSampleRate / double( ui32Spc * m_ui32BlockCycles );
			m_fShelfK = float( 1.0 - std::exp( -2.0 * std::numbers::pi * LSN_SHELF_HZ / dOutputHz ) );
			m_ui32HumInc = uint32_t( std::llround( MainsHz( m_pmRegion ) / dOutputHz * 4294967296.0 ) );
			m_phpHum = HumTable();
			m_bAvx = CUtilities::IsAvxSupported();
			m_bSynced = false;
			return true;
		}
		catch ( ... ) {
			Release();
			return false;
		}
	}

	/**
	 * Adds the blocks of dots the PPU has output since the last batch and finishes their samples.
	 *
	 * \param _pbPpu The PPU.
	 */
	void CSignalInterference::Batch( const CPpuBase &_pbPpu ) {
		m_ui32Countdown = LSN_BATCH;
		if LSN_UNLIKELY( !m_pfTable ) {
			if ( !Acquire() ) { return; }
		}
		const uint64_t ui64End = _pbPpu.GetCycleCount();
		const uint32_t ui32Dots = m_ui32BlockDots;
		if LSN_UNLIKELY( !m_bSynced || ui64End + ui32Dots < m_ui64NextCycle || (ui64End > m_ui64NextCycle && ui64End - m_ui64NextCycle > LSN_MAX_GAP) ) {
			Sync( ui64End );
			m_bRendering = _pbPpu.RenderingEnabled();
			return;
		}
		const bool bRendering = _pbPpu.RenderingEnabled();
		if LSN_UNLIKELY( bRendering != m_bRendering ) {
			m_bRendering = bRendering;
			if ( m_bLineKnown && m_bFetchLine ) { Step( bRendering ? LSN_ACTIVITY : -LSN_ACTIVITY, m_ui32Variant ); }
		}
		const uint16_t * pui16Map = m_vMap.data();
		const size_t sMapSize = m_vMap.size();
		const size_t sRowStride = size_t( m_ui32ParityMask + 1 ) * LSN_TAPS;
		const size_t sEntryStride = size_t( m_ui32Variants ) * sRowStride;
		const uint64_t ui64LastMask = (ui32Dots == 16) ? ~0ULL : 0ULL;
		size_t sPos = 0;
		const uint16_t * pui16Dots = nullptr;
		uint32_t ui32Keys[LSN_MAX_BLOCK_DOTS];
		auto aKey = [&]( uint16_t _ui16Code, size_t _sPos ) -> uint32_t {
			uint32_t ui32Entry;
			if ( _ui16Code == LSN_SKIP ) { ui32Entry = 0; }
			else if ( _ui16Code & LSN_DYNAMIC ) { ui32Entry = pui16Dots[_sPos-(_ui16Code&LSN_DELAY_MASK)] & ((_ui16Code & LSN_GREY) ? 0x1F0U : 0x1FFU); }
			else { ui32Entry = _ui16Code & LSN_ENTRY_MASK; }
			return (uint32_t( _ui16Code ) << 16) | ui32Entry;
		};
		while ( m_ui64NextCycle + ui32Dots <= ui64End ) {
			if LSN_UNLIKELY( !pui16Dots || sPos >= sMapSize ) {
				pui16Dots = _pbPpu.DotsOfCycle( m_ui64NextCycle, sPos );
				if LSN_UNLIKELY( !pui16Dots || sPos >= sMapSize ) {
					Sync( ui64End );
					return;
				}
				if LSN_UNLIKELY( !m_bLineKnown ) { FindLine( sPos ); }
			}
			const uint32_t ui32Var = m_ui32Variant;
			if LSN_LIKELY( sPos + LSN_MAX_BLOCK_DOTS <= sMapSize ) {
				const uint16_t * pui16Codes = pui16Map + sPos;
				const uint16_t ui16Code = pui16Codes[0];
				const uint64_t ui64Code4 = uint64_t( ui16Code ) * 0x0001000100010001ULL;
				uint64_t ui64C[4];
				std::memcpy( ui64C, pui16Codes, sizeof( ui64C ) );
				const uint64_t ui64Diff = (ui64C[0] ^ ui64Code4) | (ui64C[1] ^ ui64Code4) | (ui64C[2] ^ ui64Code4) | ((ui64C[3] ^ ui64Code4) & ui64LastMask);
				bool bDone = false;
				if ( ui64Diff == 0 && !(ui16Code & LSN_FETCH_MASK) ) {
					if ( ui16Code == LSN_SKIP ) { bDone = true; }
					else {
						uint32_t ui32Entry = ui16Code & LSN_ENTRY_MASK;
						bool bSame = true;
						if ( ui16Code & LSN_DYNAMIC ) {
							const uint16_t * pui16Src = pui16Dots + (sPos - (ui16Code & LSN_DELAY_MASK));
							const uint64_t ui64Mask = (ui16Code & LSN_GREY) ? 0x01F001F001F001F0ULL : 0x01FF01FF01FF01FFULL;
							ui32Entry = pui16Src[0] & uint16_t( ui64Mask );
							const uint64_t ui64Entry4 = uint64_t( ui32Entry ) * 0x0001000100010001ULL;
							uint64_t ui64D[4];
							std::memcpy( ui64D, pui16Src, sizeof( ui64D ) );
							bSame = (((ui64D[0] & ui64Mask) ^ ui64Entry4) | ((ui64D[1] & ui64Mask) ^ ui64Entry4) | ((ui64D[2] & ui64Mask) ^ ui64Entry4) |
								(((ui64D[3] & ui64Mask) ^ ui64Entry4) & ui64LastMask)) == 0;
						}
						if LSN_LIKELY( bSame ) {
							Accumulate( m_fAcc + m_sHead, m_pfTable + ui32Entry * sEntryStride + (ui32Var + ui32Dots - 1) * sRowStride + ((ui16Code >> 13) & m_ui32ParityMask) * LSN_TAPS );
							bDone = true;
						}
					}
				}
				if ( !bDone ) {
					for ( uint32_t I = 0; I < ui32Dots; ++I ) { ui32Keys[I] = aKey( pui16Codes[I], sPos + I ); }
					AddRuns( ui32Keys, ui32Var );
				}
				sPos += ui32Dots;
			}
			else {
				for ( uint32_t I = 0; I < ui32Dots; ++I ) {
					if ( sPos >= sMapSize ) {
						pui16Dots = _pbPpu.DotsOfCycle( m_ui64NextCycle + I, sPos );
						if ( !pui16Dots || sPos >= sMapSize ) {
							Sync( ui64End );
							return;
						}
					}
					ui32Keys[I] = aKey( pui16Map[sPos], sPos );
					++sPos;
				}
				AddRuns( ui32Keys, ui32Var );
			}
			Emit();
			m_ui32Variant = ui32Var + ui32Dots;
			if ( m_ui32Variant == m_ui32Variants ) { m_ui32Variant = 0; }
			m_ui64NextCycle += ui32Dots;
		}
	}

	/**
	 * Adds the runs of dots of a block (the dots of a block that is not all 1 color).
	 *
	 * \param _pui32Keys The map code (upper 16 bits) and output index or fixed entry (lower 16 bits) of each dot of the block.
	 * \param _ui32Variant The variant of the first dot of the block.
	 */
	void CSignalInterference::AddRuns( const uint32_t * _pui32Keys, uint32_t _ui32Variant ) {
		const uint32_t ui32Dots = m_ui32BlockDots;
		const size_t sRowStride = size_t( m_ui32ParityMask + 1 ) * LSN_TAPS;
		const size_t sEntryStride = size_t( m_ui32Variants ) * sRowStride;
		float * pfDst = m_fAcc + m_sHead;
		uint32_t I = 0;
		while ( I < ui32Dots ) {
			const uint32_t ui32Key = _pui32Keys[I];
			uint32_t J = I + 1;
			while ( J < ui32Dots && _pui32Keys[J] == ui32Key ) { ++J; }
			const uint16_t ui16Code = uint16_t( ui32Key >> 16 );
			if ( ui16Code != LSN_SKIP ) {
				const float * pfBase = m_pfTable + size_t( ui32Key & 0xFFFF ) * sEntryStride + ((ui16Code >> 13) & m_ui32ParityMask) * LSN_TAPS;
				if ( I == 0 ) { Accumulate( pfDst, pfBase + (_ui32Variant + J - 1) * sRowStride ); }
				else { AccumulateDiff( pfDst, pfBase + (_ui32Variant + J - 1) * sRowStride, pfBase + (_ui32Variant + I - 1) * sRowStride ); }
				if LSN_UNLIKELY( ui16Code & LSN_FETCH_MASK ) {
					const bool bFetch = (ui16Code & LSN_FETCH_START) != 0;
					if ( m_bLineKnown && bFetch != m_bFetchLine && m_bRendering ) { Step( bFetch ? LSN_ACTIVITY : -LSN_ACTIVITY, _ui32Variant + I ); }
					m_bFetchLine = bFetch;
				}
			}
			I = J;
		}
	}

	/**
	 * Matches the position to the PPU:  the next dot to add is the first dot of the first block the PPU has not started, and the
	 *	accumulators are cleared.
	 *
	 * \param _ui64Cycle The PPU cycle of the next dot the PPU outputs.
	 */
	void CSignalInterference::Sync( uint64_t _ui64Cycle ) {
		const uint32_t ui32Var = uint32_t( _ui64Cycle % m_ui32Variants );
		const uint32_t ui32Into = ui32Var % m_ui32BlockDots;
		const uint32_t ui32Skip = ui32Into ? (m_ui32BlockDots - ui32Into) : 0;
		m_ui64NextCycle = _ui64Cycle + ui32Skip;
		m_ui32Variant = (ui32Var + ui32Skip) % m_ui32Variants;
		m_sHead = 0;
		m_ui32ReadIdx = m_ui32WriteIdx = 0;
		std::memset( m_fAcc, 0, sizeof( m_fAcc ) );
		std::memset( m_fStepAcc, 0, sizeof( m_fStepAcc ) );
		m_fShelf = 0.0f;
		m_bLineKnown = false;
		m_bSynced = true;
	}

	/**
	 * Changes the fetch level at the start of a dot of the block at the head of the accumulators.
	 *
	 * \param _fDelta The change in the level.
	 * \param _ui32Variant The variant of the dot.
	 */
	void CSignalInterference::Step( float _fDelta, uint32_t _ui32Variant ) {
		float * pfDst = m_fStepAcc + m_sHead;
		const float * pfStep = m_pfStep + size_t( _ui32Variant ) * LSN_TAPS;
		for ( uint32_t I = 0; I < LSN_TAPS; ++I ) { pfDst[I] += _fDelta * pfStep[I]; }
		m_fLevel += _fDelta;
	}

	/**
	 * Sets the fetching state from the next dot's position in its frame, without a step (after a sync).
	 *
	 * \param _sPos The position of the next dot in its frame.
	 */
	void CSignalInterference::FindLine( size_t _sPos ) {
		const size_t sLine = _sPos / 341;
		m_bFetchLine = sLine < 240 || sLine == m_ui32Lines - 1;
		m_fLevel = (m_bFetchLine && m_bRendering) ? LSN_ACTIVITY : 0.0f;
		m_bLineKnown = true;
	}

	/**
	 * Gets the table of the mains hum (one cycle of the mains, built on first use).  The harmonics (amplitude in units of the full
	 *	composite signal, phase in degrees) were measured from recordings of a front-loading NES on 60 Hz mains:  the full-wave-rectified
	 *	ripple of its power supply is mostly at 2 times the mains frequency.
	 *
	 * \return Returns the (1 << LSN_HUM_BITS) points of the table.
	 */
	const CSignalInterference::LSN_HUM_POINT * CSignalInterference::HumTable() {
		static const std::vector<LSN_HUM_POINT> s_vTable = [] {
			static const struct { uint32_t ui32Harmonic; double dAmplitude; double dPhase; } s_hHarmonics[] = {
				{ 1, 0.0040, -41.0 },		{ 2, 0.0508, 0.0 },			{ 3, 0.0010, 135.0 },		{ 4, 0.0126, 87.0 },
				{ 6, 0.0025, 166.0 },		{ 8, 0.0011, 132.0 },		{ 10, 0.0010, -172.0 },		{ 12, 0.00035, -140.0 },
				{ 14, 0.00031, -141.0 },	{ 16, 0.00017, -106.0 },
			};
			constexpr size_t sPoints = size_t( 1 ) << LSN_HUM_BITS;
			std::vector<double> vValues( sPoints + 1 );
			for ( size_t I = 0; I <= sPoints; ++I ) {
				double dSum = 0.0;
				for ( const auto & hThis : s_hHarmonics ) {
					dSum += hThis.dAmplitude * std::cos( 2.0 * std::numbers::pi * hThis.ui32Harmonic * double( I ) / double( sPoints ) + hThis.dPhase * std::numbers::pi / 180.0 );
				}
				vValues[I] = dSum;
			}
			std::vector<LSN_HUM_POINT> vRet( sPoints );
			const double dPhasePerPoint = double( uint64_t( 1 ) << (32 - LSN_HUM_BITS) );
			for ( size_t I = 0; I < sPoints; ++I ) {
				vRet[I].fValue = float( vValues[I] );
				vRet[I].fSlope = float( (vValues[I+1] - vValues[I]) / dPhasePerPoint );
			}
			return vRet;
		}();
		return s_vTable.data();
	}

	/**
	 * Builds the tables of a timing.  A block is the fewest CPU cycles (at least 4) that hold a whole number of dots.  The kernel cuts off
	 *	at half the block rate, with its stopband (at least 137 dB down) starting more than 25 kHz below the block rate, so nothing aliases
	 *	below 25 kHz.
	 *
	 * \param _bPal True for the PAL color table (with the phase alternation of PAL).
	 * \param _ui32SamplesPerDot The signals per dot.
	 * \param _ui32SamplesPerCycle The signals per CPU cycle.
	 * \param _dSampleRate The signals per second.
	 * \param _ptTables Receives the tables.
	 * \return Returns true if the tables were built.
	 */
	bool CSignalInterference::BuildTables( bool _bPal, uint32_t _ui32SamplesPerDot, uint32_t _ui32SamplesPerCycle, double /*_dSampleRate*/, LSN_TABLES &_ptTables ) {
		constexpr uint32_t ui32Phases = CPpuSignalTables::LSN_PHASES;
		constexpr double dBeta = 14.0;
		if ( !_ui32SamplesPerDot || _ui32SamplesPerDot > ui32Phases || !_ui32SamplesPerCycle ) { return false; }

		const uint32_t ui32Spd = _ui32SamplesPerDot;
		uint32_t ui32Cycles = 4;
		while ( (ui32Cycles * _ui32SamplesPerCycle) % ui32Spd ) { ++ui32Cycles; }
		const uint32_t ui32Spb = ui32Cycles * _ui32SamplesPerCycle;
		const uint32_t ui32Dots = ui32Spb / ui32Spd;
		if ( ui32Dots > LSN_MAX_BLOCK_DOTS || (ui32Dots & 3) ) { return false; }
		_ptTables.ui32BlockCycles = ui32Cycles;
		_ptTables.ui32BlockDots = ui32Dots;
		_ptTables.ui32Variants = std::lcm( ui32Dots, ui32Phases / std::gcd( ui32Phases, ui32Spd ) );
		_ptTables.ui32Parities = _bPal ? 2 : 1;
		const uint32_t ui32Variants = _ptTables.ui32Variants;
		const uint32_t ui32Parities = _ptTables.ui32Parities;

		const size_t sTaps = size_t( LSN_TAPS - 3 ) * ui32Spb + 1;
		const double dCutoff = 0.5 / double( ui32Spb );
		const double dCenter = double( sTaps - 1 ) * 0.5;
		const double dI0Beta = BesselI0( dBeta );
		std::vector<double> vKernel( sTaps );
		double dSum = 0.0;
		for ( size_t I = 0; I < sTaps; ++I ) {
			const double dX = double( I ) - dCenter;
			const double dSinc = (dX == 0.0) ? 2.0 * dCutoff : std::sin( 2.0 * std::numbers::pi * dCutoff * dX ) / (std::numbers::pi * dX);
			const double dRatio = dX / dCenter;
			const double dWindow = BesselI0( dBeta * std::sqrt( std::max( 0.0, 1.0 - dRatio * dRatio ) ) ) / dI0Beta;
			vKernel[I] = dSinc * dWindow;
			dSum += vKernel[I];
		}
		for ( auto & dThis : vKernel ) { dThis /= dSum; }

		const double dSync = _bPal ? CPpuSignalTables::m_fPalSync : CPpuSignalTables::m_fNtscSync;
		const double dBlank = _bPal ? CPpuSignalTables::m_fPalBlank : CPpuSignalTables::m_fNtscBlank;
		const double dNorm = 1.0 / (1.1 - dSync);

		_ptTables.vStep.assign( size_t( ui32Variants ) * LSN_TAPS + 8, 0.0f );
		float * pfStep = _ptTables.vStep.data();
		while ( (reinterpret_cast<uintptr_t>(pfStep) & 31) != 0 ) { ++pfStep; }
		_ptTables.pfStep = pfStep;
		for ( uint32_t V = 0; V < ui32Variants; ++V ) {
			const int64_t i64Offset = int64_t( ui32Spd * (V % ui32Dots) );
			for ( uint32_t M = 0; M < LSN_TAPS; ++M ) {
				const int64_t i64Last = std::min<int64_t>( int64_t( M ) * ui32Spb - i64Offset, int64_t( sTaps ) - 1 );
				double dStep = 0.0;
				for ( int64_t I = 0; I <= i64Last; ++I ) { dStep += vKernel[size_t( I )]; }
				pfStep[size_t( V )*LSN_TAPS+M] = float( dStep - 1.0 );
			}
		}

		const size_t sRows = size_t( CPpuSignalTables::LSN_ENTRIES ) * ui32Variants * ui32Parities;
		_ptTables.vTable.assign( sRows * LSN_TAPS + 8, 0.0f );
		float * pfTable = _ptTables.vTable.data();
		while ( (reinterpret_cast<uintptr_t>(pfTable) & 31) != 0 ) { ++pfTable; }
		_ptTables.pfTable = pfTable;

		std::vector<double> vSum( LSN_TAPS );
		for ( size_t E = 0; E < CPpuSignalTables::LSN_ENTRIES; ++E ) {
			const double dWeight = (E == CPpuSignalTables::LSN_SYNC) ? LSN_SYNC_WEIGHT : 1.0;
			for ( uint32_t P = 0; P < ui32Parities; ++P ) {
				for ( uint32_t V = 0; V < ui32Variants; ++V ) {
					const uint32_t ui32Offset = ui32Spd * (V % ui32Dots);
					const uint32_t ui32Phase = (ui32Spd * (V + 1)) % ui32Phases;
					const float * pfSignal = CPpuSignalTables::Entry( _bPal ? CPpuSignalTables::Pal( P ) : CPpuSignalTables::Ntsc(), E ) + ui32Phase;
					if ( (V % ui32Dots) == 0 ) { std::fill( vSum.begin(), vSum.end(), 0.0 ); }
					for ( uint32_t M = 0; M < LSN_TAPS; ++M ) {
						double dAcc = 0.0;
						for ( uint32_t J = 0; J < ui32Spd; ++J ) {
							const int64_t i64Tap = int64_t( M ) * ui32Spb - int64_t( ui32Offset + J );
							if ( i64Tap < 0 || i64Tap >= int64_t( sTaps ) ) { continue; }
							dAcc += vKernel[size_t( i64Tap )] * ((double( pfSignal[J] ) - dBlank) * dNorm * dWeight);
						}
						vSum[M] += dAcc;
					}
					float * pfDst = pfTable + ((E * ui32Variants + V) * ui32Parities + P) * LSN_TAPS;
					for ( uint32_t M = 0; M < LSN_TAPS; ++M ) { pfDst[M] = float( vSum[M] ); }
				}
			}
		}
		return true;
	}

}	// namespace lsn
