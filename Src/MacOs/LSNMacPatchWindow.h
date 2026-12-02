#pragma once

#ifdef __APPLE__

#include "../Options/LSNOptions.h"

namespace lsn {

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
