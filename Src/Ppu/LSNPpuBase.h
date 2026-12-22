/**
 * Copyright L. Spiro 2025
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The base class for all PPU's.
 */


#pragma once


#include "../LSNLSpiroNes.h"
#include "../Bus/LSNBus.h"

#include <atomic>
#include <vector>

namespace lsn {

	/**
	 * Class CPpuBase
	 * \brief The base class for all CPU's.
	 *
	 * Description: The base class for all CPU's.
	 */
	class CPpuBase {
	public :
		CPpuBase( CCpuBus * _pbBus ) :
			m_ui64Cycle( 0 ),
			m_pbBus( _pbBus ) {
		}


		// == Types.
		/**
		 * Struct LSN_DOT_FRAME
		 * \brief The output index of every dot of a frame.
		 *
		 * Description: The output index of every dot of a frame, including the dots outside of the 256-by-240 display area (borders,
		 *	blanking, and sync).  Each dot holds the 9-bit index (emphasis, luma, and hue) that the PPU would output if that dot were part of
		 *	the drawable area:  the rendered pixel inside the display area and the backdrop color elsewhere.  Which dots are sync, blanking,
		 *	or color burst is decided by the region's video timing (see CPpuSignalExport), not stored here.
		 */
		struct LSN_DOT_FRAME {
			std::vector<uint16_t>						vDots;											/**< The dots, row by row (scanline * dots-per-scanline + dot). */
			uint64_t									ui64FirstCycle = 0;								/**< The PPU cycle of the first dot that was output (dot 0, or dot 1 if dot 0 was skipped). */
			uint64_t									ui64Frame = 0;									/**< The PPU frame counter during this frame. */
			bool										bSkippedDot = false;							/**< True if dot 0 of scanline 0 was skipped (odd frames with rendering enabled on some regions). */
		};


		// == Functions.
		/**
		 * Gets the cycle count.
		 *
		 * \return Returns the cycle count.
		 */
		inline uint64_t									GetCycleCount() const { return m_ui64Cycle; }

		/**
		 * Copies the last 2 complete frames of dots.  Can be called from any thread while the PPU runs.
		 *
		 * \param _dfPrevious Receives the frame before the last complete frame.
		 * \param _dfLast Receives the last complete frame.
		 * \return Returns false if fewer than 2 frames have completed since the last reset, or on allocation failure.
		 */
		bool											CopyDotFrames( LSN_DOT_FRAME &_dfPrevious, LSN_DOT_FRAME &_dfLast ) const {
			for ( uint32_t T = 0; T < 8; ++T ) {
				const uint64_t ui64Done = m_aui64DotFramesDone.load( std::memory_order_acquire );
				if ( ui64Done < 2 ) { return false; }
				try {
					_dfPrevious = m_dfDotFrames[(ui64Done-2)%LSN_DOT_FRAMES];
					_dfLast = m_dfDotFrames[(ui64Done-1)%LSN_DOT_FRAMES];
				}
				catch ( ... ) { return false; }
				if ( m_aui64DotFramesDone.load( std::memory_order_acquire ) - ui64Done < LSN_DOT_FRAMES - 2 ) { return true; }
			}
			return false;
		}

		/**
		 * Gets the dots of the frame that holds the dot output on a given PPU cycle, and the position of that dot in it.  Only the frame
		 *	being written and the frame before it can be found.  Call only on the emulation thread (between PPU cycles).
		 *
		 * \param _ui64Cycle The PPU cycle on which the dot was output (less than GetCycleCount()).
		 * \param _sPos Receives the position of the dot in the frame (scanline * dots-per-scanline + dot).
		 * \return Returns the dots of the frame, or nullptr if the dot is no longer kept.
		 */
		inline const uint16_t *							DotsOfCycle( uint64_t _ui64Cycle, size_t &_sPos ) const {
			const uint64_t ui64Done = m_aui64DotFramesDone.load( std::memory_order_relaxed );
			const LSN_DOT_FRAME & dfCur = m_dfDotFrames[ui64Done%LSN_DOT_FRAMES];
			if LSN_LIKELY( !m_bDotFrameStart && _ui64Cycle >= dfCur.ui64FirstCycle ) {
				_sPos = size_t( _ui64Cycle - dfCur.ui64FirstCycle ) + (dfCur.bSkippedDot ? 1 : 0);
				return dfCur.vDots.data();
			}
			if ( !ui64Done ) { return nullptr; }
			const LSN_DOT_FRAME & dfPrev = m_dfDotFrames[(ui64Done-1)%LSN_DOT_FRAMES];
			if ( _ui64Cycle < dfPrev.ui64FirstCycle ) { return nullptr; }
			_sPos = size_t( _ui64Cycle - dfPrev.ui64FirstCycle ) + (dfPrev.bSkippedDot ? 1 : 0);
			return dfPrev.vDots.data();
		}

