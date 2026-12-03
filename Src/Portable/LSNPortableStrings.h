#pragma once

#include "../Filters/LSNFilterBase.h"

namespace lsn {

	/**
	 * Class CPortableStrings
	 * \brief The UI strings of the portable (macOS and Linux) front ends, taken from the localization tables with the Windows menu mnemonics removed.
	 *
	 * Description: The UI strings of the portable (macOS and Linux) front ends, taken from the localization tables with the Windows menu
	 *	mnemonics removed.
	 */
	class CPortableStrings {
	public :
		/**
		 * Struct LSN_SIZE_ITEM
		 * \brief An item of the window-size choices.
		 *
		 * Description: An item of the window-size choices.
		 */
		struct LSN_SIZE_ITEM {
			double											dScale;		/**< The window scale. */
			const char *									pcText;		/**< The UTF-8 text of the item. */
		};

		/**
		 * Struct LSN_FILTER_ITEM
		 * \brief An item of the filter choices.
		 *
		 * Description: An item of the filter choices.
		 */
		struct LSN_FILTER_ITEM {
			CFilterBase::LSN_FILTERS						fFilter;			/**< The filter. */
			const char *									pcText;				/**< The UTF-8 text of the item. */
			bool											bSeparatorBefore;	/**< Whether a separator comes before the item in menus. */
		};

		/**
		 * Struct LSN_REGION_ITEM
		 * \brief An item of the region choices.
		 *
		 * Description: An item of the region choices.
		 */
		struct LSN_REGION_ITEM {
			LSN_PPU_METRICS									pmRegion;	/**< The region. */
			const char *									pcText;		/**< The UTF-8 text of the item. */
		};

		/**
		 * Struct LSN_CHOICE_ITEM
		 * \brief An item of a list of choices with numeric values.
		 *
		 * Description: An item of a list of choices with numeric values.
		 */
		struct LSN_CHOICE_ITEM {
			uint32_t										ui32Value;	/**< The value of the item. */
			const char *									pcText;		/**< The UTF-8 text of the item. */
		};

		/** The words used in the names of keys (see m_pcKeyWords). */
		enum LSN_KEY_WORDS {
			LSN_KW_RETURN,																	/**< Return. */
			LSN_KW_ENTER,																	/**< Enter. */
			LSN_KW_TAB,																		/**< Tab. */
			LSN_KW_SPACE,																	/**< Space. */
			LSN_KW_DELETE,																	/**< Delete (Backspace). */
			LSN_KW_FORWARD_DELETE,															/**< Forward Delete. */
			LSN_KW_ESC,																		/**< Escape. */
			LSN_KW_LEFT_COMMAND,															/**< Left Command. */
			LSN_KW_RIGHT_COMMAND,															/**< Right Command. */
			LSN_KW_LEFT_SHIFT,																/**< Left Shift. */
			LSN_KW_RIGHT_SHIFT,																/**< Right Shift. */
			LSN_KW_LEFT_OPTION,																/**< Left Option. */
			LSN_KW_RIGHT_OPTION,															/**< Right Option. */
			LSN_KW_LEFT_CONTROL,															/**< Left Control. */
			LSN_KW_RIGHT_CONTROL,															/**< Right Control. */
			LSN_KW_LEFT_ALT,																/**< Left Alt. */
			LSN_KW_RIGHT_ALT,																/**< Right Alt. */
			LSN_KW_CAPS_LOCK,																/**< Caps Lock. */
			LSN_KW_FN,																		/**< Fn. */
			LSN_KW_KEYPAD,																	/**< Keypad (a prefix for keypad keys). */
			LSN_KW_CLEAR,																	/**< Clear. */
			LSN_KW_HELP,																	/**< Help. */
			LSN_KW_HOME,																	/**< Home. */
			LSN_KW_END,																		/**< End. */
			LSN_KW_PAGE_UP,																	/**< Page Up. */
			LSN_KW_PAGE_DOWN,																/**< Page Down. */
			LSN_KW_LEFT_ARROW,																/**< Left Arrow. */
			LSN_KW_RIGHT_ARROW,																/**< Right Arrow. */
			LSN_KW_UP_ARROW,																/**< Up Arrow. */
			LSN_KW_DOWN_ARROW,																/**< Down Arrow. */
			LSN_KW_INSERT,																	/**< Insert. */
			LSN_KW_PAUSE,																	/**< Pause. */
			LSN_KW_PRINT_SCREEN,															/**< Print Screen. */
			LSN_KW_SCROLL_LOCK,																/**< Scroll Lock. */
			LSN_KW_NUM_LOCK,																/**< Num Lock. */
			LSN_KW_MENU,																	/**< Menu. */
			LSN_KW_LEFT_SUPER,																/**< Left Super. */
			LSN_KW_RIGHT_SUPER,																/**< Right Super. */
			LSN_KW_TOTAL,																	/**< The number of key words. */
		};

