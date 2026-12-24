/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 159 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper016.h"

namespace lsn {

	/**
	 * Class CMapper159
	 * \brief Mapper 159 implementation.
	 *
	 * Description: Mapper 159 implementation.
	 */
	class CMapper159 : public CMapper016 {
	public :
		CMapper159() {
		}
		virtual ~CMapper159() {
		}


	protected :
		// == Functions.
		/**
		 * Selects the board features: the LZ93D50 with an X24C01 serial EEPROM.
		 */
		virtual void									Configure() override {
			m_peEeprom.reset();
			m_vWram.clear();
			ConfigureLz93d50();
			m_bLatchedIrq = true;
			m_bLzRegs = true;
			m_bOuterPgm = false;
			m_peEeprom = std::make_unique<CI2cEeprom24C01>();
		}
	};

}	// namespace lsn
