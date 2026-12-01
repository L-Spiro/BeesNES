/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The UTF-8 user-interface text and menu layouts shared by the macOS and Linux front ends (English, from
 *	LSNLocalization_en_us.h, which GCC cannot compile).
 */


#pragma once

#include "../Filters/LSNFilterBase.h"

namespace lsn {

	/**
	 * Class CPortableStrings
	 * \brief The UTF-8 user-interface text and menu layouts shared by the macOS and Linux front ends.
	 *
	 * Description: The UTF-8 user-interface text and menu layouts shared by the macOS and Linux front ends (English, from
	 *	LSNLocalization_en_us.h, which GCC cannot compile).
	 */
	class CPortableStrings {
	public :
		// == Types.
		/** A Video Size menu item. */
		struct LSN_SIZE_ITEM {
			double											dScale;								/**< The scale. */
			const char *									pcText;								/**< The menu text. */
		};

		/** A Video Filter menu item. */
		struct LSN_FILTER_ITEM {
			CFilterBase::LSN_FILTERS						fFilter;							/**< The filter. */
			const char *									pcText;								/**< The menu text. */
			bool											bSeparatorBefore;					/**< If true, a separator comes before the item. */
		};


		// == Members.
		/** The Video Size menu (LSN_SET_SCALE() on Windows). */
		static constexpr LSN_SIZE_ITEM						m_siSizes[] = {
			{ 1.0, "1×" },
			{ 1.75, "1.75×" },
			{ 2.0, "2×" },
			{ 3.0, "3×" },
			{ 3.5, "3.5×" },
			{ 4.0, "4×" },
			{ 5.0, "5×" },
			{ 5.25, "5.25×" },
			{ 6.0, "6×" },
			{ 7.0, "7×" },
			{ 8.0, "8×" },
			{ 8.75, "8.75×" },
			{ 9.0, "9×" },
			{ 10.0, "10×" },
			{ 10.5, "10.5×" },
		};

