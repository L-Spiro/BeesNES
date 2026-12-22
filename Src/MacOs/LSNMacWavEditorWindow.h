#pragma once

#ifdef __APPLE__

#include "../Options/LSNWavEditorWindowOptions.h"

#include <filesystem>
#include <functional>

namespace lsn {

	/**
	 * Class CMacWavEditorDialog
	 * \brief The WAV Editor dialog on macOS.
	 *
	 * Description: The WAV Editor dialog on macOS, with its Find Loop Points dialog.  Its settings are kept with the other options (as on Windows).
	 */
	class CMacWavEditorDialog {
	public :
		/**
		 * Shows the WAV Editor dialog (modeless:  the emulator stays usable while it is open).  If it is already open, it is brought to the
		 *	front.
		 *
		 * \param _pPresetsFolder The folder of the user-defined presets (the WAV Editor keeps its characteristics in WAVEditor/ in it).
		 * \param _wewoOptions The WAV Editor window options (LSN_OPTIONS::wewoWavEditorWindow), updated when the dialog closes.  Must outlive the
		 *	dialog.
		 * \param _fClosed Called after the dialog closes and _wewoOptions has been updated (to save the settings).
		 */
		static void												Show( const std::filesystem::path &_pPresetsFolder, LSN_WAV_EDITOR_WINDOW_OPTIONS &_wewoOptions,
			const std::function<void ()> &_fClosed );

		/**
		 * Closes the WAV Editor dialog if it is open (updating its options and calling its close handler).
		 */
		static void												Close();
	};

}

#endif
