/**
 * Copyright L. Spiro 2023
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Provides a grouping of all of the window-/UI- specific settings, such as hotkeys, show/hide menu, etc.
 */

#pragma once

#include "../LSNLSpiroNes.h"

#ifdef LSN_USE_WINDOWS
#include <Helpers/LSWInputListenerBase.h>
typedef lsw::LSW_KEY															CUiKey;
#define LSN_DEFAULT_BEK_KEYMOD													0x00
#define LSN_DEFAULT_BEK_KEYCODE													VK_ESCAPE
#define LSN_DEFAULT_BEK_SCANCODE												0x00010001

#define LSN_DEFAULT_PAUSE_KEYMOD												0x00
#define LSN_DEFAULT_PAUSE_KEYCODE												VK_F2
#define LSN_DEFAULT_PAUSE_SCANCODE												0x003C0001

#define LSN_DEFAULT_RESET_KEYMOD												0x00
#define LSN_DEFAULT_RESET_KEYCODE												VK_F1
#define LSN_DEFAULT_RESET_SCANCODE												0x003B0001

#define LSN_DEFAULT_HRESET_KEYMOD												VK_LCONTROL
#define LSN_DEFAULT_HRESET_KEYCODE												VK_F1
#define LSN_DEFAULT_HRESET_SCANCODE												0x003B0001

#define LSN_DEFAULT_RECORD_VIDEO_KEYMOD											0x00
#define LSN_DEFAULT_RECORD_VIDEO_KEYCODE										VK_F9
#define LSN_DEFAULT_RECORD_VIDEO_SCANCODE										0x00430001

#define LSN_DEFAULT_SCREENSHOT_KEYMOD											0x00
#define LSN_DEFAULT_SCREENSHOT_KEYCODE											VK_F3
#define LSN_DEFAULT_SCREENSHOT_SCANCODE											0x003D0001

#define LSN_DEFAULT_EXPORT_SIGNAL_KEYMOD										0x00
#define LSN_DEFAULT_EXPORT_SIGNAL_KEYCODE										VK_F4
#define LSN_DEFAULT_EXPORT_SIGNAL_SCANCODE										0x003E0001

#define LSN_KEY_INIT( SCANCODE, KEYCODE, KEYMOD )								{ .dwScanCode = DWORD( SCANCODE ), .bKeyCode = BYTE( KEYCODE ), .bKeyModifier = BYTE( KEYMOD ) }
#else
#endif	// #ifdef LSN_USE_WINDOWS



namespace lsn {

	/**
	 * Struct LSN_WINDOW_OPTIONS
	 * \brief Provides a grouping of all of the window-/UI- specific settings, such as hotkeys, show/hide menu, etc.
	 *
	 * Description: Provides a grouping of all of the window-/UI- specific settings, such as hotkeys, show/hide menu, etc.
	 */
	struct LSN_WINDOW_OPTIONS {
		/** The key to get out of borderless mode. */
		CUiKey								ukBorderlessExitKey					= LSN_KEY_INIT( LSN_DEFAULT_BEK_SCANCODE, LSN_DEFAULT_BEK_KEYCODE, LSN_DEFAULT_BEK_KEYMOD );
		/** The key to pause emulation. */
		CUiKey								ukPauseKey							= LSN_KEY_INIT( LSN_DEFAULT_PAUSE_SCANCODE, LSN_DEFAULT_PAUSE_KEYCODE, LSN_DEFAULT_PAUSE_KEYMOD );
		/** The key to reset the system. */
		CUiKey								ukResetKey							= LSN_KEY_INIT( LSN_DEFAULT_RESET_SCANCODE, LSN_DEFAULT_RESET_KEYCODE, LSN_DEFAULT_RESET_KEYMOD );
		/** The key to hard-reset the system. */
		CUiKey								ukHardResetKey						= LSN_KEY_INIT( LSN_DEFAULT_HRESET_SCANCODE, LSN_DEFAULT_HRESET_KEYCODE, LSN_DEFAULT_HRESET_KEYMOD );
		/** The key to start/stop recording a video. */
		CUiKey								ukRecordVideoKey					= LSN_KEY_INIT( LSN_DEFAULT_RECORD_VIDEO_SCANCODE, LSN_DEFAULT_RECORD_VIDEO_KEYCODE, LSN_DEFAULT_RECORD_VIDEO_KEYMOD );
		/** The key to take a screenshot. */
		CUiKey								ukScreenshotKey						= LSN_KEY_INIT( LSN_DEFAULT_SCREENSHOT_SCANCODE, LSN_DEFAULT_SCREENSHOT_KEYCODE, LSN_DEFAULT_SCREENSHOT_KEYMOD );
		/** The key to export the PPU signal of the current frame. */
		CUiKey								ukExportSignalKey					= LSN_KEY_INIT( LSN_DEFAULT_EXPORT_SIGNAL_SCANCODE, LSN_DEFAULT_EXPORT_SIGNAL_KEYCODE, LSN_DEFAULT_EXPORT_SIGNAL_KEYMOD );
		/** Enter borderless mode on maximize? */
		bool								bGoBorderless						= true;
		/** Hide the menu in borderless maximized mode? */
		bool								bBorderlessHidesMenu				= true;
	};

}	// namespace lsn
