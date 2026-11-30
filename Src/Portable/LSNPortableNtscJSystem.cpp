/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Creates the CNtscJSystem (its own translation unit so the systems compile in parallel).
 */

#include "LSNPortableSystems.h"
#include "../System/LSNSystem.h"

namespace lsn {

	/**
	 * Creates a CNtscJSystem.
	 *
	 * \return Returns the new system.
	 */
	std::unique_ptr<CSystemBase> CreatePortableNtscJSystem() { return std::make_unique<CNtscJSystem>(); }

}	// namespace lsn
