#include "LSNPortableStrings.h"
#include "../Localization/LSNLocalization.h"

#include <list>
#include <string>

namespace lsn {

	namespace {

		const char *										Ui( const char * _pcText ) {
			static std::list<std::string> lStrings;
			std::string sRet;
			for ( const char * pcThis = _pcText; (*pcThis); ++pcThis ) {
				if ( (*pcThis) == '&' ) {
					if ( pcThis[1] == '&' ) { sRet += '&'; ++pcThis; }
					continue;
				}
				sRet += (*pcThis);
			}
			lStrings.push_back( sRet );
			return lStrings.back().c_str();
		}

	}

	const CPortableStrings::LSN_SIZE_ITEM CPortableStrings::m_siSizes[15] = {
		{ 1.0, Ui( LSN_STR( LSN_VIDEO_SIZE_1X ) ) },
		{ 1.75, Ui( LSN_STR( LSN_VIDEO_SIZE_1_75X ) ) },
		{ 2.0, Ui( LSN_STR( LSN_VIDEO_SIZE_2X ) ) },
		{ 3.0, Ui( LSN_STR( LSN_VIDEO_SIZE_3X ) ) },
		{ 3.5, Ui( LSN_STR( LSN_VIDEO_SIZE_3_5X ) ) },
		{ 4.0, Ui( LSN_STR( LSN_VIDEO_SIZE_4X ) ) },
		{ 5.0, Ui( LSN_STR( LSN_VIDEO_SIZE_5X ) ) },
		{ 5.25, Ui( LSN_STR( LSN_VIDEO_SIZE_5_25X ) ) },
		{ 6.0, Ui( LSN_STR( LSN_VIDEO_SIZE_6X ) ) },
		{ 7.0, Ui( LSN_STR( LSN_VIDEO_SIZE_7X ) ) },
		{ 8.0, Ui( LSN_STR( LSN_VIDEO_SIZE_8X ) ) },
		{ 8.75, Ui( LSN_STR( LSN_VIDEO_SIZE_8_75X ) ) },
		{ 9.0, Ui( LSN_STR( LSN_VIDEO_SIZE_9X ) ) },
		{ 10.0, Ui( LSN_STR( LSN_VIDEO_SIZE_10X ) ) },
		{ 10.5, Ui( LSN_STR( LSN_VIDEO_SIZE_10_5X ) ) },
	};

