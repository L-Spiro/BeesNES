/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Creates the CPalMSystem (its own translation unit so the systems compile in parallel).
 */

#include "LSNPortableSystems.h"
#include "../System/LSNSystem.h"

namespace lsn {

	/**
	 * Creates a CPalMSystem.
	 *
	 * \return Returns the new system.
	 */
	std::unique_ptr<CSystemBase> CreatePortablePalMSystem() { return std::make_unique<CPalMSystem>(); }

}	// namespace lsn
