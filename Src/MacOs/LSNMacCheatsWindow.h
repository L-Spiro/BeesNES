#pragma once

#ifdef __APPLE__

#include "../Cheats/LSNCheatManager.h"

namespace lsn {

	/**
	 * Class CMacCheatsDialog
	 * \brief The Cheats dialog on macOS.
	 *
	 * Description: The Cheats dialog on macOS, with its Add/Edit/Duplicate Cheat and Activate With Hotkey dialog, and the helpers the
	 *	main window uses for cheats (hotkeys and the question about cheats enabled for another ROM).
	 */
	class CMacCheatsDialog {
	public :
		/**
		 * Shows the Cheats dialog (modal).
		 *
		 * \param _cmManager The cheat manager.
		 */
		static void												Show( CCheatManager &_cmManager );

		/**
		 * After a ROM is loaded, asks whether to keep the cheats that are still enabled for the previous ROM (as on Windows).
		 *
		 * \param _cmManager The cheat manager.
		 */
		static void												ResolveCheatsFromOtherRom( CCheatManager &_cmManager );

		/**
		 * Converts macOS modifier flags (NSEventModifierFlags) to the modifiers of a cheat hotkey.
		 *
		 * \param _ui64Flags The modifier flags of the event.
		 * \return Returns the CCheatManager::LSN_KEY_MODIFIERS held.
		 */
		static uint8_t											Modifiers( uint64_t _ui64Flags );
	};

}

#endif
