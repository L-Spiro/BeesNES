/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 017 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper006.h"

namespace lsn {

	/**
	 * Class CMapper017
	 * \brief Mapper 017 implementation.
	 *
	 * Description: Mapper 017 implementation.
	 */
	class CMapper017 : public CMapper006 {
	public :
		CMapper017() {
		}
		virtual ~CMapper017() {
		}


	protected :
		// == Functions.
		/**
		 * Sets the board-specific power-on registers: the Super Magic Card state for mapper 17 (play mode, 1 KiB CHR banking, 4M PGM
		 *	banking with the last 32 KiB at $8000-$FFFF).
		 */
		virtual void									PowerOnRegisters() override {
			Write4500( 0x47 );
			Write1M( 0b11, uint8_t( 0x20 | (m_prRom->riInfo.mmMirroring == LSN_MM_VERTICAL ? 0x00 : 0x10) ) );
			Write2M4M( 0b00, 0x00 );
		}

		/**
		 * Gets the trainer's load address, which depends on the NES 2.0 submapper.
		 *
		 * \return Returns $7000, $5D00, $5E00, or $5F00 for submappers 0-3.
		 */
		virtual uint16_t								TrainerAddress() const override {
			switch ( m_prRom->riInfo.bNes20 ? m_prRom->riInfo.ui16SubMapper : 0 ) {
				case 1 : { return 0x5D00; }
				case 2 : { return 0x5E00; }
				case 3 : { return 0x5F00; }
				default : { return 0x7000; }
			}
		}

		/**
		 * Determines whether the trainer is called or jumped to on a hard reset.
		 *
		 * \return Returns false: the hard reset jumps to the trainer's first byte.
		 */
		virtual bool									TrainerIsCalled() const override { return false; }
	};

}	// namespace lsn
