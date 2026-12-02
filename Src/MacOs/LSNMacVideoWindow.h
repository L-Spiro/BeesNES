#pragma once

#ifdef __APPLE__

#include "../Portable/LSNPortableEmulator.h"

namespace lsn {

	class CMacVideoDialog {
	public :
		/**
		 * Shows the Video dialog (modal).
		 *
		 * \param _peEmu The emulator whose video options are edited.
		 * \return Returns true if OK was pressed.
		 */
		static bool												Show( CPortableEmulator &_peEmu );
	};

}

#endif
