/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Functions that create each system, each in its own translation unit so the systems compile in parallel.
 */


#pragma once

#include "../System/LSNSystemBase.h"

#include <memory>

namespace lsn {

	/**
	 * Creates an NTSC-M system.
	 *
	 * \return Returns the new system.
	 */
	std::unique_ptr<CSystemBase>						CreatePortableNtscSystem();

	/**
	 * Creates an NTSC-J system.
	 *
	 * \return Returns the new system.
	 */
	std::unique_ptr<CSystemBase>						CreatePortableNtscJSystem();

	/**
	 * Creates a PAL system.
	 *
	 * \return Returns the new system.
	 */
	std::unique_ptr<CSystemBase>						CreatePortablePalSystem();

	/**
	 * Creates a Dendy system.
	 *
	 * \return Returns the new system.
	 */
	std::unique_ptr<CSystemBase>						CreatePortableDendySystem();

	/**
	 * Creates a PAL-M system.
	 *
	 * \return Returns the new system.
	 */
	std::unique_ptr<CSystemBase>						CreatePortablePalMSystem();

	/**
	 * Creates a PAL-N system.
	 *
	 * \return Returns the new system.
	 */
	std::unique_ptr<CSystemBase>						CreatePortablePalNSystem();

}	// namespace lsn
