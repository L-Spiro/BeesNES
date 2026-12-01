#pragma once

#ifdef __APPLE__

#include "../Input/LSNControllerManager.h"
#include "../Input/LSNTurboPattern.h"
#include "../Options/LSNInputOptions.h"

#include <string>

namespace lsn {

	class CMacInputDialogs {
	public :
		static bool												ShowInput( CControllerManager * _pcmManager, CTurboPatterns * _ptpPatterns, LSN_INPUT_OPTIONS &_ioGlobal, LSN_INPUT_OPTIONS &_ioGame );

		static std::string										KeyName( uint32_t _ui32KeyCode );

		static uint32_t											ModifierMask( uint16_t _ui16KeyCode );
	};

}

#endif