	const CPortableStrings::LSN_FILTER_ITEM CPortableStrings::m_fiFilters[12] = {
		{ CFilterBase::LSN_F_INDEXED, Ui( LSN_STR( LSN_VIDEO_FILTER_NONE ) ), false },
		{ CFilterBase::LSN_F_NTSC_BLARGG, Ui( LSN_STR( LSN_VIDEO_FILTER_NTSC_BLARGG ) ), true },
		{ CFilterBase::LSN_F_NTSC_LSPIRO, Ui( LSN_STR( LSN_VIDEO_FILTER_NTSC_L_SPIRO ) ), true },
		{ CFilterBase::LSN_F_PAL_LSPIRO, Ui( LSN_STR( LSN_VIDEO_FILTER_PAL_L_SPIRO ) ), false },
		{ CFilterBase::LSN_F_DENDY_LSPIRO, Ui( LSN_STR( LSN_VIDEO_FILTER_DENDY_L_SPIRO ) ), false },
		{ CFilterBase::LSN_F_PALM_LSPIRO, Ui( LSN_STR( LSN_VIDEO_FILTER_PALM_L_SPIRO ) ), false },
		{ CFilterBase::LSN_F_PALN_LSPIRO, Ui( LSN_STR( LSN_VIDEO_FILTER_PALN_L_SPIRO ) ), false },
		{ CFilterBase::LSN_F_NTSC_CRT_FULL, Ui( LSN_STR( LSN_VIDEO_FILTER_NTSC_CRT_FULL ) ), true },
		{ CFilterBase::LSN_F_PAL_CRT_FULL, Ui( LSN_STR( LSN_VIDEO_FILTER_PAL_CRT_FULL ) ), false },
		{ CFilterBase::LSN_F_DENDY_CRT_FULL, Ui( LSN_STR( LSN_VIDEO_FILTER_DENDY_CRT_FULL ) ), false },
		{ CFilterBase::LSN_F_AUTO_CRT_FULL, Ui( LSN_STR( LSN_VIDEO_FILTER_AUTO_CRT_FULL ) ), true },
		{ CFilterBase::LSN_F_AUTO_LSPIRO, Ui( LSN_STR( LSN_VIDEO_FILTER_AUTO_LSPIRO ) ), false },
	};

#ifdef LSN_VULKAN1
	const CPortableStrings::LSN_FILTER_ITEM CPortableStrings::m_fiVulkanFilters[15] = {
		{ CFilterBase::LSN_F_INDEXED_VULKAN1, Ui( LSN_STR( LSN_VIDEO_FILTER_VULKAN_PALETTE ) ), false },
		{ CFilterBase::LSN_F_NTSC_BLARGG_VULKAN1, Ui( LSN_STR( LSN_VIDEO_FILTER_NTSC_BLARGG_VULKAN_UPSCALE ) ), true },
		{ CFilterBase::LSN_F_NTSC_J_BLARGG_VULKAN1, Ui( LSN_STR( LSN_VIDEO_FILTER_NTSC_J_BLARGG_VULKAN_UPSCALE ) ), false },
		{ CFilterBase::LSN_F_LSPIRONTSC_VULKAN1, Ui( LSN_STR( LSN_VIDEO_FILTER_LSPIRO_NTSC_VULKAN_UPSCALE ) ), true },
		{ CFilterBase::LSN_F_LSPIRONTSC_J_VULKAN1, Ui( LSN_STR( LSN_VIDEO_FILTER_LSPIRO_NTSC_J_VULKAN_UPSCALE ) ), false },
		{ CFilterBase::LSN_F_LSPIROPAL_VULKAN1, Ui( LSN_STR( LSN_VIDEO_FILTER_LSPIRO_PAL_VULKAN_UPSCALE ) ), false },
		{ CFilterBase::LSN_F_LSPIRODENDY_VULKAN1, Ui( LSN_STR( LSN_VIDEO_FILTER_LSPIRO_DENDY_VULKAN_UPSCALE ) ), false },
		{ CFilterBase::LSN_F_LSPIROPALM_VULKAN1, Ui( LSN_STR( LSN_VIDEO_FILTER_LSPIRO_PALM_VULKAN_UPSCALE ) ), false },
		{ CFilterBase::LSN_F_LSPIROPALN_VULKAN1, Ui( LSN_STR( LSN_VIDEO_FILTER_LSPIRO_PALN_VULKAN_UPSCALE ) ), false },
		{ CFilterBase::LSN_F_NTSC_CRT_FULL_VULKAN1, Ui( LSN_STR( LSN_VIDEO_FILTER_NTSC_CRT_FULL_VULKAN_UPSCALE ) ), true },
		{ CFilterBase::LSN_F_NTSC_J_CRT_FULL_VULKAN1, Ui( LSN_STR( LSN_VIDEO_FILTER_NTSC_J_CRT_FULL_VULKAN_UPSCALE ) ), false },
		{ CFilterBase::LSN_F_PAL_CRT_FULL_VULKAN1, Ui( LSN_STR( LSN_VIDEO_FILTER_PAL_CRT_FULL_VULKAN_UPSCALE ) ), false },
		{ CFilterBase::LSN_F_DENDY_CRT_FULL_VULKAN1, Ui( LSN_STR( LSN_VIDEO_FILTER_DENDY_CRT_FULL_VULKAN_UPSCALE ) ), false },
		{ CFilterBase::LSN_F_AUTO_CRT_FULL_VULKAN1, Ui( LSN_STR( LSN_VIDEO_FILTER_AUTO_CRT_FULL_VULKAN_UPSCALE ) ), true },
		{ CFilterBase::LSN_F_LSPIRO_AUTO_VULKAN1, Ui( LSN_STR( LSN_VIDEO_FILTER_AUTO_LSPIRO_VULKAN_UPSCALE ) ), false },
	};
#endif

	const CPortableStrings::LSN_REGION_ITEM CPortableStrings::m_riRegions[7] = {
		{ LSN_PM_UNKNOWN, Ui( LSN_STR( LSN_REGION_AUTO ) ) },
		{ LSN_PM_NTSC_M, Ui( LSN_STR( LSN_REGION_NTSC_M ) ) },
		{ LSN_PM_NTSC_J, Ui( LSN_STR( LSN_REGION_NTSC_J ) ) },
		{ LSN_PM_PAL, Ui( LSN_STR( LSN_REGION_PAL ) ) },
		{ LSN_PM_DENDY, Ui( LSN_STR( LSN_REGION_DENDY ) ) },
		{ LSN_PM_PALM, Ui( LSN_STR( LSN_REGION_PALM ) ) },
		{ LSN_PM_PALN, Ui( LSN_STR( LSN_REGION_PALN ) ) },
	};

