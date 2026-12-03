#pragma once

#ifdef __APPLE__

#include <filesystem>

namespace lsn {

	/**
	 * Class CMacWavEditorDialog
	 * \brief The WAV Editor dialog on macOS.
	 *
	 * Description: The WAV Editor dialog on macOS, with its Find Loop Points dialog.  Its settings are kept in the data folder.
	 */
	class CMacWavEditorDialog {
	public :
		/**
		 * Shows the WAV Editor dialog (modal), loading its settings before and saving them after.
		 *
		 * \param _pDataFolder The data folder of the application (WavEditor.bin and the WAVEditor characteristics folder are kept in it).
		 */
		static void												Show( const std::filesystem::path &_pDataFolder );
	};

}

#endif
