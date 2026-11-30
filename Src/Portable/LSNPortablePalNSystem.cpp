/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Creates the CPalNSystem (its own translation unit so the systems compile in parallel).
 */

#include "LSNPortableSystems.h"
#include "../System/LSNSystem.h"

namespace lsn {

	/**
	 * Creates a CPalNSystem.
	 *
	 * \return Returns the new system.
	 */
	std::unique_ptr<CSystemBase> CreatePortablePalNSystem() { return std::make_unique<CPalNSystem>(); }

}	// namespace lsn
