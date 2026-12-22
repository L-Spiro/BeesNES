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
 *	additions at run time.  The dots that start in the same CPU cycle are also precomputed as a group for when they all show the same
 *	thing (flat colors, borders, sync, and blanking, which is most of a frame), so such a CPU cycle costs LSN_TAPS additions in all.
 *	The dots are processed in batches of LSN_BATCH CPU cycles, so the interference is LSN_BATCH CPU cycles (about 36 microseconds)
 *	behind the APU.  The tables are built only for the running region, and only while the interference is enabled.
 *
 *	The coupling is fitted to recordings of a console (the 240p test suite's black, white, and SMPTE-bar screens):
 *	- The picture couples mostly at high frequencies:  the line-rate buzz follows the picture, but its level over a frame (the brightness)
 *		comes through at only LSN_LOW_GAIN of that (a shelf at LSN_SHELF_HZ), so a bright screen does not add a strong 60 Hz buzz.
 *	- Sync couples at only LSN_SYNC_WEIGHT of its signal level (a black screen is almost silent at the line rate).
 *	- The PPU's memory fetches add LSN_ACTIVITY on the scanlines it fetches on while rendering is enabled, so vertical blanking (when it
 *		does not fetch) adds a buzz at the frame rate whatever the screen shows.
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
#pragma warning( disable : 4324 )	// warning C4324: 'lsn::CPpuInterference': structure was padded due to alignment specifier

namespace lsn {

	/**
	 * Class CPpuInterference
	 * \brief Interference from the PPU's composite video signal in the APU's audio.
	 *
	 * Description: Interference from the PPU's composite video signal in the APU's audio.  Call Tick() once per APU cycle, on the
	 *	emulation thread, after the PPU has ticked up to the same moment; it returns the interference for 1 APU sample, in units of the
	 *	full composite signal (sync to white = 1).
	 */
	class CPpuInterference {
	public :
		// == Enumerations.
		enum : uint32_t {
			LSN_TAPS									= 24,											/**< The APU samples each dot contributes to (the length of the decimation filter in CPU cycles). */
			LSN_BATCH									= 64,											/**< The CPU cycles processed at a time (and so the delay of the interference). */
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
		 * Gets the interference for 1 APU sample.  Every LSN_BATCH calls, the dots the PPU has output since the last batch are added.
		 *
		 * \param _pbPpu The PPU.
		 * \return Returns the interference, in units of the full composite signal (sync to white = 1), relative to the blanking level.
		 */
		inline float									Tick( const CPpuBase &_pbPpu ) {
			if LSN_UNLIKELY( m_ui32Countdown == 0 ) { Batch( _pbPpu ); }
			--m_ui32Countdown;
			if LSN_UNLIKELY( m_ui32ReadIdx == m_ui32WriteIdx ) { return 0.0f; }
			return m_fReady[(m_ui32ReadIdx++)&(LSN_READY_SIZE-1)];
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
			LSN_ACC_SIZE								= LSN_TAPS * 3 + 8,								/**< The floats in the accumulator. */
			LSN_ACC_WRAP								= LSN_TAPS * 2,									/**< When the head of the accumulator reaches this, the live values are moved back to the start. */
			LSN_MAX_GAP									= LSN_BATCH * 8 + 64,							/**< More PPU cycles than this since the last batch means the APU was not ticking (or the PPU was reset), so the dots are skipped. */
			LSN_READY_SIZE								= 256,											/**< The finished APU samples that can wait to be returned (a power of 2 above LSN_BATCH * 2). */
		};