		/** The Video Filter menu (the software part of m_miVideoFilterMenu on Windows). */
		static constexpr LSN_FILTER_ITEM					m_fiFilters[] = {
			{ CFilterBase::LSN_F_INDEXED,					"Palette (Software)",												false },
			{ CFilterBase::LSN_F_NTSC_BLARGG,				"NTSC-M (Nintendo Entertainment System®) (Blargg)",			true },
			{ CFilterBase::LSN_F_NTSC_LSPIRO,				"NTSC-M (Nintendo Entertainment System®) (L. Spiro)",			true },
			{ CFilterBase::LSN_F_PAL_LSPIRO,				"PAL-I (PAL-A Nintendo Entertainment System®) (L. Spiro)",		false },
			{ CFilterBase::LSN_F_DENDY_LSPIRO,				"PAL-D/K (Dendy Famiclone) (L. Spiro)",								false },
			{ CFilterBase::LSN_F_PALM_LSPIRO,				"PAL-M (Brazil Famiclone) (L. Spiro)",								false },
			{ CFilterBase::LSN_F_PALN_LSPIRO,				"PAL-N (Argentina Famiclone) (L. Spiro)",							false },
			{ CFilterBase::LSN_F_NTSC_CRT_FULL,				"NTSC-M (Nintendo Entertainment System®) (LMP88959)",			true },
			{ CFilterBase::LSN_F_PAL_CRT_FULL,				"PAL-I (PAL-A Nintendo Entertainment System®) (LMP88959)",		false },
			{ CFilterBase::LSN_F_DENDY_CRT_FULL,			"PAL-D/K (Dendy Famiclone) (LMP88959)",								false },
			{ CFilterBase::LSN_F_AUTO_CRT_FULL,				"NTSC/PAL Auto (LMP88959)",											true },
			{ CFilterBase::LSN_F_AUTO_LSPIRO,				"NTSC/PAL Auto (L. Spiro)",											false },
		};

#ifdef LSN_VULKAN1
		static constexpr LSN_FILTER_ITEM					m_fiVulkanFilters[] = {
			{ CFilterBase::LSN_F_INDEXED_VULKAN1,			"Palette (Vulkan® 1)",												false },
			{ CFilterBase::LSN_F_NTSC_BLARGG_VULKAN1,		"NTSC-M (Nintendo Entertainment System®) (Blargg) (Vulkan® 1)",	true },
			{ CFilterBase::LSN_F_NTSC_J_BLARGG_VULKAN1,		"NTSC-J (Famicom®) (Blargg) (Vulkan® 1)",							false },
			{ CFilterBase::LSN_F_LSPIRONTSC_VULKAN1,		"NTSC-M (Nintendo Entertainment System®) (L. Spiro) (Vulkan® 1)",	true },
			{ CFilterBase::LSN_F_LSPIRONTSC_J_VULKAN1,		"NTSC-J (Famicom®) (L. Spiro) (Vulkan® 1)",							false },
			{ CFilterBase::LSN_F_LSPIROPAL_VULKAN1,			"PAL-I (PAL-A Nintendo Entertainment System®) (L. Spiro) (Vulkan® 1)",	false },
			{ CFilterBase::LSN_F_LSPIRODENDY_VULKAN1,		"PAL-D/K (Dendy Famiclone) (L. Spiro) (Vulkan® 1)",				false },
			{ CFilterBase::LSN_F_LSPIROPALM_VULKAN1,		"PAL-M (Brazil Famiclone) (L. Spiro) (Vulkan® 1)",					false },
			{ CFilterBase::LSN_F_LSPIROPALN_VULKAN1,		"PAL-N (Argentina Famiclone) (L. Spiro) (Vulkan® 1)",				false },
			{ CFilterBase::LSN_F_NTSC_CRT_FULL_VULKAN1,		"NTSC-M (Nintendo Entertainment System®) (LMP88959) (Vulkan® 1)",	true },
			{ CFilterBase::LSN_F_NTSC_J_CRT_FULL_VULKAN1,	"NTSC-J (Famicom®) (LMP88959) (Vulkan® 1)",							false },
			{ CFilterBase::LSN_F_PAL_CRT_FULL_VULKAN1,		"PAL-I (PAL-A Nintendo Entertainment System®) (LMP88959) (Vulkan® 1)",	false },
			{ CFilterBase::LSN_F_DENDY_CRT_FULL_VULKAN1,	"PAL-D/K (Dendy Famiclone) (LMP88959) (Vulkan® 1)",				false },
			{ CFilterBase::LSN_F_AUTO_CRT_FULL_VULKAN1,		"NTSC/PAL Auto (LMP88959) (Vulkan® 1)",							true },
			{ CFilterBase::LSN_F_LSPIRO_AUTO_VULKAN1,		"NTSC/PAL Auto (L. Spiro) (Vulkan® 1)",							false },
		};
		static constexpr const char *						m_pcVulkan = "Vulkan® 1";
#endif

		static constexpr const char *						m_pcGame = "Game";
		static constexpr const char *						m_pcPause = "Pause";
		static constexpr const char *						m_pcUnpause = "Unpause";
		static constexpr const char *						m_pcReset = "Reset";
		static constexpr const char *						m_pcPowerCycle = "Power Cycle";
		static constexpr const char *						m_pcReloadRom = "Reload ROM";
		static constexpr const char *						m_pcPowerOff = "Power Off";

		struct LSN_REGION_ITEM {
			LSN_PPU_METRICS									pmRegion;
			const char *									pcText;
		};

