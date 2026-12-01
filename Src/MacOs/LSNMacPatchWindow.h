#pragma once

#ifdef __APPLE__

#include "../Options/LSNOptions.h"

namespace lsn {

	class CMacPatchDialog {
	public :
		static void												Show( LSN_OPTIONS &_oOptions );
	};

}

#endif
