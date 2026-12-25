/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 253 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper252.h"

namespace lsn {

	/**
	 * Class CMapper253
	 * \brief Mapper 253 implementation.
	 *
	 * Description: Mapper 253 implementation.
	 */
	class CMapper253 : public CMapper252 {
	public :
		CMapper253() {
		}
		virtual ~CMapper253() {
		}


	protected :
		// == Functions.
		/**
		 * Selects the board features: 1 KiB CHR pages 4 and 5 are CHR RAM, locked to CHR ROM by CHR register 0 = $88 and unlocked by $C8.
		 */
		virtual void									Configure() override {
			m_ui8RamPage = 4;
			m_bLockable = true;
		}
	};

}	// namespace lsn
