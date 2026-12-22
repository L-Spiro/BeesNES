/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Interference from the PPU's composite video signal in the APU's audio.  On a real console the video signal leaks into
 *	the audio, adding a buzz at the line rate (about 15.7 kHz) and its harmonics, and at the frame rate, that changes with what is on
 *	the screen.  Every dot of every frame (the picture, the borders, sync, and color burst) is converted to its composite signal (24 to
 *	32 signals per CPU cycle) and decimated to the APU rate (1 sample per CPU cycle) through a Kaiser-windowed sinc filter (a stopband
 *	of at least 130 dB).  Because the filter is linear, the contribution of each dot to the next LSN_TAPS APU samples is precomputed per
 *	output index, subcarrier phase, position within the CPU cycle, and (on PAL) scanline parity, so each dot costs only LSN_TAPS
 *	additions at run time.  The tables are built only for the running region, and only while the interference is enabled.
 */

#include "LSNPpuInterference.h"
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
	void CPpuInterference::SetRegion( LSN_PPU_METRICS _pmRegion, uint32_t _ui32CpuDiv ) {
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
	void CPpuInterference::Release() {
		m_pfTable = nullptr;
		m_pui8CycleStep = nullptr;
		m_pfGroups = nullptr;
		m_pui8GroupLen = nullptr;
		m_pui16GroupIdx = nullptr;
		m_pfStep = nullptr;
		m_fLevel = 0.0f;
		m_ptTables.reset();
		m_bSynced = false;
	}

	/**
	 * Builds (or shares) the tables and the dot map of the region.
	 *
	 * \return Returns true if the tables are ready.
	 */
	bool CPpuInterference::Acquire() {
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

			std::shared_ptr<const LSN_TABLES> ptTables;
			{
				LSN_TABLE_CACHE & tcCache = TableCache();
				std::lock_guard<std::mutex> lgLock( tcCache.mMutex );
				ptTables = std::static_pointer_cast<const LSN_TABLES>( tcCache.wpTables[sKey].lock() );
				if ( !ptTables ) {
					auto ptNew = std::make_shared<LSN_TABLES>();
					const double dSampleRate = double( tTiming.ui64Master ) * 2.0 / double( tTiming.ui64MasterDiv );
					if ( !BuildTables( tTiming.bPal, ui32Spd, ui32Spc, dSampleRate, (*ptNew) ) ) { return false; }
					ptTables = ptNew;
					tcCache.wpTables[sKey] = std::static_pointer_cast<const void>( ptTables );
				}
			}
			m_ptTables = ptTables;
			m_pfTable = m_ptTables->pfTable;
			m_pui8CycleStep = m_ptTables->vCycleStep.data();
			m_ui32Variants = m_ptTables->ui32Variants;
			m_pfGroups = m_ptTables->pfGroups;
			m_pui8GroupLen = m_ptTables->vGroupLen.data();
			m_pui16GroupIdx = m_ptTables->vGroupIdx.data();
			m_pfStep = m_ptTables->pfStep;
			m_ui32Lines = tTiming.ui32Lines;
			{
				const double dCpuHz = double( tTiming.ui64Master ) * 2.0 / double( tTiming.ui64MasterDiv ) / double( ui32Spc );
				m_fShelfK = float( 1.0 - std::exp( -2.0 * std::numbers::pi * LSN_SHELF_HZ / dCpuHz ) );
			}
			m_ui32Groups = m_ptTables->ui32Groups;
			m_ui32ParityMask = m_ptTables->ui32Parities - 1;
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
	 * Adds the dots the PPU has output since the last batch and finishes the APU samples they complete.
	 *
	 * \param _pbPpu The PPU.
	 */
	void CPpuInterference::Batch( const CPpuBase &_pbPpu ) {
		m_ui32Countdown = LSN_BATCH;
		if LSN_UNLIKELY( !m_pfTable ) {
			if ( !Acquire() ) { return; }
		}
		const uint64_t ui64End = _pbPpu.GetCycleCount();
		if LSN_UNLIKELY( !m_bSynced || ui64End < m_ui64NextCycle || ui64End - m_ui64NextCycle > LSN_MAX_GAP ) {
			Sync( ui64End );
			m_bRendering = _pbPpu.RenderingEnabled();
			return;
		}
		const bool bRendering = _pbPpu.RenderingEnabled();
		if LSN_UNLIKELY( bRendering != m_bRendering ) {
			m_bRendering = bRendering;
			if ( m_bLineKnown && m_bFetchLine ) { Step( bRendering ? LSN_ACTIVITY : -LSN_ACTIVITY ); }
		}
		const uint16_t * pui16Map = m_vMap.data();
		const size_t sMapSize = m_vMap.size();
		const uint32_t ui32Parities = m_ui32ParityMask + 1;
		const size_t sEntryStride = size_t( m_ui32Variants ) * ui32Parities * LSN_TAPS;
		const size_t sGroupStride = size_t( m_ui32Groups ) * ui32Parities * LSN_TAPS;
		size_t sPos = 0;
		const uint16_t * pui16Dots = nullptr;
		auto aEntry = [&]( uint16_t _ui16Code, size_t _sPos ) -> size_t {
			return (_ui16Code & LSN_DYNAMIC) ?
				size_t( pui16Dots[_sPos-(_ui16Code&LSN_DELAY_MASK)] & ((_ui16Code & LSN_GREY) ? 0x1F0U : 0x1FFU) ) :
				size_t( _ui16Code & LSN_ENTRY_MASK );
		};
		while ( m_ui64NextCycle < ui64End ) {
			if LSN_UNLIKELY( !pui16Dots || sPos >= sMapSize ) {
				pui16Dots = _pbPpu.DotsOfCycle( m_ui64NextCycle, sPos );
				if LSN_UNLIKELY( !pui16Dots || sPos >= sMapSize ) {
					Sync( ui64End );
					return;
				}
				if LSN_UNLIKELY( !m_bLineKnown ) { FindLine( sPos ); }
			}
			const uint32_t ui32Len = m_pui8GroupLen[m_ui32Variant];
			if LSN_LIKELY( ui32Len ) {
				if ( m_ui64NextCycle + ui32Len > ui64End ) { break; }
				const uint16_t ui16Code = pui16Map[sPos];
				bool bSame = sPos + ui32Len <= sMapSize;
				for ( uint32_t I = 1; bSame && I < ui32Len; ++I ) { bSame = pui16Map[sPos+I] == ui16Code; }
				if ( bSame && (ui16Code & LSN_DYNAMIC) ) {
					const size_t sFirst = aEntry( ui16Code, sPos );
					for ( uint32_t I = 1; bSame && I < ui32Len; ++I ) { bSame = aEntry( ui16Code, sPos + I ) == sFirst; }
				}
				if LSN_LIKELY( bSame ) {
					if ( ui16Code != LSN_SKIP ) {
						const size_t sRow = size_t( m_pui16GroupIdx[m_ui32Variant] * ui32Parities + ((ui16Code >> 13) & m_ui32ParityMask) ) * LSN_TAPS;
						Accumulate( m_fAcc + m_sHead + m_ui32Ahead, m_pfGroups + aEntry( ui16Code, sPos ) * sGroupStride + sRow );
					}
					m_ui32Variant += ui32Len;
					if ( m_ui32Variant >= m_ui32Variants ) { m_ui32Variant -= m_ui32Variants; }
					++m_ui32Ahead;
					m_ui64NextCycle += ui32Len;
					sPos += ui32Len;
					Finish();
					continue;
				}
			}
			const uint32_t ui32Count = ui32Len ? ui32Len : 1;
			for ( uint32_t I = 0; I < ui32Count; ++I ) {
				if LSN_UNLIKELY( sPos >= sMapSize ) {
					pui16Dots = _pbPpu.DotsOfCycle( m_ui64NextCycle, sPos );
					if LSN_UNLIKELY( !pui16Dots || sPos >= sMapSize ) {
						Sync( ui64End );
						return;
					}
				}
				const uint16_t ui16Code = pui16Map[sPos];
				if ( ui16Code != LSN_SKIP ) {
					const size_t sRow = size_t( m_ui32Variant * ui32Parities + ((ui16Code >> 13) & m_ui32ParityMask) ) * LSN_TAPS;
					Accumulate( m_fAcc + m_sHead + m_ui32Ahead, m_pfTable + aEntry( ui16Code, sPos ) * sEntryStride + sRow );
					if LSN_UNLIKELY( ui16Code & LSN_FETCH_MASK ) {
						const bool bFetch = (ui16Code & LSN_FETCH_START) != 0;
						if ( m_bLineKnown && bFetch != m_bFetchLine && m_bRendering ) { Step( bFetch ? LSN_ACTIVITY : -LSN_ACTIVITY ); }
						m_bFetchLine = bFetch;
					}
				}
				m_ui32Ahead += m_pui8CycleStep[m_ui32Variant];
				if ( ++m_ui32Variant == m_ui32Variants ) { m_ui32Variant = 0; }
				++m_ui64NextCycle;
				++sPos;
			}
			Finish();
		}
	}

	/**
	 * Matches the position to the PPU:  the next dot to add is the next dot the PPU outputs, and the accumulator and the finished
	 *	samples are cleared.
	 *
	 * \param _ui64Cycle The PPU cycle of the next dot.
	 */
	void CPpuInterference::Sync( uint64_t _ui64Cycle ) {
		m_ui64NextCycle = _ui64Cycle;
		m_ui32Variant = uint32_t( _ui64Cycle % m_ui32Variants );
		m_ui32Ahead = 0;
		m_sHead = 0;
		m_ui32ReadIdx = m_ui32WriteIdx = 0;
		std::memset( m_fAcc, 0, sizeof( m_fAcc ) );
		std::memset( m_fStepAcc, 0, sizeof( m_fStepAcc ) );
		m_fShelf = 0.0f;
		m_bLineKnown = false;
		m_bSynced = true;
	}

	/**
	 * Changes the fetch level at the start of the next dot to add.
	 *
	 * \param _fDelta The change in the level.
	 */
	void CPpuInterference::Step( float _fDelta ) {
		float * pfDst = m_fStepAcc + m_sHead;
		for ( uint32_t I = 0; I < m_ui32Ahead; ++I ) { pfDst[I] -= _fDelta; }
		pfDst += m_ui32Ahead;
		const float * pfStep = m_pfStep + size_t( m_ui32Variant ) * LSN_TAPS;
		for ( uint32_t I = 0; I < LSN_TAPS; ++I ) { pfDst[I] += _fDelta * pfStep[I]; }
		m_fLevel += _fDelta;
	}

	/**
	 * Sets the fetching state from the next dot's position in its frame, without a step (after a sync).
	 *
	 * \param _sPos The position of the next dot in its frame.
	 */
	void CPpuInterference::FindLine( size_t _sPos ) {
		const size_t sLine = _sPos / 341;
		m_bFetchLine = sLine < 240 || sLine == m_ui32Lines - 1;
		m_fLevel = (m_bFetchLine && m_bRendering) ? LSN_ACTIVITY : 0.0f;
		m_bLineKnown = true;
	}

	/**
	 * Builds the tables of a timing.
	 *
	 * \param _bPal True for the PAL color table (with the phase alternation of PAL).
	 * \param _ui32SamplesPerDot The signals per dot.
	 * \param _ui32SamplesPerCycle The signals per CPU cycle.
	 * \param _dSampleRate The signals per second.
	 * \param _ptTables Receives the tables.
	 * \return Returns true if the tables were built.
	 */
	bool CPpuInterference::BuildTables( bool _bPal, uint32_t _ui32SamplesPerDot, uint32_t _ui32SamplesPerCycle, double _dSampleRate, LSN_TABLES &_ptTables ) {
		constexpr uint32_t ui32Phases = CPpuSignalTables::LSN_PHASES;
		constexpr double dPassHz = 25000.0;
		constexpr double dBeta = 14.0;
		if ( !_ui32SamplesPerDot || _ui32SamplesPerDot > ui32Phases || !_ui32SamplesPerCycle ) { return false; }

		const uint32_t ui32Spd = _ui32SamplesPerDot;
		const uint32_t ui32Spc = _ui32SamplesPerCycle;
		const uint32_t ui32Period = std::lcm( ui32Spc, ui32Phases );
		_ptTables.ui32Variants = ui32Period / std::gcd( ui32Period, ui32Spd );
		_ptTables.ui32Parities = _bPal ? 2 : 1;
		_ptTables.vCycleStep.resize( _ptTables.ui32Variants );
		for ( uint32_t V = 0; V < _ptTables.ui32Variants; ++V ) {
			const uint32_t ui32Offset = (ui32Spd * V) % ui32Spc;
			_ptTables.vCycleStep[V] = uint8_t( (ui32Offset + ui32Spd) / ui32Spc );
		}
		_ptTables.vGroupLen.assign( _ptTables.ui32Variants, 0 );
		_ptTables.vGroupIdx.assign( _ptTables.ui32Variants, 0 );
		_ptTables.ui32Groups = 0;
		for ( uint32_t V = 0; V < _ptTables.ui32Variants; ++V ) {
			const uint32_t ui32Prev = (V + _ptTables.ui32Variants - 1) % _ptTables.ui32Variants;
			if ( !_ptTables.vCycleStep[ui32Prev] ) { continue; }
			uint32_t ui32Len = 1;
			while ( !_ptTables.vCycleStep[(V+ui32Len-1)%_ptTables.ui32Variants] ) { ++ui32Len; }
			_ptTables.vGroupLen[V] = uint8_t( ui32Len );
			_ptTables.vGroupIdx[V] = uint16_t( _ptTables.ui32Groups++ );
		}

		const size_t sTaps = size_t( LSN_TAPS - 3 ) * ui32Spc + 1;
		const double dCpuHz = _dSampleRate / ui32Spc;
		const double dCutoff = (dPassHz + dCpuHz * 0.5) * 0.5 / _dSampleRate;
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

		_ptTables.vStep.assign( size_t( _ptTables.ui32Variants ) * LSN_TAPS + 8, 0.0f );
		float * pfStep = _ptTables.vStep.data();
		while ( (reinterpret_cast<uintptr_t>(pfStep) & 31) != 0 ) { ++pfStep; }
		_ptTables.pfStep = pfStep;
		for ( uint32_t V = 0; V < _ptTables.ui32Variants; ++V ) {
			const int64_t i64Offset = int64_t( (ui32Spd * V) % ui32Spc );
			for ( uint32_t M = 0; M < LSN_TAPS; ++M ) {
				const int64_t i64Last = std::min<int64_t>( int64_t( M ) * ui32Spc - i64Offset, int64_t( sTaps ) - 1 );
				double dSum = 0.0;
				for ( int64_t I = 0; I <= i64Last; ++I ) { dSum += vKernel[size_t( I )]; }
				pfStep[size_t( V )*LSN_TAPS+M] = float( dSum - 1.0 );
			}
		}

		const size_t sRows = size_t( CPpuSignalTables::LSN_ENTRIES ) * _ptTables.ui32Variants * _ptTables.ui32Parities;
		_ptTables.vTable.assign( sRows * LSN_TAPS + 8, 0.0f );
		float * pfTable = _ptTables.vTable.data();
		while ( (reinterpret_cast<uintptr_t>(pfTable) & 31) != 0 ) { ++pfTable; }
		_ptTables.pfTable = pfTable;
		const size_t sGroupRows = size_t( CPpuSignalTables::LSN_ENTRIES ) * _ptTables.ui32Groups * _ptTables.ui32Parities;
		_ptTables.vGroups.assign( sGroupRows * LSN_TAPS + 8, 0.0f );
		float * pfGroups = _ptTables.vGroups.data();
		while ( (reinterpret_cast<uintptr_t>(pfGroups) & 31) != 0 ) { ++pfGroups; }
		_ptTables.pfGroups = pfGroups;

		for ( size_t E = 0; E < CPpuSignalTables::LSN_ENTRIES; ++E ) {
			const double dWeight = (E == CPpuSignalTables::LSN_SYNC) ? LSN_SYNC_WEIGHT : 1.0;
			for ( uint32_t V = 0; V < _ptTables.ui32Variants; ++V ) {
				const uint32_t ui32Offset = (ui32Spd * V) % ui32Spc;
				const uint32_t ui32Phase = (ui32Spd * (V + 1)) % ui32Phases;
				for ( uint32_t P = 0; P < _ptTables.ui32Parities; ++P ) {
					const float * pfSignal = CPpuSignalTables::Entry( _bPal ? CPpuSignalTables::Pal( P ) : CPpuSignalTables::Ntsc(), E ) + ui32Phase;
					float * pfDst = pfTable + ((E * _ptTables.ui32Variants + V) * _ptTables.ui32Parities + P) * LSN_TAPS;
					for ( uint32_t M = 0; M < LSN_TAPS; ++M ) {
						double dAcc = 0.0;
						for ( uint32_t J = 0; J < ui32Spd; ++J ) {
							const int64_t i64Tap = int64_t( M ) * ui32Spc - int64_t( ui32Offset + J );
							if ( i64Tap < 0 || i64Tap >= int64_t( sTaps ) ) { continue; }
							dAcc += vKernel[size_t( i64Tap )] * ((double( pfSignal[J] ) - dBlank) * dNorm * dWeight);
						}
						pfDst[M] = float( dAcc );
					}
				}
			}
			for ( uint32_t V = 0; V < _ptTables.ui32Variants; ++V ) {
				if ( !_ptTables.vGroupLen[V] ) { continue; }
				for ( uint32_t P = 0; P < _ptTables.ui32Parities; ++P ) {
					float * pfDst = pfGroups + ((E * _ptTables.ui32Groups + _ptTables.vGroupIdx[V]) * _ptTables.ui32Parities + P) * LSN_TAPS;
					for ( uint32_t D = 0; D < _ptTables.vGroupLen[V]; ++D ) {
						const float * pfSrc = pfTable + ((E * _ptTables.ui32Variants + (V + D) % _ptTables.ui32Variants) * _ptTables.ui32Parities + P) * LSN_TAPS;
						for ( uint32_t M = 0; M < LSN_TAPS; ++M ) { pfDst[M] += pfSrc[M]; }
					}
				}
			}
		}
		return true;
	}

}	// namespace lsn