		static constexpr const char *						m_pcRegion = "Region";
		static constexpr LSN_REGION_ITEM					m_riRegions[] = {
			{ LSN_PM_UNKNOWN,								"Automatic" },
			{ LSN_PM_NTSC_M,								"NTSC-M (Nintendo Entertainment System®)" },
			{ LSN_PM_NTSC_J,								"NTSC-J (Famicom®)" },
			{ LSN_PM_PAL,									"PAL-I (PAL-A Nintendo Entertainment System®)" },
			{ LSN_PM_DENDY,									"PAL-D/K (Dendy Famiclone)" },
			{ LSN_PM_PALM,									"PAL-M (Brazil Famiclone)" },
			{ LSN_PM_PALN,									"PAL-N (Argentina Famiclone)" },
		};
		static constexpr const char *						m_pcInput = "Input";

		static constexpr const char *						m_pcCancel = "Cancel";
		static constexpr const char *						m_pcError = "Error";
		static constexpr const char *						m_pcYes = "Yes";
		static constexpr const char *						m_pcNo = "No";
		static constexpr const char *						m_pcInputDialog = "Input Configuration";
		static constexpr const char *						m_pcGlobalSettings = "Global Settings";
		static constexpr const char *						m_pcPerGameSettings = "Per-Game Settings";
		static constexpr const char *						m_pcGeneral = "General";
		static constexpr const char *						m_pcConsoleType = "Console Type:";
		static constexpr const char *						m_pcSettings = "Settings";
		static constexpr const char *						m_pcPlayers[4] = { "Player 1:", "Player 2:", "Player 3:", "Player 4:" };
		static constexpr const char *						m_pcConfigure = "Configure";
		static constexpr const char *						m_pcExpansionPort = "Expansion Port:";
		static constexpr const char *						m_pcUseFourScore = "Use Four Score™";
		static constexpr const char *						m_pcNes = "Nintendo Entertainment System®";
		static constexpr const char *						m_pcFamicom = "Famicom®";
		static constexpr const char *						m_pcNone = "None";
		static constexpr const char *						m_pcStandardController = "Standard Controller";

		struct LSN_CHOICE_ITEM {
			uint32_t										ui32Value;
			const char *									pcText;
		};

		static constexpr LSN_CHOICE_ITEM					m_ciExpansions[] = {
			{ LSN_CT_NONE,									"None" },
			{ LSN_CT_ARKANOID,								"Arkanoid Controller" },
			{ LSN_CT_BANDAI_HYPERSHOT,						"Bandai® Hyper Shot" },
			{ LSN_CT_BARCODE_BATTLER,						"Barcode Battler" },
			{ LSN_CT_BATTLE_BOX,							"Battle Box" },
			{ LSN_CT_EXCITING_BOXING_PUNCHING_BAG,			"Exciting Boxing Punching Bag" },
			{ LSN_CT_FAMILY_BASIC_KEYBOARD,					"Family Basic Keyboard" },
			{ LSN_CT_FAMILY_TRAINER,						"Family Trainer" },
			{ LSN_CT_FOUR_PLAYER_ADAPTER,					"4-Player Adaptor" },
			{ LSN_CT_HORI_TRACK,							"Hori Track" },
			{ LSN_CT_JISSEN_MAHJONG_CONTROLLER,				"Jissen Mahjong Controller" },
			{ LSN_CT_KONAMI_HYPER_SHOT,						"Konami® Hyper Shot" },
			{ LSN_CT_OEKA_KIDS_TABLET,						"Oeka Kids Tablet" },
			{ LSN_CT_PACHINKO_CONTROLLER,					"Pachinko Controller" },
			{ LSN_CT_PARTYTAP,								"Partytap" },
			{ LSN_CT_SUBOR_KEYBOARD,						"Subor® Keyboard" },
			{ LSN_CT_TURBO_FILE,							"Turbo File" },
		};