		static const LSN_SIZE_ITEM							m_siSizes[15];					/**< The window-size choices. */
		static const LSN_FILTER_ITEM						m_fiFilters[12];				/**< The filter choices. */
#ifdef LSN_VULKAN1
		static const LSN_FILTER_ITEM						m_fiVulkanFilters[15];			/**< The filter choices when Vulkan is used. */
#endif
		static const LSN_REGION_ITEM						m_riRegions[7];					/**< The region choices. */
		static const LSN_CHOICE_ITEM						m_ciExpansions[17];				/**< The expansion-port device choices. */
		static const char * const							m_pcPlayers[4];					/**< The names of the players. */
		static const char * const							m_pcConfigTabs[8];				/**< The names of the input configuration tabs. */
		static const char * const							m_pcButtonNames[8];				/**< The names of the controller buttons. */
		static const char * const							m_pcPresetNames[5];				/**< The names of the input presets. */
		static const char * const							m_pcKeyWords[LSN_KW_TOTAL];		/**< The key words (indexed by LSN_KEY_WORDS). */
#ifdef LSN_VULKAN1
		static const char * const							m_pcVulkan;						/**< The localized text "Vulkan 1". */
#endif
		static const char * const							m_pcGame;						/**< The localized text "Game". */
		static const char * const							m_pcPause;						/**< The localized text "Pause". */
		static const char * const							m_pcUnpause;					/**< The localized text "Unpause". */
		static const char * const							m_pcReset;						/**< The localized text "Reset". */
		static const char * const							m_pcPowerCycle;					/**< The localized text "Power Cycle". */
		static const char * const							m_pcReloadRom;					/**< The localized text "Reload ROM". */
		static const char * const							m_pcPowerOff;					/**< The localized text "Power Off". */
		static const char * const							m_pcRegion;						/**< The localized text "Region". */
		static const char * const							m_pcInput;						/**< The localized text "Input". */
		static const char * const							m_pcCancel;						/**< The localized text "Cancel". */
		static const char * const							m_pcError;						/**< The localized text "Error". */
		static const char * const							m_pcYes;						/**< The localized text "Yes". */
		static const char * const							m_pcNo;							/**< The localized text "No". */
		static const char * const							m_pcInputDialog;				/**< The localized text "Input Configuration". */
		static const char * const							m_pcGlobalSettings;				/**< The localized text "Global Settings". */
		static const char * const							m_pcPerGameSettings;			/**< The localized text "Per-Game Settings". */
		static const char * const							m_pcGeneral;					/**< The localized text "General". */
		static const char * const							m_pcConsoleType;				/**< The localized text "Console Type:". */
		static const char * const							m_pcSettings;					/**< The localized text "Settings". */
		static const char * const							m_pcConfigure;					/**< The localized text "Configure". */
		static const char * const							m_pcExpansionPort;				/**< The localized text "Expansion Port:". */
		static const char * const							m_pcUseFourScore;				/**< The localized text "Use Four Score // Use Four Score(TM)". */
		static const char * const							m_pcNes;						/**< The localized text "Nintendo Entertainment System(R) // Nintendo Entertainment System(R)". */
		static const char * const							m_pcFamicom;					/**< The localized text "Famicom(R) // Famicom(R)". */
		static const char * const							m_pcNone;						/**< The localized text "None". */
		static const char * const							m_pcStandardController;			/**< The localized text "Standard Controller". */
		static const char * const							m_pcDirectionalPad;				/**< The localized text "Directional Pad". */
		static const char * const							m_pcSelectStart;				/**< The localized text "Select/Start". */
		static const char * const							m_pcButtons;					/**< The localized text "Buttons". */
		static const char * const							m_pcButtonLabel;				/**< The localized text "Button:". */
		static const char * const							m_pcTurboLabel;					/**< The localized text "Turbo:". */
		static const char * const							m_pcDeadLabel;					/**< The localized text "Dead:". */
		static const char * const							m_pcInputDevices;				/**< The localized text "Input Devices". */
		static const char * const							m_pcDeviceName;					/**< The localized text "Device Name". */
		static const char * const							m_pcDeviceType;					/**< The localized text "Device Type". */
		static const char * const							m_pcStatus;						/**< The localized text "Status". */
		static const char * const							m_pcUsbController;				/**< The localized text "USB Controller". */
		static const char * const							m_pcKeyboard;					/**< The localized text "Keyboard". */
		static const char * const							m_pcConnected;					/**< The localized text "". */
		static const char * const							m_pcDisconnected;				/**< The localized text "". */
		static const char * const							m_pcQuickSet;					/**< The localized text "Quick Set". */
		static const char * const							m_pcClearAll;					/**< The localized text "Clear All". */
		static const char * const							m_pcSetNormalButtons;			/**< The localized text "Set Normal Buttons". */
		static const char * const							m_pcSetTurboButtons;			/**< The localized text "Set Turbo Buttons". */
		static const char * const							m_pcPresets;					/**< The localized text "Presets". */
		static const char * const							m_pcCustom;						/**< The localized text "Custom". */
		static const char * const							m_pcListening;					/**< The localized text "Listening... // Listening...". */
		static const char * const							m_pcTurboGroup;					/**< The localized text "Turbo". */
		static const char * const							m_pcTurboConfigure;				/**< The localized text "Configure Turbo Patterns...". */
		static const char * const							m_pcTurboSpeed;					/**< The localized text "Global Turbo Pattern Speed Multiplier:". */
		static const char * const							m_pcTurboSpeedHint;				/**< The localized text "Higher Is Slower: IE 2 Makes Every State Last Twice as Long, Etc.". */
		static const char * const							m_pcTurboStandard;				/**< The localized text "Standard: 10 Repeating". */
		static const char * const							m_pcTtTurboConfigure;			/**< The localized text "Opens the Turbo Button Configuration dialog to create and edit and de...". */
		static const char * const							m_pcTtTurboSpeed;				/**< The localized text "Multiplies how many frames each state of every turbo pattern lasts (f...". */
		static const char * const							m_pcTcTitle;					/**< The localized text "Turbo Button Configuration". */
		static const char * const							m_pcTcPresets;					/**< The localized text "Presets". */
		static const char * const							m_pcTcNew;						/**< The localized text "New". */
		static const char * const							m_pcTcDuplicate;				/**< The localized text "Duplicate". */
		static const char * const							m_pcTcDelete;					/**< The localized text "Delete". */
		static const char * const							m_pcTcPattern;					/**< The localized text "Pattern". */
		static const char * const							m_pcTcName;						/**< The localized text "Name:". */
		static const char * const							m_pcTcStates;					/**< The localized text "States:". */
		static const char * const							m_pcTcLength;					/**< The localized text "Length:". */
		static const char * const							m_pcTcPlayback;					/**< The localized text "Playback". */
		static const char * const							m_pcTcLoop;						/**< The localized text "Repeat While Held". */
		static const char * const							m_pcTcOnce;						/**< The localized text "Play Once". */
		static const char * const							m_pcTcRestart;					/**< The localized text "Restart From the Beginning on Each Press". */
		static const char * const							m_pcTcHold;						/**< The localized text "Hold the Button Down After the Pattern Ends". */
		static const char * const							m_pcTcFps;						/**< The localized text "Frames Per State:". */
		static const char * const							m_pcTcGlobal;					/**< The localized text "Use the Global Speed Multiplier". */
		static const char * const							m_pcTcSave;						/**< The localized text "Save". */
		static const char * const							m_pcTcClose;					/**< The localized text "Close". */
		static const char * const							m_pcTcAllOff;					/**< The localized text "Set All to 0". */
		static const char * const							m_pcTcAllOn;					/**< The localized text "Set All to 1". */
		static const char * const							m_pcTcAlternate;				/**< The localized text "Set to 10 Repeating". */
		static const char * const							m_pcTcInfo;						/**< The localized text "One Pass: {} Frames ({:.2f} Seconds at 60 FPS)". */
		static const char * const							m_pcTcInfoGlobal;				/**< The localized text "One Pass: {} Frames ({:.2f} Seconds at 60 FPS) the Global Speed Multi...". */
		static const char * const							m_pcTcNewName;					/**< The localized text "Pattern {}". */
		static const char * const							m_pcTcCopyName;					/**< The localized text "{} Copy". */
		static const char * const							m_pcTcCopyNameN;				/**< The localized text "{} Copy {}". */
		static const char * const							m_pcTcErrName;					/**< The localized text "The name must be 1 to 40 characters long and on one line.". */
		static const char * const							m_pcTcErrNameTaken;				/**< The localized text "A preset with this name already exists. Preset names must be unique.". */
		static const char * const							m_pcTcErrStates;				/**< The localized text "The states must be 1 to 64 characters that are each 1 (pressed) or 0...". */
		static const char * const							m_pcTcErrLength;				/**< The localized text "The length must be a whole number from 1 to 64.". */
		static const char * const							m_pcTcErrFps;					/**< The localized text "The frames per state must be a whole number from 1 to 255.". */
		static const char * const							m_pcTcErrSave;					/**< The localized text "The preset could not be saved to the Turbo folder.". */
		static const char * const							m_pcTcErrDelete;				/**< The localized text "The preset could not be deleted from the Turbo folder.". */
		static const char * const							m_pcTcConfirmDelete;			/**< The localized text "Delete the preset "{}"?". */
		static const char * const							m_pcTcUnsaved;					/**< The localized text "The current pattern has unsaved changes. Save them?". */
		static const char * const							m_pcTtTcPresets;				/**< The localized text "The saved turbo patterns (in the Turbo folder). Select one to edit it...". */
		static const char * const							m_pcTtTcNew;					/**< The localized text "Starts a new pattern. It is added to the presets when it is saved.". */
		static const char * const							m_pcTtTcDuplicate;				/**< The localized text "Starts a new pattern that is a copy of the current one.". */
		static const char * const							m_pcTtTcDelete;					/**< The localized text "Deletes the selected preset (and its file). Turbo buttons that use it...". */
		static const char * const							m_pcTtTcName;					/**< The localized text "The name of the pattern as it appears in the turbo combo boxes. Names...". */
		static const char * const							m_pcTtTcStates;					/**< The localized text "The pattern as 1 (pressed) and 0 (released) states in the order they...". */
		static const char * const							m_pcTtTcLength;					/**< The localized text "The number of states played (1 to 64). States past the length are kep...". */
		static const char * const							m_pcTtTcCheck;					/**< The localized text "Checked: the button is pressed during this state. Unchecked: it is re...". */
		static const char * const							m_pcTtTcLoop;					/**< The localized text "The pattern repeats for as long as the button is held.". */
		static const char * const							m_pcTtTcOnce;					/**< The localized text "The pattern plays once each time the button is pressed (for macros su...". */
		static const char * const							m_pcTtTcRestart;				/**< The localized text "Repeating patterns: checked restarts the pattern each time the button...". */
		static const char * const							m_pcTtTcHold;					/**< The localized text "Patterns that play once: checked keeps the button pressed after the p...". */
		static const char * const							m_pcTtTcFps;					/**< The localized text "How many frames each state lasts (1 to 255) before the global speed m...". */
		static const char * const							m_pcTtTcGlobal;					/**< The localized text "Checked: each state lasts this many times the global speed multiplier...". */
		static const char * const							m_pcTtTcSave;					/**< The localized text "Saves the pattern to the Turbo folder (as a new preset or over the se...". */
		static const char * const							m_pcTtTcClose;					/**< The localized text "Closes the dialog. Unsaved changes can be saved first.". */
		static const char * const							m_pcTtTcAllOff;					/**< The localized text "Sets every state to 0 (released). The length does not change.". */
		static const char * const							m_pcTtTcAllOn;					/**< The localized text "Sets every state to 1 (pressed). The length does not change.". */
		static const char * const							m_pcTtTcAlternate;				/**< The localized text "Sets the states to 1 0 1 0 and so on (pressed on the first state). Th...". */
		static const char * const							m_pcFile;						/**< The localized text "File". */
		static const char * const							m_pcOpenRom;					/**< The localized text "Open ROM". */
		static const char * const							m_pcOpenRecent;					/**< The localized text "Open Recent". */
		static const char * const							m_pcClearRecent;				/**< The localized text "Clear Menu". */
		static const char * const							m_pcOptions;					/**< The localized text "Options". */
		static const char * const							m_pcVideoSize;					/**< The localized text "Video Size". */
		static const char * const							m_pcFullScreen;					/**< The localized text "Full Screen". */
		static const char * const							m_pcVideoFilter;				/**< The localized text "Video Filter". */
		static const char * const							m_pcHelp;						/**< The localized text "Help". */
		static const char * const							m_pcAboutMenu;					/**< The localized text "About BeesNES...". */
		static const char * const							m_pcQuit;						/**< The localized text "Quit BeesNES". */
		static const char * const							m_pcAboutBeesNes;				/**< The localized text "About BeesNES". */
		static const char * const							m_pcAboutTitle;					/**< The localized text "BeesNES". */
		static const char * const							m_pcAboutDesc;					/**< The localized text "A sub-cycle-accurate Nintendo Entertainment System emulator.". */
		static const char * const							m_pcAboutCreator;				/**< The localized text "Created by Shawn (L. Spiro) Wilcoxen.". */
		static const char * const							m_pcAboutCopyright;				/**< The localized text "Copyright 2020-2026 Shawn (L. Spiro) Wilcoxen. Released under the MIT...". */
		static const char * const							m_pcAboutCredits;				/**< The localized text "Credits and Licenses". */
		static const char * const							m_pcAboutIcons8;				/**< The localized text "Icons by Icons8". */
		static const char * const							m_pcOk;							/**< The localized text "OK". */
		static const char * const							m_pcGitHubUrl;					/**< The URL of the BeesNES GitHub page. */
		static const char * const							m_pcIcons8Url;					/**< The URL of Icons8. */
		static const char * const							m_pcAboutCreditsText;			/**< The credits text of the About dialog. */
		static const char * const							m_pcBeesNes;					/**< The localized text "BeesNES". */
		static const char * const							m_pcOpen;						/**< The localized text "Open". */
		static const char * const							m_pcSelectRom;					/**< The localized text "Select ROM". */
		static const char * const							m_pcNesRoms;					/**< The localized text "NES ROMs". */
		static const char * const							m_pcUnableToLoadRom;			/**< The localized text "Unable to load the ROM.". */
		static const char * const							m_pcZipMultipleRoms;			/**< The localized text "The ZIP file contains more than 1 ROM.". */
		static const char * const							m_pcZipSelectOne;				/**< The localized text "The ZIP file contains more than 1 ROM; select one.". */
		static const char * const							m_pcZipNoRoms;					/**< The localized text "The ZIP file contains no .NES ROMs.". */
		static const char * const							m_pcZipCantOpen;				/**< The localized text "Unable to open the ZIP file.". */
		static const char * const							m_pcZipCantExtract;				/**< The localized text "Unable to extract the ROM from the ZIP file.". */
		static const char * const							m_pcRomCantOpen;				/**< The localized text "Unable to open the ROM file.". */
		static const char * const							m_pcRomInvalid;					/**< The localized text "Not a valid .NES ROM.". */
		static const char * const							m_pcSystemCreateFailed;			/**< The localized text "Unable to create the system.". */
		static const char * const							m_pcSystemLoadFailed;			/**< The localized text "The system could not load the ROM.". */
		static const char * const							m_pcKeyN;						/**< The localized text "Key {}". */
		static const char * const							m_pcAudio;						/**< The localized text "Audio". */
		static const char * const							m_pcAudioOptions;				/**< The localized text "Audio Options". */
		static const char * const							m_pcVideo;						/**< The localized text "Video". */
		static const char * const							m_pcVideoOptions;				/**< The localized text "Video Options". */
		static const char * const							m_pcVoHost;						/**< The localized text "Host Machine". */
		static const char * const							m_pcVoGlobal;					/**< The localized text "Global Settings". */
		static const char * const							m_pcVoPerGame;					/**< The localized text "Per-Game Settings". */
		static const char * const							m_pcVoRegionalPreset;			/**< The localized text "Regional Preset:". */
		static const char * const							m_pcVoRestoreDefaults;			/**< The localized text "Restore Defaults". */
		static const char * const							m_pcVoPalTypes;					/**< The localized text "Palette Files (*.pal, *.fpal) *.pal;*.fpal All Files (*.*) *.*". */
		static const char * const							m_pcVoTtRegionalPreset;			/**< The localized text "Select the region whose settings to edit. Each region keeps its own s...". */
		static const char * const							m_pcVoTtRestoreDefaults;		/**< The localized text "Restores the default settings of this filter for the selected regiona...". */
		static const char * const							m_pcVoTtRestoreHostDefaults;	/**< The localized text "Restores the default settings of your monitor.". */
		static const char * const							m_pcVoTtRestoreConvDefaults;	/**< The localized text "Restores the default convolution settings of this filter for the sele...". */
		static const char * const							m_pcAoGlobal;					/**< The localized text "Global Settings". */
		static const char * const							m_pcAoPerGame;					/**< The localized text "Per-Game Settings". */
		static const char * const							m_pcAoStreamToFile;				/**< The localized text "Stream to File". */
		static const char * const							m_pcAoGeneral;					/**< The localized text "Output Settings". */
		static const char * const							m_pcAoDevice;					/**< The localized text "Device:". */
		static const char * const							m_pcAoEnabled;					/**< The localized text "Enabled". */
		static const char * const							m_pcAoFormat;					/**< The localized text "Format:". */
		static const char * const							m_pcAoDither;					/**< The localized text "Dither". */
		static const char * const							m_pcAoVolume;					/**< The localized text "Volume:". */
		static const char * const							m_pcAoBgVol;					/**< The localized text "BG Vol:". */
		static const char * const							m_pcAoCharacteristics;			/**< The localized text "Audio Characteristics". */
		static const char * const							m_pcAoPreset;					/**< The localized text "Preset:". */
		static const char * const							m_pcAoCustom;					/**< The localized text "Custom". */
		static const char * const							m_pcAoLpf;						/**< The localized text "LPF Hz:". */
		static const char * const							m_pcAoHpf1;						/**< The localized text "HPF 1 Hz:". */
		static const char * const							m_pcAoHpf2;						/**< The localized text "HPF 2 Hz:". */
		static const char * const							m_pcAoHpf3;						/**< The localized text "HPF 3 Hz:". */
		static const char * const							m_pcAoP1Volume;					/**< The localized text "Pulse 1 Vol:". */
		static const char * const							m_pcAoP2Volume;					/**< The localized text "Pulse 2 Vol:". */
		static const char * const							m_pcAoTriVolume;				/**< The localized text "Triangle Vol:". */
		static const char * const							m_pcAoNoiseVolume;				/**< The localized text "Noise Vol:". */
		static const char * const							m_pcAoDmcVolume;				/**< The localized text "DMC Vol:". */
		static const char * const							m_pcAoInvert;					/**< The localized text "Invert". */
		static const char * const							m_pcAoNoiseHum;					/**< The localized text "Noise/Mains Hum". */
		static const char * const							m_pcAoRp2A03;					/**< The localized text "RP2A03 (Original Console)". */
		static const char * const							m_pcAoRaw;						/**< The localized text "Raw Audio Signal". */
		static const char * const							m_pcAoCaptureOutput;			/**< The localized text "Capture Output". */
		static const char * const							m_pcAoPath;						/**< The localized text "Path:". */
		static const char * const							m_pcAoBrowse;					/**< The localized text "Browse". */
		static const char * const							m_pcAoHz;						/**< The localized text "Hz:". */
		static const char * const							m_pcAoBits;						/**< The localized text "Bits:". */
		static const char * const							m_pcAoDecided;					/**< The localized text "Decided via Settings". */
		static const char * const							m_pcAoStartCondition;			/**< The localized text "Start Condition:". */
		static const char * const							m_pcAoEndCondition;				/**< The localized text "End Condition:". */
		static const char * const							m_pcAoStartSample;				/**< The localized text "Start at Sample... // Start at Sample...". */
		static const char * const							m_pcAoEndSample;				/**< The localized text "End at Sample... // End at Sample...". */
		static const char * const							m_pcAoNone;						/**< The localized text "None". */
		static const char * const							m_pcAoNonSilent;				/**< The localized text "First Non-Zero". */
		static const char * const							m_pcAoDuration;					/**< The localized text "Duration (Seconds)". */
		static const char * const							m_pcAoSilenceFor;				/**< The localized text "Silence for (Seconds)". */
		static const char * const							m_pcAoWavFiles;					/**< The localized text "WAV Files (*.wav) *.wav". */
		static const char * const							m_pcAoMetadata;					/**< The localized text "Metadata". */
		static const char * const							m_pcAoMetaAll;					/**< The localized text "All". */
		static const char * const							m_pcAoMetaNone;					/**< The localized text "None". */
		static const char * const							m_pcAoMetaPulse1;				/**< The localized text "Pulse 1 ($4000-$4003)". */
		static const char * const							m_pcAoMetaPulse2;				/**< The localized text "Pulse 2 ($4004-$4007)". */
		static const char * const							m_pcAoMetaTriangle;				/**< The localized text "Triangle ($4008-$400B)". */
		static const char * const							m_pcAoMetaNoise;				/**< The localized text "Noise ($400C-$400F)". */
		static const char * const							m_pcAoMetaDmc;					/**< The localized text "DMC ($4010-$4013)". */
		static const char * const							m_pcAoMetaStatus;				/**< The localized text "Status ($4015)". */
		static const char * const							m_pcAoMetaFrame;				/**< The localized text "Frame Counter ($4017)". */
		static const char * const							m_pcAoCaptureAll;				/**< The localized text "Log Redundant Writes (Even When Nothing Changes)". */
		static const char * const							m_pcAoErrPath;					/**< The localized text "A valid path must be supplied.". */
		static const char * const							m_pcAoErrSamePaths;				/**< The localized text "Cannot output 2 streams to the same path at once.". */
		static const char * const							m_pcAoErrStart;					/**< The localized text "The selected starting condition requires a valid numeric input. This...". */
		static const char * const							m_pcAoErrEnd;					/**< The localized text "The selected stopping condition requires a valid numeric input. This...". */
		static const char * const							m_pcAoErrDuration;				/**< The localized text "Durations must be positive values larger than 0.". */
		static const char * const							m_pcAoErrStopSample;			/**< The localized text "The stop sample must be greater than the start sample.". */
		static const char * const							m_pcWavPcm;						/**< The localized text "PCM". */
		static const char * const							m_pcWavFloat;					/**< The localized text "IEEE Floating Point". */
		static const char * const							m_pcAudacityMeta;				/**< The localized text "Audacity Format: [start time]\ [end time]\ [label text]\\r\\n". */
		static const char * const							m_pcTools;						/**< The localized text "Tools". */
		static const char * const							m_pcPatchMenu;					/**< The localized text "iPatch". */
		static const char * const							m_pcPatchTitle;					/**< The localized text "iPatch: Patch a ROM". */
		static const char * const							m_pcPatchFile;					/**< The localized text "File". */
		static const char * const							m_pcPatchRomToPatch;			/**< The localized text "ROM to Patch:". */
		static const char * const							m_pcPatchPatchFiles;			/**< The localized text "Patch File(s):". */
		static const char * const							m_pcPatchBrowse;				/**< The localized text "Browse". */
		static const char * const							m_pcPatchQuickPatch;			/**< The localized text "Quick Patch". */
		static const char * const							m_pcPatchSrcInfo;				/**< The localized text "Source ROM Information". */
		static const char * const							m_pcPatchPatch;					/**< The localized text "Patch". */
		static const char * const							m_pcPatchDetails;				/**< The localized text "Details". */
		static const char * const							m_pcPatchIsCompatible;			/**< The localized text "Patch file is compatible with the current ROM file based on the embed...". */
		static const char * const							m_pcPatchLikelyCompatible;		/**< The localized text "* Patch file is likely compatible with the current ROM file based on...". */
		static const char * const							m_pcPatchCompatUnknown;			/**< The localized text "** Patch file compatibility with the current ROM file is unknown. **". */
		static const char * const							m_pcPatchNotCompatible;			/**< The localized text "*** Patch file is not compatible with the current ROM file based on t...". */
		static const char * const							m_pcPatchRevealCompatible;		/**< The localized text "Reveal Compatible". */
		static const char * const							m_pcPatchSelectCompatible;		/**< The localized text "Select Compatible". */
		static const char * const							m_pcPatchRevealBps;				/**< The localized text "Reveal All BPS Files". */
		static const char * const							m_pcPatchExpandSelected;		/**< The localized text "Expand Selected". */
		static const char * const							m_pcPatchExpandAll;				/**< The localized text "Expand All". */
		static const char * const							m_pcPatchCollapseSelected;		/**< The localized text "Collapse Selected". */
		static const char * const							m_pcPatchCollapseAll;			/**< The localized text "Collapse All". */
		static const char * const							m_pcPatchWarnIncompatible1;		/**< The localized text "WARNING: The selected patch is incompatible with the current ROM file...". */
		static const char * const							m_pcPatchWarnIncompatibleX;		/**< The localized text "WARNING: At least one of the selected patches is incompatible with th...". */
		static const char * const							m_pcPatchWarnTitle;				/**< The localized text "Incompatible Patch". */
		static const char * const							m_pcPatchUnableToCreate;		/**< The localized text "Failed to create patch file: {}". */
		static const char * const							m_pcPatchUnableToWrite;			/**< The localized text "Failed to write patched ROM to file: {}". */
		static const char * const							m_pcPatchOutOfMemory;			/**< The localized text "Out of memory creating 1 or more patch(es).". */
		static const char * const							m_pcOutOfMemory;				/**< The localized text "Out of memory.". */
		static const char * const							m_pcInvalidFileFormat;			/**< The localized text "Invalid file format.". */
		static const char * const							m_pcOutputFolder;				/**< The localized text "Output Folder". */
		static const char * const							m_pcPatchFullCrc;				/**< The localized text "Full CRC32:". */
		static const char * const							m_pcPatchRomCrc;				/**< The localized text "ROM CRC32:". */
		static const char * const							m_pcPatchHeaderlessCrc;			/**< The localized text "Headerless CRC32:". */
		static const char * const							m_pcPatchMd5;					/**< The localized text "MD5:". */
		static const char * const							m_pcPatchHeaderlessMd5;			/**< The localized text "Headerless MD5:". */
		static const char * const							m_pcPatchPgmSize;				/**< The localized text "ROM PGM Size:". */
		static const char * const							m_pcPatchChrSize;				/**< The localized text "ROM CHR Size:". */
		static const char * const							m_pcPatchSizeFormat;			/**< The localized text "{0:08X} ({0} bytes, {1:g} kibibytes)". */
		static const char * const							m_pcPatchMirroring;				/**< The localized text "Mirroring:". */
		static const char * const							m_pcPatchVertical;				/**< The localized text "Vertical". */
		static const char * const							m_pcPatchHorizontal;			/**< The localized text "Horizontal". */
		static const char * const							m_pcPatch4Screens;				/**< The localized text "4 Screens". */
		static const char * const							m_pcPatchScreenA;				/**< The localized text "Screen A". */
		static const char * const							m_pcPatchScreenB;				/**< The localized text "Screen B". */
		static const char * const							m_pcPatchSourceCrc;				/**< The localized text "Source ROM CRC32: {:08X}". */
		static const char * const							m_pcPatchRomFiles;				/**< The localized text "NES ROMs (*.nes, *.zip)". */
		static const char * const							m_pcPatchPatchFileTypes;		/**< The localized text "Patch Files (*.ips, *.bps, *.zip)". */
		static const char * const							m_pcPatchNesFiles;				/**< The localized text "NES Files (*.nes)". */
		static const char * const							m_pcCheatsMenu;								/**< The Tools > Cheats menu item. */
		static const char * const							m_pcCheatsTitle;								/**< The title of the Cheats dialog. */
		static const char * const							m_pcCheatsManage;							/**< The group of the Cheats dialog. */
		static const char * const							m_pcCheatActivate;							/**< The Activate button. */
		static const char * const							m_pcCheatDeactivate;							/**< The Deactivate button. */
		static const char * const							m_pcCheatActivateWithHotkey;					/**< The Activate With Hotkey button and dialog title. */
		static const char * const							m_pcCheatImport;								/**< The Import toolbar button. */
		static const char * const							m_pcCheatExportSelected;						/**< The Export Selected toolbar button. */
		static const char * const							m_pcCheatAdd;								/**< The Add toolbar button. */
		static const char * const							m_pcCheatDelete;								/**< The Delete toolbar button. */
		static const char * const							m_pcCheatEdit;								/**< The Edit toolbar button. */
		static const char * const							m_pcCheatDuplicate;							/**< The Duplicate toolbar button. */
		static const char * const							m_pcCheatFilter;								/**< The placeholder of the Filter field. */
		static const char * const							m_pcCheatSearch;								/**< The placeholder of the Search field. */
		static const char * const							m_pcCheatCodes;								/**< The Codes column. */
		static const char * const							m_pcCheatHotkeys;							/**< The Hotkey(s) column. */
		static const char * const							m_pcCheatCodesBox;							/**< The placeholder of the Codes box. */
		static const char * const							m_pcCheatNotes;								/**< The placeholder of the Notes box. */
		static const char * const							m_pcCheatAddCheat;							/**< The title of the Add Cheat dialog. */
		static const char * const							m_pcCheatEditCheat;							/**< The title of the Edit Cheat dialog. */
		static const char * const							m_pcCheatDeleteCheat;						/**< The title of the delete confirmation. */
		static const char * const							m_pcCheatDuplicateCheat;						/**< The title of the Duplicate Cheat dialog. */
		static const char * const							m_pcCheatMenuAdd;							/**< The Add Cheat context-menu item. */
		static const char * const							m_pcCheatMenuDelete;							/**< The Delete Cheat context-menu item. */
		static const char * const							m_pcCheatMenuDuplicate;						/**< The Duplicate Cheat context-menu item. */
		static const char * const							m_pcCheatMenuEdit;							/**< The Edit Cheat context-menu item. */
		static const char * const							m_pcCheatMenuEnable;							/**< The Enable Cheats context-menu item. */
		static const char * const							m_pcCheatMenuDisable;						/**< The Disable Cheats context-menu item. */
		static const char * const							m_pcCheatMenuEnableWithHotkey;				/**< The Enable With Hotkey context-menu item. */
		static const char * const							m_pcCheatMenuClearHotkeys;					/**< The Clear Hotkeys context-menu item. */
		static const char * const							m_pcCheatMenuDisableAll;						/**< The Disable All Cheats context-menu item. */
		static const char * const							m_pcCheatMenuReveal;							/**< The Reveal Enabled Cheats context-menu item. */
		static const char * const							m_pcCheatMenuSelect;							/**< The Select Enabled Cheats context-menu item. */
		static const char * const							m_pcCheatCustomTag;							/**< The tag of custom cheats. */
		static const char * const							m_pcCheatToggleColon;						/**< The Toggle: prefix of the Hotkey(s) column. */
		static const char * const							m_pcCheatEnableColon;						/**< The Enable: prefix of the Hotkey(s) column. */
		static const char * const							m_pcCheatDisableColon;						/**< The Disable: prefix of the Hotkey(s) column. */
		static const char * const							m_pcCheatOtherRomTitle;						/**< The title of the question about cheats enabled for another ROM. */
		static const char * const							m_pcCheatOtherRom;							/**< The question about cheats enabled for another ROM ({} = count). */
		static const char * const							m_pcCheatOtherRomConflicts;					/**< The cheats that could not be kept for the new ROM ({} = count). */
		static const char * const							m_pcCheatTitleLabel;							/**< The Title: label. */
		static const char * const							m_pcCheatDescriptionLabel;					/**< The Description: label. */
		static const char * const							m_pcCheatGameGenie;							/**< The Game Genie label. */
		static const char * const							m_pcCheatRawFormat;							/**< The AAAA:VV or AAAA:VV:CC label. */
		static const char * const							m_pcCheatEditHint;							/**< The hint under the code fields. */
		static const char * const							m_pcCheatEnabled;							/**< The Enabled check box. */
		static const char * const							m_pcCheatHotkeysGroup;						/**< The Hotkeys group. */
		static const char * const							m_pcCheatToggle;								/**< The Toggle radio button. */
		static const char * const							m_pcCheatEnableDisable;						/**< The Enable/Disable radio button. */
		static const char * const							m_pcCheatToggleKey;							/**< The Toggle Key: label. */
		static const char * const							m_pcCheatEnableKey;							/**< The Enable Key: label. */
		static const char * const							m_pcCheatDisableKey;							/**< The Disable Key: label. */
		static const char * const							m_pcCheatClearHotkeys;						/**< The Clear Hotkeys button. */
		static const char * const							m_pcCheatNoHotkey;							/**< The text of a hotkey button without a key. */
		static const char * const							m_pcCheatPressAKey;							/**< The text of a hotkey button while listening. */
		static const char * const							m_pcCheatErrNoTitle;							/**< The error for a cheat without a title. */
		static const char * const							m_pcCheatErrNoCodes;							/**< The error for a cheat without codes. */
		static const char * const							m_pcCheatErrBadCode;							/**< The error for an invalid code ({} = line, {} = text). */
		static const char * const							m_pcCheatErrSameKey;							/**< The error for the same Enable and Disable keys. */
		static const char * const							m_pcCheatDeleteConfirm;						/**< The question before deleting cheats. */
		static const char * const							m_pcCheatConflict;							/**< The text of a cheat that could not be enabled ({} = cheat, {:04X} = address, {} = other cheat). */
		static const char * const							m_pcCheatImportTitle;						/**< The title of the Import Cheats dialog and report. */
		static const char * const							m_pcCheatExportFolder;						/**< The message of the export-folder dialog. */
		static const char * const							m_pcCheatImportDone;							/**< The import report ({} = imported, {} = duplicates, {} = invalid). */
		static const char * const							m_pcCheatExportOverwrite;					/**< The question before replacing exported files ({} = files). */
		static const char * const							m_pcCheatExportDone;							/**< The export report ({} = cheats, {} = files). */
		static const char * const							m_pcFailedToOpenFile;						/**< The error for a file that could not be opened. */
		static const char * const							m_pcFailedToWriteFile;						/**< The error for a file that could not be written. */
	};

}
