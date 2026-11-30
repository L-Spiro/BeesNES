/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Creates the CDendySystem (its own translation unit so the systems compile in parallel).
 */

#include "LSNPortableSystems.h"
#include "../System/LSNSystem.h"

namespace lsn {

	/**
	 * Creates a CDendySystem.
	 *
	 * \return Returns the new system.
	 */
	std::unique_ptr<CSystemBase> CreatePortableDendySystem() { return std::make_unique<CDendySystem>(); }

}	// namespace lsn
