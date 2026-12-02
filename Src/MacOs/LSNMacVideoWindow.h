#pragma once

#ifdef __APPLE__

#include "../Portable/LSNPortableEmulator.h"

namespace lsn {

	class CMacVideoDialog {
	public :
		static bool												Show( CPortableEmulator &_peEmu );
	};

}

#endif
