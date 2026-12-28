/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 245 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper245
	 * \brief Mapper 245 implementation.
	 *
	 * Description: Mapper 245 implementation.
	 */
	class CMapper245 : public CMapper004Multicart {
	public :
		CMapper245() {}
		virtual ~CMapper245() {}


	protected :
		// == Functions.
		/**
		 * Gets PGM A19, driven by the MMC3's CHR A11 output:  bit 1 of R0 (CHR mode 0) or R2 (CHR mode 1).
		 *
		 * \return Returns PGM A19.
		 */
		inline uint32_t									PgmA19() const {
			return ((m_ui8Reg0 & 0x80) ? (m_ui8Mmc3Regs[2] >> 1) : (m_ui8Mmc3Regs[0] >> 1)) & 0x01;
		}

		/**
		 * Gets the final 8-kilobyte PGM bank for a CPU window.
		 *
		 * \param _uWindow The window (0 = $8000, 1 = $A000, 2 = $C000, 3 = $E000).
		 * \return Returns the PGM bank.
		 */
		virtual uint32_t								PgmBank( unsigned _uWindow ) const override {
			return (Mmc3PgmBank( _uWindow ) & 0x3F) | (PgmA19() << 6);
		}

		/**
		 * Gets the final 1-kilobyte CHR bank for a PPU window.  The 8 kilobytes of CHR RAM are not banked.
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns the CHR bank.
		 */
		virtual uint32_t								ChrBank( unsigned _uSlot ) const override {
			if ( !m_prRom->vChrRom.size() ) { return _uSlot; }
			return Mmc3ChrBank( _uSlot );
		}
	};

}	// namespace lsn