	const CPortableStrings::LSN_CHOICE_ITEM CPortableStrings::m_ciExpansions[17] = {
		{ LSN_CT_NONE, Ui( LSN_STR( LSN_INPUT_NONE ) ) },
		{ LSN_CT_ARKANOID, Ui( LSN_STR( LSN_INPUT_ARKANOID_CONTROLLER ) ) },
		{ LSN_CT_BANDAI_HYPERSHOT, Ui( LSN_STR( LSN_INPUT_BANDAI_HYPER_SHOT ) ) },
		{ LSN_CT_BARCODE_BATTLER, Ui( LSN_STR( LSN_INPUT_BARCODE_BATTLER ) ) },
		{ LSN_CT_BATTLE_BOX, Ui( LSN_STR( LSN_INPUT_BATTLE_BOX ) ) },
		{ LSN_CT_EXCITING_BOXING_PUNCHING_BAG, Ui( LSN_STR( LSN_INPUT_EXCITING_BOXING_PUNCHING_BAG ) ) },
		{ LSN_CT_FAMILY_BASIC_KEYBOARD, Ui( LSN_STR( LSN_INPUT_FAMILY_BASIC_KEYBOARD ) ) },
		{ LSN_CT_FAMILY_TRAINER, Ui( LSN_STR( LSN_INPUT_FAMILY_TRAINER ) ) },
		{ LSN_CT_FOUR_PLAYER_ADAPTER, Ui( LSN_STR( LSN_INPUT_4_PLAYER_ADAPTOR ) ) },
		{ LSN_CT_HORI_TRACK, Ui( LSN_STR( LSN_INPUT_HORI_TRACK ) ) },
		{ LSN_CT_JISSEN_MAHJONG_CONTROLLER, Ui( LSN_STR( LSN_INPUT_JISSEN_MAHJONG_CONTROLLER ) ) },
		{ LSN_CT_KONAMI_HYPER_SHOT, Ui( LSN_STR( LSN_INPUT_KONAMI_HYPER_SHOT ) ) },
		{ LSN_CT_OEKA_KIDS_TABLET, Ui( LSN_STR( LSN_INPUT_OEKA_KIDS_TABLET ) ) },
		{ LSN_CT_PACHINKO_CONTROLLER, Ui( LSN_STR( LSN_INPUT_PACHINKO_CONTROLLER ) ) },
		{ LSN_CT_PARTYTAP, Ui( LSN_STR( LSN_INPUT_PARTYTAP ) ) },
		{ LSN_CT_SUBOR_KEYBOARD, Ui( LSN_STR( LSN_INPUT_SUBOR_KEYBOARD ) ) },
		{ LSN_CT_TURBO_FILE, Ui( LSN_STR( LSN_INPUT_TURBO_FILE ) ) },
	};

	const char * const CPortableStrings::m_pcPlayers[4] = {
		Ui( LSN_STR( LSN_INPUT_PLAYER_1_ ) ),
		Ui( LSN_STR( LSN_INPUT_PLAYER_2_ ) ),
		Ui( LSN_STR( LSN_INPUT_PLAYER_3_ ) ),
		Ui( LSN_STR( LSN_INPUT_PLAYER_4_ ) ),
	};

	const char * const CPortableStrings::m_pcConfigTabs[8] = {
		Ui( LSN_STR( LSN_STD_INPUT_BUTTONS ) ),
		Ui( LSN_STR( LSN_STD_INPUT_ALTTERNATIVE_BUTTONS_1 ) ),
		Ui( LSN_STR( LSN_STD_INPUT_ALTTERNATIVE_BUTTONS_2 ) ),
		Ui( LSN_STR( LSN_STD_INPUT_ALTTERNATIVE_BUTTONS_3 ) ),
		Ui( LSN_STR( LSN_STD_INPUT_ALTTERNATIVE_BUTTONS_4 ) ),
		Ui( LSN_STR( LSN_STD_INPUT_ALTTERNATIVE_BUTTONS_5 ) ),
		Ui( LSN_STR( LSN_STD_INPUT_ALTTERNATIVE_BUTTONS_6 ) ),
		Ui( LSN_STR( LSN_STD_INPUT_ALTTERNATIVE_BUTTONS_7 ) ),
	};

	const char * const CPortableStrings::m_pcButtonNames[8] = {
		Ui( LSN_STR( LSN_BUTTON_UP ) ),
		Ui( LSN_STR( LSN_BUTTON_LEFT ) ),
		Ui( LSN_STR( LSN_BUTTON_RIGHT ) ),
		Ui( LSN_STR( LSN_BUTTON_DOWN ) ),
		Ui( LSN_STR( LSN_BUTTON_SELECT ) ),
		Ui( LSN_STR( LSN_BUTTON_START ) ),
		Ui( LSN_STR( LSN_BUTTON_B ) ),
		Ui( LSN_STR( LSN_BUTTON_A ) ),
	};

	const char * const CPortableStrings::m_pcPresetNames[5] = {
		Ui( LSN_STR( LSN_WASD_OP_L_ ) ),
		Ui( LSN_STR( LSN_WASD_UI_JK ) ),
		Ui( LSN_STR( LSN_ARROW_KEYS_QW_AS ) ),
		Ui( LSN_STR( LSN_HORI_SWITCH_Y_B_LAYOUT ) ),
		Ui( LSN_STR( LSN_HORI_SWITCH_B_A_LAYOUT ) ),
	};

