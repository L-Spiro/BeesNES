/**
 * Copyright L. Spiro 2025
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 157 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper016.h"

namespace lsn {

	/**
	 * Class CMapper157
	 * \brief Mapper 157 implementation.
	 *
	 * Description: Mapper 157 implementation.
	 */
	class CMapper157 : public CMapper016 {
	public :
		CMapper157() {
		}
		virtual ~CMapper157() {
		}


	protected :
		// == Functions.
		/**
		 * Selects the board features: the LZ93D50 with the main unit's 24C02 and, if the header declares 128 bytes of PRG-NVRAM, the
		 *	cartridge's X24C01 (clocked by bit 3 of $8000-$8003).
		 */
		virtual void									Configure() override {
			m_peEeprom.reset();
			m_peEeprom2.reset();
			m_vWram.clear();
			ConfigureLz93d50();
			m_bLatchedIrq = true;
			m_bLzRegs = true;
			m_bOuterPgm = false;
			m_peEeprom = std::make_unique<CI2cEeprom24C02>();
			if ( m_prRom->i32SaveRamSize == 128 ) {
				m_peEeprom2 = std::make_unique<CI2cEeprom24C01>();
			}
		}
	};

}	// namespace lsn