		static constexpr const char *						m_pcConfigTabs[8] = {
			"Buttons", "Alternative Buttons 1", "Alternative Buttons 2", "Alternative Buttons 3",
			"Alternative Buttons 4", "Alternative Buttons 5", "Alternative Buttons 6", "Alternative Buttons 7",
		};
		static constexpr const char *						m_pcButtonNames[8] = { "Up", "Left", "Right", "Down", "Select", "Start", "B", "A" };
		static constexpr const char *						m_pcDirectionalPad = "Directional Pad";
		static constexpr const char *						m_pcSelectStart = "Select/Start";
		static constexpr const char *						m_pcButtons = "Buttons";
		static constexpr const char *						m_pcButtonLabel = "Button:";
		static constexpr const char *						m_pcTurboLabel = "Turbo:";
		static constexpr const char *						m_pcDeadLabel = "Dead:";
		static constexpr const char *						m_pcInputDevices = "Input Devices";
		static constexpr const char *						m_pcDeviceName = "Device Name";
		static constexpr const char *						m_pcDeviceType = "Device Type";
		static constexpr const char *						m_pcStatus = "Status";
		static constexpr const char *						m_pcUsbController = "USB Controller";
		static constexpr const char *						m_pcKeyboard = "Keyboard";
		static constexpr const char *						m_pcConnected = "✓";
		static constexpr const char *						m_pcDisconnected = "✗";
		static constexpr const char *						m_pcQuickSet = "Quick Set";
		static constexpr const char *						m_pcClearAll = "Clear All";
		static constexpr const char *						m_pcSetNormalButtons = "Set Normal Buttons";
		static constexpr const char *						m_pcSetTurboButtons = "Set Turbo Buttons";
		static constexpr const char *						m_pcPresets = "Presets";
		static constexpr const char *						m_pcPresetNames[5] = {
			"WASD - OP - L;", "WASD - UI - JK", "↑←→↓ - QW - AS", "HORI Nintendo Switch™ Y+B Layout", "HORI Nintendo Switch™ B+A Layout",
		};
		static constexpr const char *						m_pcCustom = "Custom";
		static constexpr const char *						m_pcListening = "Listening…";
		static constexpr const char *						m_pcTurboGroup = "Turbo";
		static constexpr const char *						m_pcTurboConfigure = "Configure Turbo Patterns…";
		static constexpr const char *						m_pcTurboSpeed = "Global Turbo Pattern Speed Multiplier:";
		static constexpr const char *						m_pcTurboSpeedHint = "Higher Is Slower: IE 2 Makes Every State Last Twice as Long, Etc.";
		static constexpr const char *						m_pcTurboStandard = "Standard: 10 Repeating";
		static constexpr const char *						m_pcTtTurboConfigure = "Opens the Turbo Button Configuration dialog to create and edit and delete turbo patterns.  Patterns can also be macros that press a button in a timed sequence.";
		static constexpr const char *						m_pcTtTurboSpeed = "Multiplies how many frames each state of every turbo pattern lasts (for patterns that use the global speed multiplier).  1 to 60; higher is slower.";

