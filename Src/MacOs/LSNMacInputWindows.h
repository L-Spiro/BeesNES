#pragma once

#ifdef __APPLE__

#include "../Input/LSNControllerManager.h"
#include "../Input/LSNTurboPattern.h"
#include "../Options/LSNInputOptions.h"

#include <string>

namespace lsn {

	/**
	 * Class CMacInputDialogs
	 * \brief The Input dialogs on macOS (the Input dialog, the controller-setup dialog, and the Turbo Configuration window), and the macOS key helpers.
	 *
	 * Description: The Input dialogs on macOS (the Input dialog, the controller-setup dialog, and the Turbo Configuration window), and the
	 *	macOS key helpers.
	 */
	class CMacInputDialogs {
	public :
		/**
		 * Shows the Input dialog (modal).
		 *
		 * \param _pcmManager The controller manager.
		 * \param _ptpPatterns The turbo patterns.
		 * \param _ioGlobal The global input options.
		 * \param _ioGame The input options of the loaded ROM.
		 * \return Returns true if OK was pressed.
		 */
		static bool												ShowInput( CControllerManager * _pcmManager, CTurboPatterns * _ptpPatterns, LSN_INPUT_OPTIONS &_ioGlobal, LSN_INPUT_OPTIONS &_ioGame );

		/**
		 * Gets the name of a key from its macOS virtual key code.
		 *
		 * \param _ui32KeyCode The virtual key code.
		 * \return Returns the UTF-8 name of the key, or an empty string.
		 */
		static std::string										KeyName( uint32_t _ui32KeyCode );

		/**
		 * Gets the modifier flag of a modifier key.
		 *
		 * \param _ui16KeyCode The virtual key code.
		 * \return Returns the NSEventModifierFlags bit of the key, or 0 if it is not a modifier key.
		 */
		static uint32_t											ModifierMask( uint16_t _ui16KeyCode );
	};

}

#endif