		// == Types.
		/**
		 * Struct LSN_TABLES
		 * \brief The precomputed contributions of the dots for one timing (shared by the regions with the same timing and color table).
		 *
		 * Description: The precomputed contributions of the dots.  The LSN_TAPS contributions of an entry for a variant and parity are at
		 *	pfTable + ((entry * ui32Variants + variant) * ui32Parities + parity) * LSN_TAPS.  The contributions of a whole group (the dots
		 *	that start in the same CPU cycle, all with the same entry) whose first dot has a variant with group index G are at
		 *	pfGroups + ((entry * ui32Groups + G) * ui32Parities + parity) * LSN_TAPS.
		 */
		struct LSN_TABLES {
			std::vector<float>							vTable;											/**< The contributions, with room to align them. */
			const float *								pfTable = nullptr;								/**< The aligned contributions. */
			std::vector<float>							vGroups;										/**< The contributions of whole groups, with room to align them. */
			const float *								pfGroups = nullptr;								/**< The aligned contributions of whole groups. */
			uint32_t									ui32Variants = 0;								/**< The variants (the PPU cycles before the subcarrier phase and the position within the CPU cycle repeat). */
			uint32_t									ui32Groups = 0;									/**< The groups (CPU cycles) in the variants. */
			uint32_t									ui32Parities = 1;								/**< 2 for PAL (even and odd scanlines), otherwise 1. */
			std::vector<uint8_t>						vCycleStep;										/**< Per variant, the CPU cycles from the start of the dot to the start of the next dot (0 or 1). */
			std::vector<uint8_t>						vGroupLen;										/**< Per variant, the dots in its group if the variant starts a group, otherwise 0. */
			std::vector<uint16_t>						vGroupIdx;										/**< Per variant, the index of its group if the variant starts a group. */
			std::vector<float>							vStep;											/**< Per variant, the LSN_TAPS contributions of a step of 1 at the start of a dot, less 1 (the step itself is added to every later sample), with room to align them. */
			const float *								pfStep = nullptr;								/**< The aligned steps. */
		};


		// == Members.
		std::shared_ptr<const LSN_TABLES>				m_ptTables;										/**< The tables of the region, or nullptr until needed. */
		const float *									m_pfTable = nullptr;							/**< The aligned contributions (m_ptTables->pfTable). */
		const float *									m_pfGroups = nullptr;							/**< The aligned contributions of whole groups (m_ptTables->pfGroups). */
		const uint8_t *									m_pui8CycleStep = nullptr;						/**< The CPU-cycle steps per variant (m_ptTables->vCycleStep). */
		const uint8_t *									m_pui8GroupLen = nullptr;						/**< The group lengths per variant (m_ptTables->vGroupLen). */
		const uint16_t *								m_pui16GroupIdx = nullptr;						/**< The group indices per variant (m_ptTables->vGroupIdx). */
		const float *									m_pfStep = nullptr;								/**< The steps per variant (m_ptTables->pfStep). */
		std::vector<uint16_t>							m_vMap;											/**< What each dot of a frame shows (row by row, as in CPpuBase::LSN_DOT_FRAME). */
		uint64_t										m_ui64NextCycle = 0;							/**< The PPU cycle of the next dot to add. */
		size_t											m_sHead = 0;									/**< The accumulator index of the next APU sample to finish. */
		uint32_t										m_ui32Variant = 0;								/**< The variant of the next dot to add. */
		uint32_t										m_ui32Variants = 1;								/**< The variants (m_ptTables->ui32Variants). */
		uint32_t										m_ui32Groups = 1;								/**< The groups (m_ptTables->ui32Groups). */
		uint32_t										m_ui32ParityMask = 0;							/**< 1 for PAL, 0 otherwise. */
		uint32_t										m_ui32Ahead = 0;								/**< How many APU samples after the next sample to finish the next dot's CPU cycle is. */
		uint32_t										m_ui32Countdown = 0;							/**< The calls to Tick() until the next batch. */
		uint32_t										m_ui32ReadIdx = 0;								/**< The index of the next finished APU sample to return. */
		uint32_t										m_ui32WriteIdx = 0;								/**< The index at which the next finished APU sample is written. */
		uint32_t										m_ui32CpuDiv = 12;								/**< The master clocks per CPU cycle. */
		uint32_t										m_ui32Lines = 262;								/**< The scanlines per frame. */
		float											m_fLevel = 0.0f;								/**< The fetch level added to every finished sample. */
		float											m_fShelf = 0.0f;								/**< The low-passed picture, of which (1 - LSN_LOW_GAIN) is removed. */
		float											m_fShelfK = 0.0f;								/**< The coefficient of the low pass of the shelf. */
		LSN_PPU_METRICS									m_pmRegion = LSN_PM_UNKNOWN;					/**< The region. */
		bool											m_bSynced = false;								/**< False until the position has been matched to the PPU. */
		bool											m_bAvx = false;									/**< True if AVX can be used. */
		bool											m_bFetchLine = false;							/**< True while the next dot is on a scanline on which the PPU fetches (if rendering is enabled). */
		bool											m_bRendering = false;							/**< The rendering state of the last batch. */
		bool											m_bLineKnown = false;							/**< False until m_bFetchLine has been found after a sync. */
		alignas( 32 ) float								m_fAcc[LSN_ACC_SIZE] = {};						/**< The APU samples being accumulated. */
		float											m_fStepAcc[LSN_ACC_SIZE] = {};					/**< The band-limited edges of the fetch level being accumulated (kept apart from the picture so they skip the shelf). */
		float											m_fReady[LSN_READY_SIZE] = {};					/**< The finished APU samples waiting to be returned. */


