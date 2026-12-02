#pragma once

#ifdef __APPLE__

#include "../Options/LSNOptions.h"

namespace lsn {

	class CMacAudioDialog {
	public :
		/**
		 * Shows the Audio dialog (modal).
		 *
		 * \param _oOptions The options to edit.
		 * \param _dApuHz The APU clock rate, the sample rate of the raw stream.
		 * \return Returns true if OK was pressed.
		 */
		static bool												Show( LSN_OPTIONS &_oOptions, double _dApuHz );
	};

}

#endif
