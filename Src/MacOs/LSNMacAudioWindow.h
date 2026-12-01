#pragma once

#ifdef __APPLE__

#include "../Options/LSNOptions.h"

namespace lsn {

	class CMacAudioDialog {
	public :
		static bool												Show( LSN_OPTIONS &_oOptions, double _dApuHz );
	};

}

#endif
