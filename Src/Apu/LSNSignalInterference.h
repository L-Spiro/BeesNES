/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Signal interference in the APU's audio:  the PPU's composite video signal and the mains hum of the power supply leaking
 *	into the audio.  On a real console the video signal adds a buzz at the line rate (about 15.7 kHz) and its harmonics, and at the frame
 *	rate, that changes with what is on the screen, and the rectified mains add a hum at twice the mains frequency.
 *
 *	Every dot of every frame (the picture, the borders, sync, and color burst) is converted to its composite signal (24 to 32 signals per
 *	CPU cycle) and decimated through a Kaiser-windowed sinc filter (a stopband of at least 137 dB from 25 kHz below the output rate, flat
 *	to 25 kHz) to 1 sample per block of LSN_BLOCK_DOTS (12 or 16) dots, which is a whole number of CPU cycles (4, or 5 on PAL).  The
 *	samples are linearly interpolated back to the APU rate.  Because the filter is linear, the
 *	contribution of each dot to the next LSN_TAPS samples is precomputed per output index, subcarrier phase, position within the block,
 *	and (on PAL) scanline parity, and the table holds running sums across each block:  a run of dots with the same output index costs 1
 *	or 2 vector additions, and a block of 1 color (flat colors, borders, sync, and blanking, which is most of a frame) costs 1.  The dots
 *	are processed in batches of LSN_BATCH blocks, so the interference is about 64 to 80 CPU cycles (about 40 microseconds) behind the
 *	APU.  The tables are built only for the running region, and only while the interference is enabled.
 *
 *	The coupling is fitted to recordings of a console (the 240p test suite's black, white, and SMPTE-bar screens):
 *	- The picture couples mostly at high frequencies:  the line-rate buzz follows the picture, but its level over a frame (the brightness)
 *		comes through at only LSN_LOW_GAIN of that (a shelf at LSN_SHELF_HZ), so a bright screen does not add a strong 60 Hz buzz.
 *	- Sync couples at only LSN_SYNC_WEIGHT of its signal level (a black screen is almost silent at the line rate).
 *	- The PPU's memory fetches add LSN_ACTIVITY on the scanlines it fetches on while rendering is enabled, so vertical blanking (when it
 *		does not fetch) adds a buzz at the frame rate whatever the screen shows.
 *	- Mains hum (the ripple of the console's rectified power supply, mostly at twice the mains frequency) is added at the mains frequency
 *		of the region (MainsHz()).  Its harmonics were measured from the same recordings.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "../Ppu/LSNPpuBase.h"

#include <cstring>
#include <memory>
#include <vector>

#if defined( __AVX__ ) || defined( __SSE2__ ) || defined( _M_X64 )
#include <immintrin.h>
#endif	// #if defined( __AVX__ ) || defined( __SSE2__ ) || defined( _M_X64 )

#pragma warning( push )
#pragma warning( disable : 4324 )	// warning C4324: 'lsn::CSignalInterference': structure was padded due to alignment specifier

namespace lsn {

	/**
	 * Class CSignalInterference
	 * \brief Signal interference (the PPU's composite video signal and mains hum) in the APU's audio.
	 *
	 * Description: Signal interference in the APU's audio.  Call Tick() once per APU cycle, on the emulation thread, after the PPU has ticked
	 *	up to the same moment; it returns the interference for 1 APU sample, in units of the full composite signal (sync to white = 1).
	 */
	class CSignalInterference {
	public :
		// == Enumerations.
		enum : uint32_t {
			LSN_TAPS									= 16,											/**< The output samples (blocks) each dot contributes to (the length of the decimation filter in blocks). */
			LSN_BATCH									= 16,											/**< The blocks between batches (64 to 80 CPU cycles, and so about the delay of the interference). */
			LSN_MAX_BLOCK_DOTS							= 16,											/**< The most dots in a block. */
		};

		static constexpr double							LSN_SYNC_WEIGHT = 0.075;						/**< How strongly sync couples, relative to the picture. */
		static constexpr float							LSN_LOW_GAIN = 0.06f;							/**< How strongly the picture couples below LSN_SHELF_HZ, relative to above it. */
		static constexpr double							LSN_SHELF_HZ = 3000.0;							/**< The corner of the shelf between the low and high coupling of the picture. */
		static constexpr float							LSN_ACTIVITY = 0.22f;							/**< The level added while the PPU fetches from memory (rendering enabled on a rendered or pre-render scanline). */


		// == Functions.
		/**
		 * Prepares for a region.  The tables are not built until Tick() first needs them.
		 *
		 * \param _pmRegion The region of the PPU.
		 * \param _ui32CpuDiv The master clocks per CPU cycle of the region.
		 */
		void											SetRegion( LSN_PPU_METRICS _pmRegion, uint32_t _ui32CpuDiv );

		/**
		 * Releases the tables (when the system is no longer running or the interference is disabled), so that only the running region
		 *	keeps its tables in memory.
		 */
		void											Release();

		/**
		 * Gets the mains frequency of a region:  60 Hz for NTSC-M (North America), NTSC-J (Japan; western Japan, where Nintendo is, uses
		 *	60 Hz), and PAL-M (Brazil), and 50 Hz for PAL, Dendy, and PAL-N.
		 *
		 * \param _pmRegion The region.
		 * \return Returns the mains frequency of the region, in Hz.
		 */
		static double									MainsHz( LSN_PPU_METRICS _pmRegion );

		/**
		 * Gets the interference for 1 APU sample.  Every LSN_BATCH blocks, the dots the PPU has output since the last batch are added.
		 *
		 * \param _pbPpu The PPU.
		 * \return Returns the interference, in units of the full composite signal (sync to white = 1), relative to the blanking level.
		 */
		inline float									Tick( const CPpuBase &_pbPpu ) {
			if LSN_UNLIKELY( m_ui32BlockPhase == 0 ) { NextBlock( _pbPpu ); }
			--m_ui32BlockPhase;
			m_fCur += m_fStep;
			return m_fCur;
		}


	protected :
		// == Enumerations.
		enum : uint16_t {
			LSN_SKIP									= 0xFFFF,										/**< A map code for a dot that adds nothing (blanking). */
			LSN_DYNAMIC									= 0x8000,										/**< A map flag:  the entry is the output index of the dot (the picture, the borders, and the pulse). */
			LSN_GREY									= 0x4000,										/**< A map flag:  only the luma bits of the output index are used (the 2C02 pulse). */
			LSN_ODD										= 0x2000,										/**< A map flag:  the scanline of the signal is odd (selects the PAL phase alternation). */
			LSN_FETCH_START								= 0x1000,										/**< A map flag:  the PPU starts fetching on this dot (the pre-render scanline). */
			LSN_FETCH_STOP								= 0x0800,										/**< A map flag:  the PPU stops fetching on this dot (the post-render scanline). */
			LSN_FETCH_MASK								= LSN_FETCH_START | LSN_FETCH_STOP,				/**< The map flags that change the fetching. */
			LSN_DELAY_MASK								= 0x0003,										/**< The map bits that give how many dots earlier the output index is read (the 2C07 picture). */
			LSN_ENTRY_MASK								= 0x03FF,										/**< The map bits that give the fixed entry (sync or color burst). */
		};

		enum : uint32_t {
			LSN_ACC_SIZE								= LSN_TAPS * 3 + 8,								/**< The floats in the accumulators. */
			LSN_ACC_WRAP								= LSN_TAPS * 2,									/**< When the head of the accumulators reaches this, the live values are moved back to the start. */
			LSN_MAX_GAP									= LSN_BATCH * LSN_MAX_BLOCK_DOTS * 4 + 256,		/**< More PPU cycles than this since the last batch means the APU was not ticking (or the PPU was reset), so the dots are skipped. */
			LSN_READY_SIZE								= 256,											/**< The finished samples that can wait to be returned (a power of 2). */
			LSN_HUM_BITS								= 10,											/**< The bits of the index into the table of the hum (1 << LSN_HUM_BITS points per cycle of the mains). */
		};


		// == Types.
		/**
		 * Struct LSN_TABLES
		 * \brief The precomputed contributions of the dots for one timing (shared by the regions with the same timing and color table).
		 *
		 * Description: The precomputed contributions of the dots.  The LSN_TAPS contributions of an entry for a variant (the position of
		 *	a dot in the period of the subcarrier phase and the block) and parity are at
		 *	pfTable + ((entry * ui32Variants + variant) * ui32Parities + parity) * LSN_TAPS, and hold the sum of the contributions of the
		 *	dots of that entry from the start of the variant's block up to and including the variant.
		 */
		struct LSN_TABLES {
			std::vector<float>							vTable;											/**< The running sums of the contributions, with room to align them. */
			const float *								pfTable = nullptr;								/**< The aligned running sums. */
			std::vector<float>							vStep;											/**< Per variant, the LSN_TAPS contributions of a step of 1 at the start of a dot, less 1 (the step itself is added to every later sample), with room to align them. */
			const float *								pfStep = nullptr;								/**< The aligned steps. */
			uint32_t									ui32Variants = 0;								/**< The variants (a whole number of blocks). */
			uint32_t									ui32Parities = 1;								/**< 2 for PAL (even and odd scanlines), otherwise 1. */
			uint32_t									ui32BlockDots = 12;								/**< The dots in a block. */
			uint32_t									ui32BlockCycles = 4;							/**< The CPU cycles in a block. */
		};

		/**
		 * Struct LSN_HUM_POINT
		 * \brief A point of the table of the mains hum.
		 *
		 * Description: A point of the table of the mains hum:  its value and the change per unit of phase to the next point.
		 */
		struct LSN_HUM_POINT {
			float										fValue;											/**< The hum at the point. */
			float										fSlope;											/**< The change in the hum per unit of phase (2^32 per cycle) to the next point. */
		};


		// == Members.
		std::shared_ptr<const LSN_TABLES>				m_ptTables;										/**< The tables of the region, or nullptr until needed. */
		const float *									m_pfTable = nullptr;							/**< The aligned running sums (m_ptTables->pfTable). */
		const float *									m_pfStep = nullptr;								/**< The steps per variant (m_ptTables->pfStep). */
		const LSN_HUM_POINT *							m_phpHum = nullptr;								/**< The table of the mains hum. */
		std::vector<uint16_t>							m_vMap;											/**< What each dot of a frame shows (row by row, as in CPpuBase::LSN_DOT_FRAME). */
		uint64_t										m_ui64NextCycle = 0;							/**< The PPU cycle of the next dot to add (the start of a block). */
		size_t											m_sHead = 0;									/**< The accumulator index of the next sample to finish. */
		uint32_t										m_ui32Variant = 0;								/**< The variant of the next dot to add. */
		uint32_t										m_ui32Variants = 12;							/**< The variants (m_ptTables->ui32Variants). */
		uint32_t										m_ui32ParityMask = 0;							/**< 1 for PAL, 0 otherwise. */
		uint32_t										m_ui32BlockDots = 12;							/**< The dots (PPU cycles) in a block. */
		uint32_t										m_ui32BlockCycles = 4;							/**< The CPU cycles in a block. */
		uint32_t										m_ui32BlockPhase = 0;							/**< The calls to Tick() until the next sample is started. */
		uint32_t										m_ui32Countdown = 0;							/**< The blocks until the next batch. */
		uint32_t										m_ui32ReadIdx = 0;								/**< The index of the next finished sample to return. */
		uint32_t										m_ui32WriteIdx = 0;								/**< The index at which the next finished sample is written. */
		uint32_t										m_ui32CpuDiv = 12;								/**< The master clocks per CPU cycle. */
		uint32_t										m_ui32Lines = 262;								/**< The scanlines per frame. */
		uint32_t										m_ui32HumPhase = 0;								/**< The phase of the mains hum (2^32 per cycle of the mains). */
		uint32_t										m_ui32HumInc = 0;								/**< The change in the phase of the mains hum per sample. */
		float											m_fCur = 0.0f;									/**< The interpolated value returned by the last call to Tick(). */
		float											m_fTarget = 0.0f;								/**< The sample being interpolated toward. */
		float											m_fStep = 0.0f;									/**< The change per call to Tick() while interpolating. */
		float											m_fInvBlockCycles = 0.25f;						/**< 1 / m_ui32BlockCycles. */
		float											m_fLevel = 0.0f;								/**< The fetch level added to every finished sample. */
		float											m_fShelf = 0.0f;								/**< The low-passed picture, of which (1 - LSN_LOW_GAIN) is removed. */
		float											m_fShelfK = 0.0f;								/**< The coefficient of the low pass of the shelf. */
		LSN_PPU_METRICS									m_pmRegion = LSN_PM_UNKNOWN;					/**< The region. */
		bool											m_bSynced = false;								/**< False until the position has been matched to the PPU. */
		bool											m_bAvx = false;									/**< True if AVX can be used. */
		bool											m_bFetchLine = false;							/**< True while the next dot is on a scanline on which the PPU fetches (if rendering is enabled). */
		bool											m_bRendering = false;							/**< The rendering state of the last batch. */
		bool											m_bLineKnown = false;							/**< False until m_bFetchLine has been found after a sync. */
		alignas( 32 ) float								m_fAcc[LSN_ACC_SIZE] = {};						/**< The samples of the picture being accumulated. */
		alignas( 32 ) float								m_fStepAcc[LSN_ACC_SIZE] = {};					/**< The band-limited edges of the fetch level being accumulated (kept apart from the picture so they skip the shelf). */
		float											m_fReady[LSN_READY_SIZE] = {};					/**< The finished samples waiting to be returned. */


		// == Functions.
		/**
		 * Starts interpolating toward the next finished sample (or holds the last one if none is ready), first running a batch every
		 *	LSN_BATCH blocks.
		 *
		 * \param _pbPpu The PPU.
		 */
		inline void										NextBlock( const CPpuBase &_pbPpu ) {
			if LSN_UNLIKELY( m_ui32Countdown == 0 ) { Batch( _pbPpu ); }
			--m_ui32Countdown;
			m_ui32BlockPhase = m_ui32BlockCycles;
			m_fCur = m_fTarget;
			if LSN_LIKELY( m_ui32ReadIdx != m_ui32WriteIdx ) { m_fTarget = m_fReady[(m_ui32ReadIdx++)&(LSN_READY_SIZE-1)]; }
			m_fStep = (m_fTarget - m_fCur) * m_fInvBlockCycles;
		}

		/**
		 * Adds the blocks of dots the PPU has output since the last batch and finishes their samples.
		 *
		 * \param _pbPpu The PPU.
		 */
		void											Batch( const CPpuBase &_pbPpu );

		/**
		 * Adds the runs of dots of a block (the dots of a block that is not all 1 color).
		 *
		 * \param _pui32Keys The map code (upper 16 bits) and output index or fixed entry (lower 16 bits) of each dot of the block.
		 * \param _ui32Variant The variant of the first dot of the block.
		 */
		void											AddRuns( const uint32_t * _pui32Keys, uint32_t _ui32Variant );

		/**
		 * Builds (or shares) the tables and the dot map of the region.
		 *
		 * \return Returns true if the tables are ready.
		 */
		bool											Acquire();

		/**
		 * Matches the position to the PPU:  the next dot to add is the first dot of the first block the PPU has not started, and the
		 *	accumulators are cleared.
		 *
		 * \param _ui64Cycle The PPU cycle of the next dot the PPU outputs.
		 */
		void											Sync( uint64_t _ui64Cycle );

		/**
		 * Finishes the sample at the head of the accumulators.
		 */
		inline void										Emit();

		/**
		 * Moves the live samples of the accumulators back to the start (when m_sHead reaches LSN_ACC_WRAP).  The caller sets m_sHead to 0.
		 */
		inline void										Rewind();

		/**
		 * Gets the mains hum at a phase (linearly interpolated between the points of the table).
		 *
		 * \param _phpHum The table of the hum.
		 * \param _ui32Phase The phase, where 2^32 is one cycle of the mains.
		 * \return Returns the hum.
		 */
		static inline float								Hum( const LSN_HUM_POINT * _phpHum, uint32_t _ui32Phase );

		/**
		 * Gets the table of the mains hum (one cycle of the mains, built on first use).
		 *
		 * \return Returns the (1 << LSN_HUM_BITS) points of the table.
		 */
		static const LSN_HUM_POINT *					HumTable();

		/**
		 * Changes the fetch level at the start of a dot of the block at the head of the accumulators.
		 *
		 * \param _fDelta The change in the level.
		 * \param _ui32Variant The variant of the dot.
		 */
		void											Step( float _fDelta, uint32_t _ui32Variant );

		/**
		 * Sets the fetching state from the next dot's position in its frame, without a step (after a sync).
		 *
		 * \param _sPos The position of the next dot in its frame.
		 */
		void											FindLine( size_t _sPos );

		/**
		 * Adds LSN_TAPS contributions to the accumulator.
		 *
		 * \param _pfDst The accumulator, at the sample of the block.
		 * \param _pfSrc The contributions (aligned to 32 bytes).
		 */
		inline void										Accumulate( float * _pfDst, const float * _pfSrc ) const;

		/**
		 * Adds the difference of 2 sets of LSN_TAPS contributions to the accumulator.
		 *
		 * \param _pfDst The accumulator, at the sample of the block.
		 * \param _pfAdd The contributions to add (aligned to 32 bytes).
		 * \param _pfSub The contributions to subtract (aligned to 32 bytes).
		 */
		inline void										AccumulateDiff( float * _pfDst, const float * _pfAdd, const float * _pfSub ) const;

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
		static bool										BuildTables( bool _bPal, uint32_t _ui32SamplesPerDot, uint32_t _ui32SamplesPerCycle, double _dSampleRate, LSN_TABLES &_ptTables );
	};



	// == Functions.
	/**
	 * Finishes the sample at the head of the accumulators.
	 */
	inline void CSignalInterference::Emit() {
		const float fThis = m_fAcc[m_sHead];
		m_fShelf += m_fShelfK * (fThis - m_fShelf);
		m_fReady[(m_ui32WriteIdx++)&(LSN_READY_SIZE-1)] = fThis - (1.0f - LSN_LOW_GAIN) * m_fShelf + m_fStepAcc[m_sHead] + m_fLevel + Hum( m_phpHum, m_ui32HumPhase );
		m_ui32HumPhase += m_ui32HumInc;
		m_fAcc[m_sHead] = 0.0f;
		m_fStepAcc[m_sHead] = 0.0f;
		if LSN_UNLIKELY( ++m_sHead == LSN_ACC_WRAP ) {
			Rewind();
			m_sHead = 0;
		}
	}

	/**
	 * Moves the live samples of the accumulators back to the start (when m_sHead reaches LSN_ACC_WRAP).  The caller sets m_sHead to 0.
	 */
	inline void CSignalInterference::Rewind() {
		std::memmove( m_fAcc, m_fAcc + m_sHead, (LSN_TAPS + 4) * sizeof( float ) );
		std::memset( m_fAcc + LSN_TAPS + 4, 0, (LSN_ACC_SIZE - (LSN_TAPS + 4)) * sizeof( float ) );
		std::memmove( m_fStepAcc, m_fStepAcc + m_sHead, (LSN_TAPS + 4) * sizeof( float ) );
		std::memset( m_fStepAcc + LSN_TAPS + 4, 0, (LSN_ACC_SIZE - (LSN_TAPS + 4)) * sizeof( float ) );
	}

	/**
	 * Gets the mains hum at a phase (linearly interpolated between the points of the table).
	 *
	 * \param _phpHum The table of the hum.
	 * \param _ui32Phase The phase, where 2^32 is one cycle of the mains.
	 * \return Returns the hum.
	 */
	inline float CSignalInterference::Hum( const LSN_HUM_POINT * _phpHum, uint32_t _ui32Phase ) {
		const LSN_HUM_POINT & hpThis = _phpHum[_ui32Phase>>(32-LSN_HUM_BITS)];
		return hpThis.fValue + hpThis.fSlope * float( _ui32Phase & ((1U << (32 - LSN_HUM_BITS)) - 1) );
	}

	/**
	 * Adds LSN_TAPS contributions to the accumulator.
	 *
	 * \param _pfDst The accumulator, at the sample of the block.
	 * \param _pfSrc The contributions (aligned to 32 bytes).
	 */
	inline void CSignalInterference::Accumulate( float * _pfDst, const float * _pfSrc ) const {
#ifdef __AVX__
		if LSN_LIKELY( m_bAvx ) {
			_mm256_storeu_ps( _pfDst, _mm256_add_ps( _mm256_loadu_ps( _pfDst ), _mm256_load_ps( _pfSrc ) ) );
			_mm256_storeu_ps( _pfDst + 8, _mm256_add_ps( _mm256_loadu_ps( _pfDst + 8 ), _mm256_load_ps( _pfSrc + 8 ) ) );
			return;
		}
#endif	// #ifdef __AVX__
#if defined( __SSE2__ ) || defined( _M_X64 )
		for ( uint32_t I = 0; I < LSN_TAPS; I += 4 ) {
			_mm_storeu_ps( _pfDst + I, _mm_add_ps( _mm_loadu_ps( _pfDst + I ), _mm_load_ps( _pfSrc + I ) ) );
		}
#else
		for ( uint32_t I = 0; I < LSN_TAPS; ++I ) {
			_pfDst[I] += _pfSrc[I];
		}
#endif	// #if defined( __SSE2__ ) || defined( _M_X64 )
	}

	/**
	 * Adds the difference of 2 sets of LSN_TAPS contributions to the accumulator.
	 *
	 * \param _pfDst The accumulator, at the sample of the block.
	 * \param _pfAdd The contributions to add (aligned to 32 bytes).
	 * \param _pfSub The contributions to subtract (aligned to 32 bytes).
	 */
	inline void CSignalInterference::AccumulateDiff( float * _pfDst, const float * _pfAdd, const float * _pfSub ) const {
#ifdef __AVX__
		if LSN_LIKELY( m_bAvx ) {
			_mm256_storeu_ps( _pfDst, _mm256_add_ps( _mm256_loadu_ps( _pfDst ), _mm256_sub_ps( _mm256_load_ps( _pfAdd ), _mm256_load_ps( _pfSub ) ) ) );
			_mm256_storeu_ps( _pfDst + 8, _mm256_add_ps( _mm256_loadu_ps( _pfDst + 8 ), _mm256_sub_ps( _mm256_load_ps( _pfAdd + 8 ), _mm256_load_ps( _pfSub + 8 ) ) ) );
			return;
		}
#endif	// #ifdef __AVX__
#if defined( __SSE2__ ) || defined( _M_X64 )
		for ( uint32_t I = 0; I < LSN_TAPS; I += 4 ) {
			_mm_storeu_ps( _pfDst + I, _mm_add_ps( _mm_loadu_ps( _pfDst + I ), _mm_sub_ps( _mm_load_ps( _pfAdd + I ), _mm_load_ps( _pfSub + I ) ) ) );
		}
#else
		for ( uint32_t I = 0; I < LSN_TAPS; ++I ) {
			_pfDst[I] += _pfAdd[I] - _pfSub[I];
		}
#endif	// #if defined( __SSE2__ ) || defined( _M_X64 )
	}

}	// namespace lsn

#pragma warning( pop )
