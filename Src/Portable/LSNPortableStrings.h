#pragma once

#include "../Filters/LSNFilterBase.h"

namespace lsn {

	class CPortableStrings {
	public :
		struct LSN_SIZE_ITEM {
			double											dScale;
			const char *									pcText;
		};

		struct LSN_FILTER_ITEM {
			CFilterBase::LSN_FILTERS						fFilter;
			const char *									pcText;
			bool											bSeparatorBefore;
		};

		struct LSN_REGION_ITEM {
			LSN_PPU_METRICS									pmRegion;
			const char *									pcText;
		};

		struct LSN_CHOICE_ITEM {
			uint32_t										ui32Value;
			const char *									pcText;
		};

		enum LSN_KEY_WORDS {
			LSN_KW_RETURN,
			LSN_KW_ENTER,
			LSN_KW_TAB,
			LSN_KW_SPACE,
			LSN_KW_DELETE,
			LSN_KW_FORWARD_DELETE,
			LSN_KW_ESC,
			LSN_KW_LEFT_COMMAND,
			LSN_KW_RIGHT_COMMAND,
			LSN_KW_LEFT_SHIFT,
			LSN_KW_RIGHT_SHIFT,
			LSN_KW_LEFT_OPTION,
			LSN_KW_RIGHT_OPTION,
			LSN_KW_LEFT_CONTROL,
			LSN_KW_RIGHT_CONTROL,
			LSN_KW_LEFT_ALT,
			LSN_KW_RIGHT_ALT,
			LSN_KW_CAPS_LOCK,
			LSN_KW_FN,
			LSN_KW_KEYPAD,
			LSN_KW_CLEAR,
			LSN_KW_HELP,
			LSN_KW_HOME,
			LSN_KW_END,
			LSN_KW_PAGE_UP,
			LSN_KW_PAGE_DOWN,
			LSN_KW_LEFT_ARROW,
			LSN_KW_RIGHT_ARROW,
			LSN_KW_UP_ARROW,
			LSN_KW_DOWN_ARROW,
			LSN_KW_INSERT,
			LSN_KW_PAUSE,
			LSN_KW_PRINT_SCREEN,
			LSN_KW_SCROLL_LOCK,
			LSN_KW_NUM_LOCK,
			LSN_KW_MENU,
			LSN_KW_LEFT_SUPER,
			LSN_KW_RIGHT_SUPER,
			LSN_KW_TOTAL,
		};