		static constexpr const char *						m_pcTcTitle = "Turbo Button Configuration";
		static constexpr const char *						m_pcTcPresets = "Presets";
		static constexpr const char *						m_pcTcNew = "New";
		static constexpr const char *						m_pcTcDuplicate = "Duplicate";
		static constexpr const char *						m_pcTcDelete = "Delete";
		static constexpr const char *						m_pcTcPattern = "Pattern";
		static constexpr const char *						m_pcTcName = "Name:";
		static constexpr const char *						m_pcTcStates = "States:";
		static constexpr const char *						m_pcTcLength = "Length:";
		static constexpr const char *						m_pcTcPlayback = "Playback";
		static constexpr const char *						m_pcTcLoop = "Repeat While Held";
		static constexpr const char *						m_pcTcOnce = "Play Once";
		static constexpr const char *						m_pcTcRestart = "Restart From the Beginning on Each Press";
		static constexpr const char *						m_pcTcHold = "Hold the Button Down After the Pattern Ends";
		static constexpr const char *						m_pcTcFps = "Frames Per State:";
		static constexpr const char *						m_pcTcGlobal = "Use the Global Speed Multiplier";
		static constexpr const char *						m_pcTcSave = "Save";
		static constexpr const char *						m_pcTcClose = "Close";
		static constexpr const char *						m_pcTcAllOff = "Set All to 0";
		static constexpr const char *						m_pcTcAllOn = "Set All to 1";
		static constexpr const char *						m_pcTcAlternate = "Set to 10 Repeating";
		static constexpr const char *						m_pcTcInfo = "One Pass: {} Frames ({:.2f} Seconds at 60 FPS)";
		static constexpr const char *						m_pcTcInfoGlobal = "One Pass: {} Frames ({:.2f} Seconds at 60 FPS) × the Global Speed Multiplier";
		static constexpr const char *						m_pcTcNewName = "Pattern {}";
		static constexpr const char *						m_pcTcCopyName = "{} Copy";
		static constexpr const char *						m_pcTcCopyNameN = "{} Copy {}";
		static constexpr const char *						m_pcTcErrName = "The name must be 1 to 40 characters long and on one line.";
		static constexpr const char *						m_pcTcErrNameTaken = "A preset with this name already exists.  Preset names must be unique.";
		static constexpr const char *						m_pcTcErrStates = "The states must be 1 to 64 characters that are each 1 (pressed) or 0 (released).";
		static constexpr const char *						m_pcTcErrLength = "The length must be a whole number from 1 to 64.";
		static constexpr const char *						m_pcTcErrFps = "The frames per state must be a whole number from 1 to 255.";
		static constexpr const char *						m_pcTcErrSave = "The preset could not be saved to the Turbo folder.";
		static constexpr const char *						m_pcTcErrDelete = "The preset could not be deleted from the Turbo folder.";
		static constexpr const char *						m_pcTcConfirmDelete = "Delete the preset “{}”?";
		static constexpr const char *						m_pcTcUnsaved = "The current pattern has unsaved changes.  Save them?";
		static constexpr const char *						m_pcTtTcPresets = "The saved turbo patterns (in the Turbo folder).  Select one to edit it.  Saved patterns can be chosen for any turbo button in the Input Configuration dialog.";
		static constexpr const char *						m_pcTtTcNew = "Starts a new pattern.  It is added to the presets when it is saved.";
		static constexpr const char *						m_pcTtTcDuplicate = "Starts a new pattern that is a copy of the current one.";
		static constexpr const char *						m_pcTtTcDelete = "Deletes the selected preset (and its file).  Turbo buttons that use it go back to the standard pattern.";
		static constexpr const char *						m_pcTtTcName = "The name of the pattern as it appears in the turbo combo boxes.  Names must be unique (not counting case).";
		static constexpr const char *						m_pcTtTcStates = "The pattern as 1 (pressed) and 0 (released) states in the order they are played.  Typing here sets the length to the number of states typed.";
		static constexpr const char *						m_pcTtTcLength = "The number of states played (1 to 64).  States past the length are kept but not played.";
		static constexpr const char *						m_pcTtTcCheck = "Checked: the button is pressed during this state.  Unchecked: it is released.";
		static constexpr const char *						m_pcTtTcLoop = "The pattern repeats for as long as the button is held.";
		static constexpr const char *						m_pcTtTcOnce = "The pattern plays once each time the button is pressed (for macros such as special moves).";
		static constexpr const char *						m_pcTtTcRestart = "Repeating patterns:  checked restarts the pattern each time the button is pressed; unchecked continues where it left off when the button was released.  Patterns that play once always restart.";
		static constexpr const char *						m_pcTtTcHold = "Patterns that play once:  checked keeps the button pressed after the pattern ends (for as long as it is held); unchecked releases it.";
		static constexpr const char *						m_pcTtTcFps = "How many frames each state lasts (1 to 255) before the global speed multiplier.  1 means one state per frame.";
		static constexpr const char *						m_pcTtTcGlobal = "Checked: each state lasts this many times the global speed multiplier.  Unchecked: the timing is exact no matter the multiplier (best for macros).";
		static constexpr const char *						m_pcTtTcSave = "Saves the pattern to the Turbo folder (as a new preset or over the selected one).";
		static constexpr const char *						m_pcTtTcClose = "Closes the dialog.  Unsaved changes can be saved first.";
		static constexpr const char *						m_pcTtTcAllOff = "Sets every state to 0 (released).  The length does not change.";
		static constexpr const char *						m_pcTtTcAllOn = "Sets every state to 1 (pressed).  The length does not change.";
		static constexpr const char *						m_pcTtTcAlternate = "Sets the states to 1 0 1 0 and so on (pressed on the first state).  The length does not change.";

