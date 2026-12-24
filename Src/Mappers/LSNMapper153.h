/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 153 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper016.h"

namespace lsn {

	/**
	 * Class CMapper153
	 * \brief Mapper 153 implementation.
	 *
	 * Description: Mapper 153 implementation.
	 */
	class CMapper153 : public CMapper016 {
	public :
		CMapper153() {
		}
		virtual ~CMapper153() {
		}


	protected :
		// == Functions.
		/**
		 * Selects the board features: the LZ93D50 with 8 KiB of WRAM and a 256 KiB outer PGM bank.
		 */
		virtual void									Configure() override {
			m_peEeprom.reset();
			m_vWram.clear();
			ConfigureLz93d50();
			m_bLatchedIrq = true;
			m_bLzRegs = true;
			m_bOuterPgm = false;
			ConfigureWram();
		}
	};

}	// namespace lsn
