/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: An SST39SF0x0 flash-ROM command decoder (byte program, 4-kilobyte sector erase, and chip erase), used by self-flashing boards.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include <cstring>

namespace lsn {

	/**
	 * Class CFlashSst39
	 * \brief An SST39SF0x0 flash-ROM command decoder.
	 *
	 * Description: An SST39SF0x0 flash-ROM command decoder (byte program, 4-kilobyte sector erase, and chip erase), used by self-flashing boards.
	 */
	class CFlashSst39 {
	public :
		// == Functions.
		/**
		 * Returns the command decoder to its idle state.
		 */
		void											Reset() {
			m_ui8State = 0;
		}

		/**
		 * Determines whether any program or erase command has changed the ROM since the last call to ClearModified().
		 *
		 * \return Returns true if the ROM has been changed.
		 */
		bool											Modified() const { return m_bModified; }

		/**
		 * Clears the modified flag.
		 */
		void											ClearModified() { m_bModified = false; }

		/**
		 * Handles a CPU write that reaches the flash chip.
		 *
		 * \param _pui8Rom The flash contents.
		 * \param _sSize The size of _pui8Rom.
		 * \param _ui32ChipAddr The address on the chip's address pins.
		 * \param _ui8Val The value written.
		 */
		void											Write( uint8_t * _pui8Rom, size_t _sSize, uint32_t _ui32ChipAddr, uint8_t _ui8Val ) {
			if ( !_sSize ) { return; }
			const uint32_t ui32Cmd = _ui32ChipAddr & 0x7FFF;
			if ( m_ui8State == LSN_S_PROGRAM ) {
				_pui8Rom[_ui32ChipAddr % _sSize] &= _ui8Val;
				m_bModified = true;
				m_ui8State = LSN_S_IDLE;
				return;
			}
			if ( _ui8Val == 0xF0 ) {
				m_ui8State = LSN_S_IDLE;
				return;
			}
			switch ( m_ui8State ) {
				case LSN_S_IDLE : {}
				case LSN_S_ERASE_SETUP : {
					m_ui8State = (ui32Cmd == 0x5555 && _ui8Val == 0xAA) ? uint8_t( m_ui8State + 1 ) : uint8_t( LSN_S_IDLE );
					break;
				}
				case LSN_S_UNLOCK1 : {}
				case LSN_S_ERASE_UNLOCK1 : {
					m_ui8State = (ui32Cmd == 0x2AAA && _ui8Val == 0x55) ? uint8_t( m_ui8State + 1 ) : uint8_t( LSN_S_IDLE );
					break;
				}
				case LSN_S_UNLOCK2 : {
					if ( ui32Cmd == 0x5555 && _ui8Val == 0xA0 ) { m_ui8State = LSN_S_PROGRAM; }
					else if ( ui32Cmd == 0x5555 && _ui8Val == 0x80 ) { m_ui8State = LSN_S_ERASE_SETUP; }
					else { m_ui8State = LSN_S_IDLE; }
					break;
				}
				case LSN_S_ERASE_UNLOCK2 : {
					if ( _ui8Val == 0x30 ) {
						size_t sStart = (size_t( _ui32ChipAddr ) % _sSize) & ~size_t( 0xFFF );
						std::memset( _pui8Rom + sStart, 0xFF, std::min<size_t>( 0x1000, _sSize - sStart ) );
						m_bModified = true;
					}
					else if ( ui32Cmd == 0x5555 && _ui8Val == 0x10 ) {
						std::memset( _pui8Rom, 0xFF, _sSize );
						m_bModified = true;
					}
					m_ui8State = LSN_S_IDLE;
					break;
				}
				default : {
					m_ui8State = LSN_S_IDLE;
				}
			}
		}


	protected :
		// == Enumerations.
		/** Command-decoder states. */
		enum LSN_STATE : uint8_t {
			LSN_S_IDLE,																	/**< Waiting for $AA at $5555. */
			LSN_S_UNLOCK1,																/**< Waiting for $55 at $2AAA. */
			LSN_S_UNLOCK2,																/**< Waiting for a command at $5555. */
			LSN_S_ERASE_SETUP,															/**< Waiting for $AA at $5555 after $80. */
			LSN_S_ERASE_UNLOCK1,														/**< Waiting for $55 at $2AAA after $80. */
			LSN_S_ERASE_UNLOCK2,														/**< Waiting for $30 at a sector or $10 at $5555. */
			LSN_S_PROGRAM,																/**< The next write programs a byte. */
		};


		// == Members.
		/** The command-decoder state. */
		uint8_t											m_ui8State = LSN_S_IDLE;
		/** Set when a program or erase changes the ROM. */
		bool											m_bModified = false;
	};

}	// namespace lsn
