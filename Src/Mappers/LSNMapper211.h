/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 211 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper209.h"

namespace lsn {

	/**
	 * Class CMapper211
	 * \brief Mapper 211 implementation.
	 *
	 * Description: Mapper 211 implementation.
	 */
	class CMapper211 : public CMapper209 {
	public :
		CMapper211() {
		}
		virtual ~CMapper211() {
		}


	protected :
		// == Functions.
		/**
		 * Determines whether ROM nametables and Extended Mirroring are always on.
		 *
		 * \return Returns true.
		 */
		virtual bool									NametableControlForced() const override { return true; }
	};

}	// namespace lsn