		// Menus.
		/** LSN__FILE. */
		static constexpr const char *						m_pcFile = "File";
		/** LSN_OPEN__ROM. */
		static constexpr const char *						m_pcOpenRom = "Open ROM…";
		/** LSN_OPEN_REC_ENT. */
		static constexpr const char *						m_pcOpenRecent = "Open Recent";
		/** Clears the recent-files list. */
		static constexpr const char *						m_pcClearRecent = "Clear Menu";
		/** LSN__OPTIONS. */
		static constexpr const char *						m_pcOptions = "Options";
		/** LSN_VIDEO_SIZE. */
		static constexpr const char *						m_pcVideoSize = "Video Size";
		/** LSN_FULL_SCREEN. */
		static constexpr const char *						m_pcFullScreen = "Full Screen";
		/** LSN_VIDEO_FILTER. */
		static constexpr const char *						m_pcVideoFilter = "Video Filter";
		/** LSN__HELP. */
		static constexpr const char *						m_pcHelp = "Help";
		/** LSN_STR__ABOUT. */
		static constexpr const char *						m_pcAboutMenu = "About BeesNES…";
		/** Quits. */
		static constexpr const char *						m_pcQuit = "Quit BeesNES";

		// The About dialog.
		/** LSN_STR_ABOUT_BEESNES. */
		static constexpr const char *						m_pcAboutBeesNes = "About BeesNES";
		/** LSN_STR_ABOUT_TITLE. */
		static constexpr const char *						m_pcAboutTitle = "BeesNES";
		/** LSN_STR_ABOUT_DESC. */
		static constexpr const char *						m_pcAboutDesc = "A sub-cycle–accurate Nintendo Entertainment System emulator.";
		/** LSN_STR_ABOUT_CREATOR. */
		static constexpr const char *						m_pcAboutCreator = "Created by Shawn (L. Spiro) Wilcoxen.";
		/** LSN_STR_ABOUT_COPYRIGHT. */
		static constexpr const char *						m_pcAboutCopyright = "Copyright © 2020–2026 Shawn (L. Spiro) Wilcoxen.  Released under the MIT License.";
		/** LSN_STR_ABOUT_CREDITS. */
		static constexpr const char *						m_pcAboutCredits = "Credits and Licenses";
		/** LSN_STR_ABOUT_ICONS8. */
		static constexpr const char *						m_pcAboutIcons8 = "Icons by Icons8";
		/** LSN_OK. */
		static constexpr const char *						m_pcOk = "OK";
		/** The URL of the BeesNES repository. */
		static constexpr const char *						m_pcGitHubUrl = "https://github.com/L-Spiro/BeesNES";
		/** The URL of Icons8 (its license asks for a visible link in the About section of desktop applications). */
		static constexpr const char *						m_pcIcons8Url = "https://icons8.com";
		/** The notices of the third-party code and data (as CAboutWindow::InitDialog(); names and licenses are not translated). */
		static constexpr const char *						m_pcAboutCreditsText =
			"Icons by Icons8 (https://icons8.com), used under the Icons8 free license.\n"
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
	};

}	// namespace lsn
