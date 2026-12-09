#pragma once

#ifdef __APPLE__

#include "../Options/LSNWavEditorWindowOptions.h"

#include <filesystem>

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
		 * Shows the WAV Editor dialog (modal).
		 *
		 * \param _pDataFolder The data folder of the application (the WAVEditor characteristics folder is kept in it).
		 * \param _wewoOptions The WAV Editor window options (LSN_OPTIONS::wewoWavEditorWindow), updated when the dialog closes.
		 */
		static void												Show( const std::filesystem::path &_pDataFolder, LSN_WAV_EDITOR_WINDOW_OPTIONS &_wewoOptions );
	};

}

#endif