	const char * const CPortableStrings::m_pcKeyWords[LSN_KW_TOTAL] = {
		Ui( LSN_STR( LSN_STR_KEY_RETURN ) ),
		Ui( LSN_STR( LSN_STR_KEY_ENTER ) ),
		Ui( LSN_STR( LSN_STR_KEY_TAB ) ),
		Ui( LSN_STR( LSN_STR_KEY_SPACE ) ),
		Ui( LSN_STR( LSN_STR_KEY_DELETE ) ),
		Ui( LSN_STR( LSN_STR_KEY_FORWARD_DELETE ) ),
		Ui( LSN_STR( LSN_STR_KEY_ESC ) ),
		Ui( LSN_STR( LSN_STR_KEY_LEFT_COMMAND ) ),
		Ui( LSN_STR( LSN_STR_KEY_RIGHT_COMMAND ) ),
		Ui( LSN_STR( LSN_STR_KEY_LEFT_SHIFT ) ),
		Ui( LSN_STR( LSN_STR_KEY_RIGHT_SHIFT ) ),
		Ui( LSN_STR( LSN_STR_KEY_LEFT_OPTION ) ),
		Ui( LSN_STR( LSN_STR_KEY_RIGHT_OPTION ) ),
		Ui( LSN_STR( LSN_STR_KEY_LEFT_CONTROL ) ),
		Ui( LSN_STR( LSN_STR_KEY_RIGHT_CONTROL ) ),
		Ui( LSN_STR( LSN_STR_KEY_LEFT_ALT ) ),
		Ui( LSN_STR( LSN_STR_KEY_RIGHT_ALT ) ),
		Ui( LSN_STR( LSN_STR_KEY_CAPS_LOCK ) ),
		Ui( LSN_STR( LSN_STR_KEY_FN ) ),
		Ui( LSN_STR( LSN_STR_KEY_KEYPAD ) ),
		Ui( LSN_STR( LSN_STR_KEY_CLEAR ) ),
		Ui( LSN_STR( LSN_STR_KEY_HELP ) ),
		Ui( LSN_STR( LSN_STR_KEY_HOME ) ),
		Ui( LSN_STR( LSN_STR_KEY_END ) ),
		Ui( LSN_STR( LSN_STR_KEY_PAGE_UP ) ),
		Ui( LSN_STR( LSN_STR_KEY_PAGE_DOWN ) ),
		Ui( LSN_STR( LSN_STR_KEY_LEFT_ARROW ) ),
		Ui( LSN_STR( LSN_STR_KEY_RIGHT_ARROW ) ),
		Ui( LSN_STR( LSN_STR_KEY_UP_ARROW ) ),
		Ui( LSN_STR( LSN_STR_KEY_DOWN_ARROW ) ),
		Ui( LSN_STR( LSN_STR_KEY_INSERT ) ),
		Ui( LSN_STR( LSN_STR_KEY_PAUSE ) ),
		Ui( LSN_STR( LSN_STR_KEY_PRINT_SCREEN ) ),
		Ui( LSN_STR( LSN_STR_KEY_SCROLL_LOCK ) ),
		Ui( LSN_STR( LSN_STR_KEY_NUM_LOCK ) ),
		Ui( LSN_STR( LSN_STR_KEY_MENU ) ),
		Ui( LSN_STR( LSN_STR_KEY_LEFT_SUPER ) ),
		Ui( LSN_STR( LSN_STR_KEY_RIGHT_SUPER ) ),
	};

#ifdef LSN_VULKAN1
	const char * const CPortableStrings::m_pcVulkan = Ui( LSN_STR( LSN_VULKAN__1 ) );
#endif
	const char * const CPortableStrings::m_pcGame = Ui( LSN_STR( LSN__GAME ) );
	const char * const CPortableStrings::m_pcPause = Ui( LSN_STR( LSN_GAME_PAUSE ) );
	const char * const CPortableStrings::m_pcUnpause = Ui( LSN_STR( LSN_GAME_UNPAUSE ) );
	const char * const CPortableStrings::m_pcReset = Ui( LSN_STR( LSN_GAME_RESET ) );
	const char * const CPortableStrings::m_pcPowerCycle = Ui( LSN_STR( LSN_GAME_POWER_CYCLE ) );
	const char * const CPortableStrings::m_pcReloadRom = Ui( LSN_STR( LSN_GAME_RELOAD_ROM ) );
	const char * const CPortableStrings::m_pcPowerOff = Ui( LSN_STR( LSN_GAME_POWER_OFF ) );
	const char * const CPortableStrings::m_pcRegion = Ui( LSN_STR( LSN_REGION ) );
	const char * const CPortableStrings::m_pcInput = Ui( LSN_STR( LSN_INPUT ) );
	const char * const CPortableStrings::m_pcCancel = Ui( LSN_STR( LSN_CANCEL ) );
	const char * const CPortableStrings::m_pcError = Ui( LSN_STR( LSN_ERROR ) );
	const char * const CPortableStrings::m_pcYes = Ui( LSN_STR( LSN_STR_YES ) );
	const char * const CPortableStrings::m_pcNo = Ui( LSN_STR( LSN_STR_NO ) );
	const char * const CPortableStrings::m_pcInputDialog = Ui( LSN_STR( LSN_INPUT_DIALOG ) );
	const char * const CPortableStrings::m_pcGlobalSettings = Ui( LSN_STR( LSN_INPUT_GLOBAL_SETTINGS ) );
	const char * const CPortableStrings::m_pcPerGameSettings = Ui( LSN_STR( LSN_INPUT_PER_GAME_SETTINGS ) );
	const char * const CPortableStrings::m_pcGeneral = Ui( LSN_STR( LSN_INPUT_GENERAL ) );
	const char * const CPortableStrings::m_pcConsoleType = Ui( LSN_STR( LSN_INPUT_CONSOLE_TYPE_ ) );
	const char * const CPortableStrings::m_pcSettings = Ui( LSN_STR( LSN_INPUT_SETTINGS ) );
	const char * const CPortableStrings::m_pcConfigure = Ui( LSN_STR( LSN_INPUT_CONFIGURE ) );
	const char * const CPortableStrings::m_pcExpansionPort = Ui( LSN_STR( LSN_INPUT_EXPANSION_PORT ) );
	const char * const CPortableStrings::m_pcUseFourScore = Ui( LSN_STR( LSN_INPUT_USE_4_SCORE ) );
	const char * const CPortableStrings::m_pcNes = Ui( LSN_STR( LSN_NES ) );
	const char * const CPortableStrings::m_pcFamicom = Ui( LSN_STR( LSN_FAMICOM ) );
	const char * const CPortableStrings::m_pcNone = Ui( LSN_STR( LSN_INPUT_NONE ) );
	const char * const CPortableStrings::m_pcStandardController = Ui( LSN_STR( LSN_INPUT_STANDARD_CONTROLLER ) );
	const char * const CPortableStrings::m_pcDirectionalPad = Ui( LSN_STR( LSN_DIRECTIONAL_PAD ) );
	const char * const CPortableStrings::m_pcSelectStart = Ui( LSN_STR( LSN_SELECT_START ) );
	const char * const CPortableStrings::m_pcButtons = Ui( LSN_STR( LSN_STR_BUTTONS ) );
	const char * const CPortableStrings::m_pcButtonLabel = Ui( LSN_STR( LSN_BUTTON_ ) );
	const char * const CPortableStrings::m_pcTurboLabel = Ui( LSN_STR( LSN_TURBO_ ) );
	const char * const CPortableStrings::m_pcDeadLabel = Ui( LSN_STR( LSN_DEAD_ ) );
	const char * const CPortableStrings::m_pcInputDevices = Ui( LSN_STR( LSN_INPUT_DEVICES ) );
	const char * const CPortableStrings::m_pcDeviceName = Ui( LSN_STR( LSN_DEVICE_NAME ) );
	const char * const CPortableStrings::m_pcDeviceType = Ui( LSN_STR( LSN_DEVICE_TYPE_ ) );
	const char * const CPortableStrings::m_pcStatus = Ui( LSN_STR( LSN_STATUS ) );
	const char * const CPortableStrings::m_pcUsbController = Ui( LSN_STR( LSN_USB_CONTROLLER ) );
	const char * const CPortableStrings::m_pcKeyboard = Ui( LSN_STR( LSN_KEYBOARD ) );
	const char * const CPortableStrings::m_pcConnected = Ui( LSN_STR( LSN_BALLOT_CHECK ) );
	const char * const CPortableStrings::m_pcDisconnected = Ui( LSN_STR( LSN_BALLOT_EX ) );
	const char * const CPortableStrings::m_pcQuickSet = Ui( LSN_STR( LSN_QUICK_SET ) );
	const char * const CPortableStrings::m_pcClearAll = Ui( LSN_STR( LSN_CLEAR_ALL ) );
	const char * const CPortableStrings::m_pcSetNormalButtons = Ui( LSN_STR( LSN_SET_NORMAL_BUTTONS ) );
	const char * const CPortableStrings::m_pcSetTurboButtons = Ui( LSN_STR( LSN_SET_TURBO_BUTTONS ) );
	const char * const CPortableStrings::m_pcPresets = Ui( LSN_STR( LSN_PRESET ) );
	const char * const CPortableStrings::m_pcCustom = Ui( LSN_STR( LSN_AUDIO_OPTIONS_CUSTOM ) );
	const char * const CPortableStrings::m_pcListening = Ui( LSN_STR( LSN_LISTENING_ ) );
	const char * const CPortableStrings::m_pcTurboGroup = Ui( LSN_STR( LSN_STR_TURBO_GROUP ) );
	const char * const CPortableStrings::m_pcTurboConfigure = Ui( LSN_STR( LSN_STR_TURBO_CONFIGURE ) );
	const char * const CPortableStrings::m_pcTurboSpeed = Ui( LSN_STR( LSN_STR_TURBO_SPEED ) );
	const char * const CPortableStrings::m_pcTurboSpeedHint = Ui( LSN_STR( LSN_STR_TURBO_SPEED_HINT ) );
	const char * const CPortableStrings::m_pcTurboStandard = Ui( LSN_STR( LSN_STR_TURBO_STANDARD ) );
	const char * const CPortableStrings::m_pcTtTurboConfigure = Ui( LSN_STR( LSN_STR_TT_TURBO_CONFIGURE ) );
	const char * const CPortableStrings::m_pcTtTurboSpeed = Ui( LSN_STR( LSN_STR_TT_TURBO_SPEED ) );
	const char * const CPortableStrings::m_pcTcTitle = Ui( LSN_STR( LSN_STR_TC_TITLE ) );
	const char * const CPortableStrings::m_pcTcPresets = Ui( LSN_STR( LSN_STR_TC_PRESETS ) );
	const char * const CPortableStrings::m_pcTcNew = Ui( LSN_STR( LSN_STR_TC_NEW ) );
	const char * const CPortableStrings::m_pcTcDuplicate = Ui( LSN_STR( LSN_STR_TC_DUPLICATE ) );
	const char * const CPortableStrings::m_pcTcDelete = Ui( LSN_STR( LSN_STR_TC_DELETE ) );
	const char * const CPortableStrings::m_pcTcPattern = Ui( LSN_STR( LSN_STR_TC_PATTERN ) );
	const char * const CPortableStrings::m_pcTcName = Ui( LSN_STR( LSN_STR_TC_NAME ) );
	const char * const CPortableStrings::m_pcTcStates = Ui( LSN_STR( LSN_STR_TC_STATES ) );
	const char * const CPortableStrings::m_pcTcLength = Ui( LSN_STR( LSN_STR_TC_LENGTH ) );
	const char * const CPortableStrings::m_pcTcPlayback = Ui( LSN_STR( LSN_STR_TC_PLAYBACK ) );
	const char * const CPortableStrings::m_pcTcLoop = Ui( LSN_STR( LSN_STR_TC_LOOP ) );
	const char * const CPortableStrings::m_pcTcOnce = Ui( LSN_STR( LSN_STR_TC_ONCE ) );
	const char * const CPortableStrings::m_pcTcRestart = Ui( LSN_STR( LSN_STR_TC_RESTART ) );
	const char * const CPortableStrings::m_pcTcHold = Ui( LSN_STR( LSN_STR_TC_HOLD ) );
	const char * const CPortableStrings::m_pcTcFps = Ui( LSN_STR( LSN_STR_TC_FPS ) );
	const char * const CPortableStrings::m_pcTcGlobal = Ui( LSN_STR( LSN_STR_TC_GLOBAL ) );
	const char * const CPortableStrings::m_pcTcSave = Ui( LSN_STR( LSN_STR_TC_SAVE ) );
	const char * const CPortableStrings::m_pcTcClose = Ui( LSN_STR( LSN_STR_TC_CLOSE ) );
	const char * const CPortableStrings::m_pcTcAllOff = Ui( LSN_STR( LSN_STR_TC_ALL_OFF ) );
	const char * const CPortableStrings::m_pcTcAllOn = Ui( LSN_STR( LSN_STR_TC_ALL_ON ) );
	const char * const CPortableStrings::m_pcTcAlternate = Ui( LSN_STR( LSN_STR_TC_ALTERNATE ) );
	const char * const CPortableStrings::m_pcTcInfo = Ui( LSN_STR( LSN_STR_TC_INFO ) );
	const char * const CPortableStrings::m_pcTcInfoGlobal = Ui( LSN_STR( LSN_STR_TC_INFO_GLOBAL ) );
	const char * const CPortableStrings::m_pcTcNewName = Ui( LSN_STR( LSN_STR_TC_NEW_NAME ) );
	const char * const CPortableStrings::m_pcTcCopyName = Ui( LSN_STR( LSN_STR_TC_COPY_NAME ) );
	const char * const CPortableStrings::m_pcTcCopyNameN = Ui( LSN_STR( LSN_STR_TC_COPY_NAME_N ) );
	const char * const CPortableStrings::m_pcTcErrName = Ui( LSN_STR( LSN_STR_TC_ERR_NAME ) );
	const char * const CPortableStrings::m_pcTcErrNameTaken = Ui( LSN_STR( LSN_STR_TC_ERR_NAME_TAKEN ) );
	const char * const CPortableStrings::m_pcTcErrStates = Ui( LSN_STR( LSN_STR_TC_ERR_STATES ) );
	const char * const CPortableStrings::m_pcTcErrLength = Ui( LSN_STR( LSN_STR_TC_ERR_LENGTH ) );
	const char * const CPortableStrings::m_pcTcErrFps = Ui( LSN_STR( LSN_STR_TC_ERR_FPS ) );
	const char * const CPortableStrings::m_pcTcErrSave = Ui( LSN_STR( LSN_STR_TC_ERR_SAVE ) );
	const char * const CPortableStrings::m_pcTcErrDelete = Ui( LSN_STR( LSN_STR_TC_ERR_DELETE ) );
	const char * const CPortableStrings::m_pcTcConfirmDelete = Ui( LSN_STR( LSN_STR_TC_CONFIRM_DELETE ) );
	const char * const CPortableStrings::m_pcTcUnsaved = Ui( LSN_STR( LSN_STR_TC_UNSAVED ) );
	const char * const CPortableStrings::m_pcTtTcPresets = Ui( LSN_STR( LSN_STR_TT_TC_PRESETS ) );
	const char * const CPortableStrings::m_pcTtTcNew = Ui( LSN_STR( LSN_STR_TT_TC_NEW ) );
	const char * const CPortableStrings::m_pcTtTcDuplicate = Ui( LSN_STR( LSN_STR_TT_TC_DUPLICATE ) );
	const char * const CPortableStrings::m_pcTtTcDelete = Ui( LSN_STR( LSN_STR_TT_TC_DELETE ) );
	const char * const CPortableStrings::m_pcTtTcName = Ui( LSN_STR( LSN_STR_TT_TC_NAME ) );
	const char * const CPortableStrings::m_pcTtTcStates = Ui( LSN_STR( LSN_STR_TT_TC_STATES ) );
	const char * const CPortableStrings::m_pcTtTcLength = Ui( LSN_STR( LSN_STR_TT_TC_LENGTH ) );
	const char * const CPortableStrings::m_pcTtTcCheck = Ui( LSN_STR( LSN_STR_TT_TC_CHECK ) );
	const char * const CPortableStrings::m_pcTtTcLoop = Ui( LSN_STR( LSN_STR_TT_TC_LOOP ) );
	const char * const CPortableStrings::m_pcTtTcOnce = Ui( LSN_STR( LSN_STR_TT_TC_ONCE ) );
	const char * const CPortableStrings::m_pcTtTcRestart = Ui( LSN_STR( LSN_STR_TT_TC_RESTART ) );
	const char * const CPortableStrings::m_pcTtTcHold = Ui( LSN_STR( LSN_STR_TT_TC_HOLD ) );
	const char * const CPortableStrings::m_pcTtTcFps = Ui( LSN_STR( LSN_STR_TT_TC_FPS ) );
	const char * const CPortableStrings::m_pcTtTcGlobal = Ui( LSN_STR( LSN_STR_TT_TC_GLOBAL ) );
	const char * const CPortableStrings::m_pcTtTcSave = Ui( LSN_STR( LSN_STR_TT_TC_SAVE ) );
	const char * const CPortableStrings::m_pcTtTcClose = Ui( LSN_STR( LSN_STR_TT_TC_CLOSE ) );
	const char * const CPortableStrings::m_pcTtTcAllOff = Ui( LSN_STR( LSN_STR_TT_TC_ALL_OFF ) );
	const char * const CPortableStrings::m_pcTtTcAllOn = Ui( LSN_STR( LSN_STR_TT_TC_ALL_ON ) );
	const char * const CPortableStrings::m_pcTtTcAlternate = Ui( LSN_STR( LSN_STR_TT_TC_ALTERNATE ) );
	const char * const CPortableStrings::m_pcFile = Ui( LSN_STR( LSN__FILE ) );
	const char * const CPortableStrings::m_pcOpenRom = Ui( LSN_STR( LSN_OPEN__ROM ) );
	const char * const CPortableStrings::m_pcOpenRecent = Ui( LSN_STR( LSN_OPEN_REC_ENT ) );
	const char * const CPortableStrings::m_pcClearRecent = Ui( LSN_STR( LSN_STR_CLEAR_MENU ) );
	const char * const CPortableStrings::m_pcOptions = Ui( LSN_STR( LSN__OPTIONS ) );
	const char * const CPortableStrings::m_pcVideoSize = Ui( LSN_STR( LSN_VIDEO_SIZE ) );
	const char * const CPortableStrings::m_pcFullScreen = Ui( LSN_STR( LSN_FULL_SCREEN ) );
	const char * const CPortableStrings::m_pcVideoFilter = Ui( LSN_STR( LSN_VIDEO_FILTER ) );
	const char * const CPortableStrings::m_pcHelp = Ui( LSN_STR( LSN__HELP ) );
	const char * const CPortableStrings::m_pcAboutMenu = Ui( LSN_STR( LSN_STR__ABOUT ) );
	const char * const CPortableStrings::m_pcQuit = Ui( LSN_STR( LSN_STR_QUIT_BEESNES ) );
	const char * const CPortableStrings::m_pcAboutBeesNes = Ui( LSN_STR( LSN_STR_ABOUT_BEESNES ) );
	const char * const CPortableStrings::m_pcAboutTitle = Ui( LSN_STR( LSN_STR_ABOUT_TITLE ) );
	const char * const CPortableStrings::m_pcAboutDesc = Ui( LSN_STR( LSN_STR_ABOUT_DESC ) );
	const char * const CPortableStrings::m_pcAboutCreator = Ui( LSN_STR( LSN_STR_ABOUT_CREATOR ) );
	const char * const CPortableStrings::m_pcAboutCopyright = Ui( LSN_STR( LSN_STR_ABOUT_COPYRIGHT ) );
	const char * const CPortableStrings::m_pcAboutCredits = Ui( LSN_STR( LSN_STR_ABOUT_CREDITS ) );
	const char * const CPortableStrings::m_pcAboutIcons8 = Ui( LSN_STR( LSN_STR_ABOUT_ICONS8 ) );
	const char * const CPortableStrings::m_pcOk = Ui( LSN_STR( LSN_OK ) );
	const char * const CPortableStrings::m_pcGitHubUrl = "https://github.com/L-Spiro/BeesNES";
	const char * const CPortableStrings::m_pcIcons8Url = "https://icons8.com";
	const char * const CPortableStrings::m_pcAboutCreditsText = "Icons by Icons8 (https://icons8.com), used under the Icons8 free license.\n"
			"\n"
			"nes_ntsc 0.2.2 (the Blargg NTSC filter), Copyright (C) 2006 Shay Green (blargg).  Used under the GNU Lesser "
				"General Public License, version 2.1.\n"
			"\n"
			"NTSC/CRT and PAL/CRT (the LMP88959 filters) by EMMIR, 2018-2023.\n"
			"\n"
			"palgen-persune, Copyright 2023 Persune.  Used under the MIT No Attribution license.\n"
			"\n"
			"miniz by Rich Geldreich.  Released into the public domain (the Unlicense).\n"
			"\n"
			"OpenAL Soft.  Used under the GNU Lesser General Public License.\n"
			"\n"
			"The ROM database is nes20db, the NES 2.0 XML database by NewRisingSun.\n"
			"\n"
			"CRT and decoder-chip color data:  ChthonVII (gamutthingy), patchy68k, PlainOldPants, Keith Raney, and DariusG.\n";
	const char * const CPortableStrings::m_pcBeesNes = Ui( LSN_STR( LSN_BEESNES ) );
	const char * const CPortableStrings::m_pcOpen = Ui( LSN_STR( LSN_STR_OPEN ) );
	const char * const CPortableStrings::m_pcSelectRom = Ui( LSN_STR( LSN_SELECT_ROM ) );
	const char * const CPortableStrings::m_pcNesRoms = Ui( LSN_STR( LSN_STR_NES_ROMS ) );
	const char * const CPortableStrings::m_pcUnableToLoadRom = Ui( LSN_STR( LSN_STR_UNABLE_TO_LOAD_ROM ) );
	const char * const CPortableStrings::m_pcZipMultipleRoms = Ui( LSN_STR( LSN_STR_ZIP_MULTIPLE_ROMS ) );
	const char * const CPortableStrings::m_pcZipSelectOne = Ui( LSN_STR( LSN_STR_ZIP_SELECT_ONE ) );
	const char * const CPortableStrings::m_pcZipNoRoms = Ui( LSN_STR( LSN_STR_ZIP_NO_ROMS ) );
	const char * const CPortableStrings::m_pcZipCantOpen = Ui( LSN_STR( LSN_STR_ZIP_CANT_OPEN ) );
	const char * const CPortableStrings::m_pcZipCantExtract = Ui( LSN_STR( LSN_STR_ZIP_CANT_EXTRACT ) );
	const char * const CPortableStrings::m_pcRomCantOpen = Ui( LSN_STR( LSN_STR_ROM_CANT_OPEN ) );
	const char * const CPortableStrings::m_pcRomInvalid = Ui( LSN_STR( LSN_STR_ROM_INVALID ) );
	const char * const CPortableStrings::m_pcSystemCreateFailed = Ui( LSN_STR( LSN_STR_SYSTEM_CREATE_FAILED ) );
	const char * const CPortableStrings::m_pcSystemLoadFailed = Ui( LSN_STR( LSN_STR_SYSTEM_LOAD_FAILED ) );
	const char * const CPortableStrings::m_pcKeyN = Ui( LSN_STR( LSN_STR_KEY_N ) );

}