		// == Functions.
		/**
		 * Adds the dots the PPU has output since the last batch and finishes the APU samples they complete.
		 *
		 * \param _pbPpu The PPU.
		 */
		void											Batch( const CPpuBase &_pbPpu );

		/**
		 * Builds (or shares) the tables and the dot map of the region.
		 *
		 * \return Returns true if the tables are ready.
		 */
		bool											Acquire();

		/**
		 * Matches the position to the PPU:  the next dot to add is the next dot the PPU outputs, and the accumulator and the finished
		 *	samples are cleared.
		 *
		 * \param _ui64Cycle The PPU cycle of the next dot.
		 */
		void											Sync( uint64_t _ui64Cycle );

		/**
		 * Finishes the APU samples whose dots have all been added (while the next dot belongs to a later CPU cycle).
		 */
		inline void										Finish();

		/**
		 * Changes the fetch level at the start of the next dot to add.
		 *
		 * \param _fDelta The change in the level.
		 */
		void											Step( float _fDelta );

		/**
		 * Sets the fetching state from the next dot's position in its frame, without a step (after a sync).
		 *
		 * \param _sPos The position of the next dot in its frame.
		 */
		void											FindLine( size_t _sPos );

		/**
		 * Adds the LSN_TAPS contributions of a dot or a group to the accumulator.
		 *
		 * \param _pfDst The accumulator, at the APU sample of the dot's CPU cycle.
		 * \param _pfSrc The contributions (aligned to 32 bytes).
		 */
		inline void										Accumulate( float * _pfDst, const float * _pfSrc ) const;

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
	 * Finishes the APU samples whose dots have all been added (while the next dot belongs to a later CPU cycle).
	 */
	inline void CPpuInterference::Finish() {
		while ( m_ui32Ahead ) {
			const float fThis = m_fAcc[m_sHead];
			m_fShelf += m_fShelfK * (fThis - m_fShelf);
			m_fReady[(m_ui32WriteIdx++)&(LSN_READY_SIZE-1)] = fThis - (1.0f - LSN_LOW_GAIN) * m_fShelf + m_fStepAcc[m_sHead] + m_fLevel;
			m_fAcc[m_sHead] = 0.0f;
			m_fStepAcc[m_sHead] = 0.0f;
			--m_ui32Ahead;
			if LSN_UNLIKELY( ++m_sHead == LSN_ACC_WRAP ) {
				std::memmove( m_fAcc, m_fAcc + m_sHead, (LSN_TAPS + 4) * sizeof( float ) );
				std::memset( m_fAcc + LSN_TAPS + 4, 0, (LSN_ACC_SIZE - (LSN_TAPS + 4)) * sizeof( float ) );
				std::memmove( m_fStepAcc, m_fStepAcc + m_sHead, (LSN_TAPS + 4) * sizeof( float ) );
				std::memset( m_fStepAcc + LSN_TAPS + 4, 0, (LSN_ACC_SIZE - (LSN_TAPS + 4)) * sizeof( float ) );
				m_sHead = 0;
			}
		}
	}

	/**
	 * Adds the LSN_TAPS contributions of a dot or a group to the accumulator.
	 *
	 * \param _pfDst The accumulator, at the APU sample of the dot's CPU cycle.
	 * \param _pfSrc The contributions (aligned to 32 bytes).
	 */
	inline void CPpuInterference::Accumulate( float * _pfDst, const float * _pfSrc ) const {
#ifdef __AVX__
		if LSN_LIKELY( m_bAvx ) {
			for ( uint32_t I = 0; I < LSN_TAPS; I += 8 ) {
				_mm256_storeu_ps( _pfDst + I, _mm256_add_ps( _mm256_loadu_ps( _pfDst + I ), _mm256_load_ps( _pfSrc + I ) ) );
			}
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

}	// namespace lsn

#pragma warning( pop )
