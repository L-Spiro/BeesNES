/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 090 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper209.h"

namespace lsn {

	/**
	 * Class CMapper090
	 * \brief Mapper 090 implementation.
	 *
	 * Description: Mapper 090 implementation.
	 */
	class CMapper090 : public CMapper209 {
	public :
		CMapper090() {
		}
		virtual ~CMapper090() {
		}


	protected :
		// == Functions.
		/**
		 * Determines whether ROM nametables and Extended Mirroring can be enabled ($D000 bit 5, $D001 bit 3).
		 *
		 * \return Returns false: a PCB jumper disables them.
		 */
		virtual bool									NametableControl() const override { return false; }
	};

}	// namespace lsn
