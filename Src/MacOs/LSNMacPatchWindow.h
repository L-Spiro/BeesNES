#pragma once

#ifdef __APPLE__

#include "../Options/LSNOptions.h"

namespace lsn {

	/**
	 * Class CMacPatchDialog
	 * \brief The Patch dialog on macOS.
	 *
	 * Description: The Patch dialog on macOS.
	 */
	class CMacPatchDialog {
	public :
		/**
		 * Shows the Patch dialog (modal).
		 *
		 * \param _oOptions The options holding the folders used by the dialog.
		 */
		static void												Show( LSN_OPTIONS &_oOptions );
	};

}

#endif