		static const LSN_SIZE_ITEM							m_siSizes[15];
		static const LSN_FILTER_ITEM						m_fiFilters[12];
#ifdef LSN_VULKAN1
		static const LSN_FILTER_ITEM						m_fiVulkanFilters[15];
#endif
		static const LSN_REGION_ITEM						m_riRegions[7];
		static const LSN_CHOICE_ITEM						m_ciExpansions[17];
		static const char * const							m_pcPlayers[4];
		static const char * const							m_pcConfigTabs[8];
		static const char * const							m_pcButtonNames[8];
		static const char * const							m_pcPresetNames[5];
		static const char * const							m_pcKeyWords[LSN_KW_TOTAL];
#ifdef LSN_VULKAN1
		static const char * const							m_pcVulkan;
#endif
		static const char * const							m_pcGame;
		static const char * const							m_pcPause;
		static const char * const							m_pcUnpause;
		static const char * const							m_pcReset;
		static const char * const							m_pcPowerCycle;
		static const char * const							m_pcReloadRom;
		static const char * const							m_pcPowerOff;
		static const char * const							m_pcRegion;
		static const char * const							m_pcInput;
		static const char * const							m_pcCancel;
		static const char * const							m_pcError;
		static const char * const							m_pcYes;
		static const char * const							m_pcNo;
		static const char * const							m_pcInputDialog;
		static const char * const							m_pcGlobalSettings;
		static const char * const							m_pcPerGameSettings;
		static const char * const							m_pcGeneral;
		static const char * const							m_pcConsoleType;
		static const char * const							m_pcSettings;
		static const char * const							m_pcConfigure;
		static const char * const							m_pcExpansionPort;
		static const char * const							m_pcUseFourScore;
		static const char * const							m_pcNes;
		static const char * const							m_pcFamicom;
		static const char * const							m_pcNone;
		static const char * const							m_pcStandardController;
		static const char * const							m_pcDirectionalPad;
		static const char * const							m_pcSelectStart;
		static const char * const							m_pcButtons;
		static const char * const							m_pcButtonLabel;
		static const char * const							m_pcTurboLabel;
		static const char * const							m_pcDeadLabel;
		static const char * const							m_pcInputDevices;
		static const char * const							m_pcDeviceName;
		static const char * const							m_pcDeviceType;
		static const char * const							m_pcStatus;
		static const char * const							m_pcUsbController;
		static const char * const							m_pcKeyboard;
		static const char * const							m_pcConnected;
		static const char * const							m_pcDisconnected;
		static const char * const							m_pcQuickSet;
		static const char * const							m_pcClearAll;
		static const char * const							m_pcSetNormalButtons;
		static const char * const							m_pcSetTurboButtons;
		static const char * const							m_pcPresets;
		static const char * const							m_pcCustom;
		static const char * const							m_pcListening;
		static const char * const							m_pcTurboGroup;
		static const char * const							m_pcTurboConfigure;
		static const char * const							m_pcTurboSpeed;
		static const char * const							m_pcTurboSpeedHint;
		static const char * const							m_pcTurboStandard;
		static const char * const							m_pcTtTurboConfigure;
		static const char * const							m_pcTtTurboSpeed;
		static const char * const							m_pcTcTitle;
		static const char * const							m_pcTcPresets;
		static const char * const							m_pcTcNew;
		static const char * const							m_pcTcDuplicate;
		static const char * const							m_pcTcDelete;
		static const char * const							m_pcTcPattern;
		static const char * const							m_pcTcName;
		static const char * const							m_pcTcStates;
		static const char * const							m_pcTcLength;
		static const char * const							m_pcTcPlayback;
		static const char * const							m_pcTcLoop;
		static const char * const							m_pcTcOnce;
		static const char * const							m_pcTcRestart;
		static const char * const							m_pcTcHold;
		static const char * const							m_pcTcFps;
		static const char * const							m_pcTcGlobal;
		static const char * const							m_pcTcSave;
		static const char * const							m_pcTcClose;
		static const char * const							m_pcTcAllOff;
		static const char * const							m_pcTcAllOn;
		static const char * const							m_pcTcAlternate;
		static const char * const							m_pcTcInfo;
		static const char * const							m_pcTcInfoGlobal;
		static const char * const							m_pcTcNewName;
		static const char * const							m_pcTcCopyName;
		static const char * const							m_pcTcCopyNameN;
		static const char * const							m_pcTcErrName;
		static const char * const							m_pcTcErrNameTaken;
		static const char * const							m_pcTcErrStates;
		static const char * const							m_pcTcErrLength;
		static const char * const							m_pcTcErrFps;
		static const char * const							m_pcTcErrSave;
		static const char * const							m_pcTcErrDelete;
		static const char * const							m_pcTcConfirmDelete;
		static const char * const							m_pcTcUnsaved;
		static const char * const							m_pcTtTcPresets;
		static const char * const							m_pcTtTcNew;
		static const char * const							m_pcTtTcDuplicate;
		static const char * const							m_pcTtTcDelete;
		static const char * const							m_pcTtTcName;
		static const char * const							m_pcTtTcStates;
		static const char * const							m_pcTtTcLength;
		static const char * const							m_pcTtTcCheck;
		static const char * const							m_pcTtTcLoop;
		static const char * const							m_pcTtTcOnce;
		static const char * const							m_pcTtTcRestart;
		static const char * const							m_pcTtTcHold;
		static const char * const							m_pcTtTcFps;
		static const char * const							m_pcTtTcGlobal;
		static const char * const							m_pcTtTcSave;
		static const char * const							m_pcTtTcClose;
		static const char * const							m_pcTtTcAllOff;
		static const char * const							m_pcTtTcAllOn;
		static const char * const							m_pcTtTcAlternate;
		static const char * const							m_pcFile;
		static const char * const							m_pcOpenRom;
		static const char * const							m_pcOpenRecent;
		static const char * const							m_pcClearRecent;
		static const char * const							m_pcOptions;
		static const char * const							m_pcVideoSize;
		static const char * const							m_pcFullScreen;
		static const char * const							m_pcVideoFilter;
		static const char * const							m_pcHelp;
		static const char * const							m_pcAboutMenu;
		static const char * const							m_pcQuit;
		static const char * const							m_pcAboutBeesNes;
		static const char * const							m_pcAboutTitle;
		static const char * const							m_pcAboutDesc;
		static const char * const							m_pcAboutCreator;
		static const char * const							m_pcAboutCopyright;
		static const char * const							m_pcAboutCredits;
		static const char * const							m_pcAboutIcons8;
		static const char * const							m_pcOk;
		static const char * const							m_pcGitHubUrl;
		static const char * const							m_pcIcons8Url;
		static const char * const							m_pcAboutCreditsText;
		static const char * const							m_pcBeesNes;
		static const char * const							m_pcOpen;
		static const char * const							m_pcSelectRom;
		static const char * const							m_pcNesRoms;
		static const char * const							m_pcUnableToLoadRom;
		static const char * const							m_pcZipMultipleRoms;
		static const char * const							m_pcZipSelectOne;
		static const char * const							m_pcZipNoRoms;
		static const char * const							m_pcZipCantOpen;
		static const char * const							m_pcZipCantExtract;
		static const char * const							m_pcRomCantOpen;
		static const char * const							m_pcRomInvalid;
		static const char * const							m_pcSystemCreateFailed;
		static const char * const							m_pcSystemLoadFailed;
		static const char * const							m_pcKeyN;
		static const char * const							m_pcAudio;
		static const char * const							m_pcAudioOptions;
		static const char * const							m_pcVideo;
		static const char * const							m_pcVideoOptions;
		static const char * const							m_pcVoHost;
		static const char * const							m_pcVoGlobal;
		static const char * const							m_pcVoPerGame;
		static const char * const							m_pcVoRegionalPreset;
		static const char * const							m_pcVoRestoreDefaults;
		static const char * const							m_pcVoPalTypes;
		static const char * const							m_pcVoTtRegionalPreset;
		static const char * const							m_pcVoTtRestoreDefaults;
		static const char * const							m_pcVoTtRestoreHostDefaults;
		static const char * const							m_pcVoTtRestoreConvDefaults;
		static const char * const							m_pcAoGlobal;
		static const char * const							m_pcAoPerGame;
		static const char * const							m_pcAoStreamToFile;
		static const char * const							m_pcAoGeneral;
		static const char * const							m_pcAoDevice;
		static const char * const							m_pcAoEnabled;
		static const char * const							m_pcAoFormat;
		static const char * const							m_pcAoDither;
		static const char * const							m_pcAoVolume;
		static const char * const							m_pcAoBgVol;
		static const char * const							m_pcAoCharacteristics;
		static const char * const							m_pcAoPreset;
		static const char * const							m_pcAoCustom;
		static const char * const							m_pcAoLpf;
		static const char * const							m_pcAoHpf1;
		static const char * const							m_pcAoHpf2;
		static const char * const							m_pcAoHpf3;
		static const char * const							m_pcAoP1Volume;
		static const char * const							m_pcAoP2Volume;
		static const char * const							m_pcAoTriVolume;
		static const char * const							m_pcAoNoiseVolume;
		static const char * const							m_pcAoDmcVolume;
		static const char * const							m_pcAoInvert;
		static const char * const							m_pcAoNoiseHum;
		static const char * const							m_pcAoRp2A03;
		static const char * const							m_pcAoRaw;
		static const char * const							m_pcAoCaptureOutput;
		static const char * const							m_pcAoPath;
		static const char * const							m_pcAoBrowse;
		static const char * const							m_pcAoHz;
		static const char * const							m_pcAoBits;
		static const char * const							m_pcAoDecided;
		static const char * const							m_pcAoStartCondition;
		static const char * const							m_pcAoEndCondition;
		static const char * const							m_pcAoStartSample;
		static const char * const							m_pcAoEndSample;
		static const char * const							m_pcAoNone;
		static const char * const							m_pcAoNonSilent;
		static const char * const							m_pcAoDuration;
		static const char * const							m_pcAoSilenceFor;
		static const char * const							m_pcAoWavFiles;
		static const char * const							m_pcAoMetadata;
		static const char * const							m_pcAoMetaAll;
		static const char * const							m_pcAoMetaNone;
		static const char * const							m_pcAoMetaPulse1;
		static const char * const							m_pcAoMetaPulse2;
		static const char * const							m_pcAoMetaTriangle;
		static const char * const							m_pcAoMetaNoise;
		static const char * const							m_pcAoMetaDmc;
		static const char * const							m_pcAoMetaStatus;
		static const char * const							m_pcAoMetaFrame;
		static const char * const							m_pcAoCaptureAll;
		static const char * const							m_pcAoErrPath;
		static const char * const							m_pcAoErrSamePaths;
		static const char * const							m_pcAoErrStart;
		static const char * const							m_pcAoErrEnd;
		static const char * const							m_pcAoErrDuration;
		static const char * const							m_pcAoErrStopSample;
		static const char * const							m_pcWavPcm;
		static const char * const							m_pcWavFloat;
		static const char * const							m_pcAudacityMeta;
		static const char * const							m_pcTools;
		static const char * const							m_pcPatchMenu;
		static const char * const							m_pcPatchTitle;
		static const char * const							m_pcPatchFile;
		static const char * const							m_pcPatchRomToPatch;
		static const char * const							m_pcPatchPatchFiles;
		static const char * const							m_pcPatchBrowse;
		static const char * const							m_pcPatchQuickPatch;
		static const char * const							m_pcPatchSrcInfo;
		static const char * const							m_pcPatchPatch;
		static const char * const							m_pcPatchDetails;
		static const char * const							m_pcPatchIsCompatible;
		static const char * const							m_pcPatchLikelyCompatible;
		static const char * const							m_pcPatchCompatUnknown;
		static const char * const							m_pcPatchNotCompatible;
		static const char * const							m_pcPatchRevealCompatible;
		static const char * const							m_pcPatchSelectCompatible;
		static const char * const							m_pcPatchRevealBps;
		static const char * const							m_pcPatchExpandSelected;
		static const char * const							m_pcPatchExpandAll;
		static const char * const							m_pcPatchCollapseSelected;
		static const char * const							m_pcPatchCollapseAll;
		static const char * const							m_pcPatchWarnIncompatible1;
		static const char * const							m_pcPatchWarnIncompatibleX;
		static const char * const							m_pcPatchWarnTitle;
		static const char * const							m_pcPatchUnableToCreate;
		static const char * const							m_pcPatchUnableToWrite;
		static const char * const							m_pcPatchOutOfMemory;
		static const char * const							m_pcOutOfMemory;
		static const char * const							m_pcInvalidFileFormat;
		static const char * const							m_pcOutputFolder;
		static const char * const							m_pcPatchFullCrc;
		static const char * const							m_pcPatchRomCrc;
		static const char * const							m_pcPatchHeaderlessCrc;
		static const char * const							m_pcPatchMd5;
		static const char * const							m_pcPatchHeaderlessMd5;
		static const char * const							m_pcPatchPgmSize;
		static const char * const							m_pcPatchChrSize;
		static const char * const							m_pcPatchSizeFormat;
		static const char * const							m_pcPatchMirroring;
		static const char * const							m_pcPatchVertical;
		static const char * const							m_pcPatchHorizontal;
		static const char * const							m_pcPatch4Screens;
		static const char * const							m_pcPatchScreenA;
		static const char * const							m_pcPatchScreenB;
		static const char * const							m_pcPatchSourceCrc;
		static const char * const							m_pcPatchRomFiles;
		static const char * const							m_pcPatchPatchFileTypes;
		static const char * const							m_pcPatchNesFiles;
	};

}