		/**
		 * Determines whether rendering (the background or sprites) is enabled, so the PPU fetches from memory on the rendered scanlines.
		 *
		 * \return Returns true if rendering is enabled.
		 */
		inline bool										RenderingEnabled() const { return m_bRenderingEnabled; }


	protected :
		// == Enumerations.
		/** The number of frames of dots kept.  The last 2 complete frames can be copied while a third is written, with room for 1 more frame to
		 *	complete during the copy. */
		enum : uint32_t {
			LSN_DOT_FRAMES								= 4
		};


		// == Members.
		uint64_t										m_ui64Cycle;									/**< The total PPU cycles that have ticked. */
		CCpuBus *										m_pbBus;										/**< Pointer to the bus. */
		LSN_DOT_FRAME									m_dfDotFrames[LSN_DOT_FRAMES];					/**< The frames of dots, written in turn. */
		std::atomic<uint64_t>							m_aui64DotFramesDone = 0;						/**< The number of frames of dots completed since the last reset. */
		uint16_t *										m_pui16Dots = nullptr;							/**< The dots of the frame being written. */
		bool											m_bDotFrameStart = true;						/**< True when the next dot is the first dot of a frame. */
		bool											m_bRenderingEnabled = false;					/**< True when rendering (the background or sprites) is enabled. */


		// == Functions.
		/**
		 * Allocates the frames of dots.
		 *
		 * \param _sDots The number of dots in a frame.
		 */
		void											InitDotFrames( size_t _sDots ) {
			for ( auto & dfFrame : m_dfDotFrames ) {
				dfFrame.vDots.assign( _sDots, 0x0F );
			}
			m_pui16Dots = m_dfDotFrames[0].vDots.data();
			m_aui64DotFramesDone = 0;
			m_bDotFrameStart = true;
		}

		/**
		 * Starts recording the frame that the next dot begins.
		 *
		 * \param _bSkippedDot True if dot 0 of scanline 0 was skipped.
		 */
		inline void										StartDotFrame( bool _bSkippedDot ) {
			LSN_DOT_FRAME & dfFrame = m_dfDotFrames[m_aui64DotFramesDone.load( std::memory_order_relaxed )%LSN_DOT_FRAMES];
			dfFrame.ui64FirstCycle = m_ui64Cycle;
			dfFrame.bSkippedDot = _bSkippedDot;
			m_bDotFrameStart = false;
		}

		/**
		 * Finishes the frame of dots being written and moves to the next.
		 *
		 * \param _ui64Frame The PPU frame counter of the finished frame.
		 */
		inline void										FinishDotFrame( uint64_t _ui64Frame ) {
			const uint64_t ui64Done = m_aui64DotFramesDone.load( std::memory_order_relaxed );
			m_dfDotFrames[ui64Done%LSN_DOT_FRAMES].ui64Frame = _ui64Frame;
			m_aui64DotFramesDone.store( ui64Done + 1, std::memory_order_release );
			m_pui16Dots = m_dfDotFrames[(ui64Done+1)%LSN_DOT_FRAMES].vDots.data();
			m_bDotFrameStart = true;
		}

		/**
		 * Discards the frames of dots (on a reset).  The frame being written is restarted.
		 */
		void											ResetDotFrames() {
			m_aui64DotFramesDone = 0;
			m_pui16Dots = m_dfDotFrames[0].vDots.data();
			m_bDotFrameStart = true;
		}
	};

}	// namespace lsn
