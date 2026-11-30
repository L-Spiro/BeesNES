/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Creates the CNtscSystem (its own translation unit so the systems compile in parallel).
 */

#include "LSNPortableSystems.h"
#include "../System/LSNSystem.h"

namespace lsn {

	/**
	 * Creates a CNtscSystem.
	 *
	 * \return Returns the new system.
	 */
	std::unique_ptr<CSystemBase> CreatePortableNtscSystem() { return std::make_unique<CNtscSystem>(); }

}	// namespace lsn
