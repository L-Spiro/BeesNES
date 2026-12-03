#pragma once

#ifdef __APPLE__

#include "../Options/LSNVideoExportOptions.h"
#include "../Video/LSNVideoExporter.h"

#include <string>

namespace lsn {

	/**
	 * Class CMacVideoRecordingDialog
	 * \brief The Video Recording Settings dialog on macOS.
	 *
	 * Description: The Video Recording Settings dialog on macOS (the logic is in CVideoRecordingModel).
	 */
	class CMacVideoRecordingDialog {
	public :
		/**
		 * Shows the Video Recording Settings dialog (modal).
		 *
		 * \param _veoOptions The video-recording options to edit.
		 * \param _rConsoleRate The frame rate of the current console.
		 * \param _sDefaultFolder The UTF-8 default movie folder.
		 * \return Returns true if OK was pressed (and _veoOptions was updated).
		 */
		static bool												Show( LSN_VIDEO_EXPORT_OPTIONS &_veoOptions, CVideoExporter::LSN_RATE _rConsoleRate, const std::string &_sDefaultFolder );
	};

}

#endif
