/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Plays an input-playback file:  decides which frame of the movie is in effect from the number of vertical blanks.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNInputMovie.h"

#include <atomic>


namespace lsn {

	/**
	 * Struct LSN_INPUT_MOVIE_OPTIONS
	 * \brief How an input-playback file is played.
	 *
	 * Description: How an input-playback file is played.
	 */
	struct LSN_INPUT_MOVIE_OPTIONS {
		std::vector<uint8_t>									vCustomPattern;							/**< The bytes of CInputMovie::LSN_RP_CUSTOM. */
		int32_t													i32FrameOffset = 0;						/**< Frames by which to delay (positive) or advance (negative) the input. */
		CInputMovie::LSN_RAM_PATTERN							rpRamPattern = CInputMovie::LSN_RP_FCEUX;	/**< The RAM pattern at power-on. */
		bool													bFromPowerOn = true;					/**< If true, the console is power-cycled and playback starts at power-on; otherwise it starts on the current frame. */
		bool													bRecordVideo = false;					/**< If true, a video is recorded from the start of playback to its end. */
	};

	/**
	 * Class CInputMoviePlayer
	 * \brief Plays an input-playback file:  decides which frame of the movie is in effect from the number of vertical blanks.
	 *
	 * Description: Plays an input-playback file:  decides which frame of the movie is in effect from the number of vertical blanks.
	 *	A row of the movie starts at the start of a vertical blank.  Start() is called on the UI thread while the emulation thread is
	 *	stopped; the rest are called on the emulation thread.
	 */
	class CInputMoviePlayer {
	public :
		// == Functions.
		/**
		 * Starts playing a movie.
		 *
		 * \param _imMovie The movie to play.  It is moved into the player.
		 * \param _ui64VBlank The current vertical-blank count of the PPU.
		 * \param _i32Offset The frames by which to delay (positive) or advance (negative) the input, on top of the format's own offset.
		 * \param _bPoweredOn If true, the console has just been powered on and the format's power-on offset applies; otherwise row 0 is in
		 *	effect from now until the next vertical blank.
		 */
		void													Start( CInputMovie &&_imMovie, uint64_t _ui64VBlank, int32_t _i32Offset, bool _bPoweredOn ) {
			m_imMovie = std::move( _imMovie );
			m_i32Offset = m_imMovie.InputOffset() - _i32Offset;
			m_ui64VBlank0 = _ui64VBlank;
			m_i64Base = _bPoweredOn ? 0 : -m_imMovie.InputOffset();
			m_i64Latches = 0;
			m_ui8Pending = 0;
			m_abActive = true;
		}

		/**
		 * Stops playing.
		 */
		void													Stop() { m_abActive = false; }

		/**
		 * Determines whether a movie is playing.
		 *
		 * \return Returns true if a movie is playing.
		 */
		inline bool												IsActive() const { return m_abActive; }

		/**
		 * Gets the movie.
		 *
		 * \return Returns the movie.
		 */
		inline const CInputMovie &								Movie() const { return m_imMovie; }

		/**
		 * Gets the row of the movie in effect at a vertical-blank count.  Negative before the movie starts; Movie().Frames().size() or more
		 *	after it ends.
		 *
		 * \param _ui64VBlank The vertical-blank count of the PPU.
		 * \return Returns the row of the movie in effect.
		 */
		inline int64_t											Row( uint64_t _ui64VBlank ) const {
			return m_i64Base + int64_t( _ui64VBlank - m_ui64VBlank0 ) + m_i64Latches + m_i32Offset;
		}

		/**
		 * Called when the game latches the controllers (OUT0 goes from 1 to 0).  If the movie ends a row at each latch, the next row
		 *	starts.
		 */
		inline void												Latched() {
			if ( m_imMovie.RowPerLatch() ) { ++m_i64Latches; }
		}

		/**
		 * Gets the buttons of a controller at a vertical-blank count.
		 *
		 * \param _ui64VBlank The vertical-blank count of the PPU.
		 * \param _sPort The controller (0 or 1).
		 * \return Returns the buttons (LSN_INPUT_BITS) of the controller.
		 */
		inline uint8_t											Buttons( uint64_t _ui64VBlank, size_t _sPort ) const {
			const int64_t i64Row = Row( _ui64VBlank );
			if ( i64Row < 0 || i64Row >= int64_t( m_imMovie.Frames().size() ) || _sPort >= 2 ) { return 0; }
			return m_imMovie.Frames()[size_t( i64Row )].ui8Ports[_sPort];
		}

		/**
		 * Called at the end of each frame's picture, shortly before the next vertical blank starts the next row.  Finds the command that
		 *	takes effect at the start of the next row.
		 *
		 * \param _ui64VBlank The vertical-blank count of the PPU.
		 * \param _bEnded Receives true if the next row is past the end of the movie.
		 * \return Returns the LSN_COMMANDS that take effect at the start of the next row.
		 */
		uint8_t													FrameEnd( uint64_t _ui64VBlank, bool &_bEnded ) {
			const int64_t i64Next = Row( _ui64VBlank + 1 );
			_bEnded = i64Next >= int64_t( m_imMovie.Frames().size() );
			const int64_t i64Cmd = i64Next - int64_t( m_imMovie.CommandDelay() );
			uint8_t ui8Ret = 0;
			if ( i64Cmd >= 0 && i64Cmd < int64_t( m_imMovie.Frames().size() ) ) { ui8Ret = m_imMovie.Frames()[size_t( i64Cmd )].ui8Commands; }
			m_i64PendingRow = i64Next;
			m_ui8Pending = ui8Ret;
			return ui8Ret;
		}

		/**
		 * Gets and clears the pending commands.
		 *
		 * \return Returns the LSN_COMMANDS found by FrameEnd() that have not been carried out.
		 */
		inline uint8_t											TakePending() {
			const uint8_t ui8Ret = m_ui8Pending;
			m_ui8Pending = 0;
			return ui8Ret;
		}

		/**
		 * Called after the console has been power-cycled for a command:  the row that the command started becomes row 0 of a new power-on
		 *	(the format's power-on offset applies from it).
		 */
		void													PoweredOn() {
			m_ui64VBlank0 = 0;
			m_i64Base = m_i64PendingRow;
			m_i64Latches = 0;
		}

		/**
		 * Called after the console has been reset for a command:  skips the rows that the emulator that made the movie spends without a
		 *	vertical blank after a reset.
		 */
		void													WasReset() {
			m_i64Base += m_imMovie.ResetRows();
		}


	protected :
		// == Members.
		/** The movie. */
		CInputMovie												m_imMovie;
		/** The vertical-blank count at which row m_i64Base is in effect (before the offset). */
		uint64_t												m_ui64VBlank0 = 0;
		/** The row at m_ui64VBlank0 (before the offset). */
		int64_t													m_i64Base = 0;
		/** The rows that controller latches have ended since m_ui64VBlank0. */
		int64_t													m_i64Latches = 0;
		/** The row whose commands are pending. */
		int64_t													m_i64PendingRow = 0;
		/** The offset added to every row. */
		int32_t													m_i32Offset = 0;
		/** The pending commands. */
		uint8_t													m_ui8Pending = 0;
		/** Whether a movie is playing. */
		std::atomic<bool>										m_abActive = false;
	};

}	// namespace lsn
