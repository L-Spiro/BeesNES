/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 035 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper209.h"

namespace lsn {

	/**
	 * Class CMapper035
	 * \brief Mapper 035 implementation.
	 *
	 * Description: Mapper 035 implementation.
	 */
	class CMapper035 : public CMapper209 {
	public :
		CMapper035() {
		}
		virtual ~CMapper035() {
		}


	protected :
		// == Functions.
		/**
		 * Determines whether the board has 8 KiB of WRAM at $6000-$7FFF.
		 *
		 * \return Returns true: the board always has 8 KiB of WRAM.
		 */
		virtual bool									HasWram() const override { return true; }
	};

}	// namespace lsn
