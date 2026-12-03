#pragma once

#include "../LSNLSpiroNes.h"

#include <algorithm>

namespace lsn {

	/**
	 * Struct LSN_UI_RECT
	 * \brief A rectangle in a layout (points from the top-left of the parent).
	 *
	 * Description: A rectangle in a layout (points from the top-left of the parent).
	 */
	struct LSN_UI_RECT {
		int														iX = 0;		/**< The left edge. */
		int														iY = 0;		/**< The top edge. */
		int														iW = 0;		/**< The width. */
		int														iH = 0;		/**< The height. */
	};

	/**
	 * Class CPortableInputLayouts
	 * \brief The layouts of the Input dialogs of the portable front ends.
	 *
	 * Description: The layouts of the Input dialogs of the portable front ends.
	 */
	class CPortableInputLayouts {
	public :
		/**
		 * Struct LSN_INPUT_PAGE
		 * \brief The layout of the main Input page.
		 *
		 * Description: The layout of the main Input page.
		 */
		struct LSN_INPUT_PAGE {
			LSN_UI_RECT											rGeneralGroup;		/**< The rectangle of the general group box. */
			LSN_UI_RECT											rConsoleLabel;		/**< The rectangle of the console label. */
			LSN_UI_RECT											rConsoleCombo;		/**< The rectangle of the console combo box. */
			LSN_UI_RECT											rSettingsGroup;		/**< The rectangle of the settings group box. */
			LSN_UI_RECT											rPlayerLabel[4];	/**< The rectangles of the player label controls. */
			LSN_UI_RECT											rPlayerCombo[4];	/**< The rectangles of the player combo box controls. */
			LSN_UI_RECT											rPlayerButton[4];	/**< The rectangles of the player button controls. */
			LSN_UI_RECT											rFourScore;			/**< The rectangle of the Four Score check box. */
			LSN_UI_RECT											rExpansionLabel;	/**< The rectangle of the expansion label. */
			LSN_UI_RECT											rExpansionCombo;	/**< The rectangle of the expansion combo box. */
			LSN_UI_RECT											rExpansionButton;	/**< The rectangle of the expansion button. */
			int													iW = 0;				/**< The width. */
			int													iH = 0;				/**< The height. */
		};

		/**
		 * Struct LSN_BUTTON_GROUP
		 * \brief The layout of one controller button (its group box, key button, turbo button, and dead-zone controls).
		 *
		 * Description: The layout of one controller button (its group box, key button, turbo button, and dead-zone controls).
		 */
		struct LSN_BUTTON_GROUP {
			LSN_UI_RECT											rGroup;			/**< The rectangle of the group box. */
			LSN_UI_RECT											rButtonLabel;	/**< The rectangle of the button's label. */
			LSN_UI_RECT											rButton;		/**< The rectangle of the button that listens for the input. */
			LSN_UI_RECT											rTurboLabel;	/**< The rectangle of the turbo label. */
			LSN_UI_RECT											rTurbo;			/**< The rectangle of the turbo button that listens for the input. */
			LSN_UI_RECT											rCombo;			/**< The rectangle of the turbo-pattern combo box. */
			LSN_UI_RECT											rDeadLabel;		/**< The rectangle of the dead-zone label. */
			LSN_UI_RECT											rDead;			/**< The rectangle of the dead-zone track bar. */
		};

		/**
		 * Struct LSN_STD_PAGE
		 * \brief The layout of a standard-controller configuration page.
		 *
		 * Description: The layout of a standard-controller configuration page.
		 */
		struct LSN_STD_PAGE {
			LSN_UI_RECT											rDpadGroup;			/**< The rectangle of the D-pad group box. */
			LSN_UI_RECT											rSsGroup;			/**< The rectangle of the Select/Start group box. */
			LSN_UI_RECT											rButtonsGroup;		/**< The rectangle of the A/B group box. */
			LSN_BUTTON_GROUP									bgButtons[8];		/**< The layouts of the 8 controller buttons. */
			LSN_UI_RECT											rDevicesGroup;		/**< The rectangle of the devices group box. */
			LSN_UI_RECT											rDevicesList;		/**< The rectangle of the list of connected devices. */
			LSN_UI_RECT											rQuickGroup;		/**< The rectangle of the Quick Setup group box. */
			LSN_UI_RECT											rSetNormal;			/**< The rectangle of the Set Normal button. */
			LSN_UI_RECT											rSetTurbo;			/**< The rectangle of the Set Turbo button. */
			LSN_UI_RECT											rClearAll;			/**< The rectangle of the Clear All button. */
			LSN_UI_RECT											rPresetGroup;		/**< The rectangle of the preset group box. */
			LSN_UI_RECT											rPresetCombo;		/**< The rectangle of the preset combo box. */
			LSN_UI_RECT											rTurboGroup;		/**< The rectangle of the turbo group box. */
			LSN_UI_RECT											rTurboConfigure;	/**< The rectangle of the turbo configure. */
			LSN_UI_RECT											rTurboSpeedLabel;	/**< The rectangle of the turbo speed label. */
			LSN_UI_RECT											rTurboSpeed;		/**< The rectangle of the turbo speed. */
			LSN_UI_RECT											rTurboHint;			/**< The rectangle of the turbo hint. */
			int													iW = 0;				/**< The width. */
			int													iH = 0;				/**< The height. */
		};

		/**
		 * Struct LSN_TURBO_WINDOW
		 * \brief The layout of the Turbo Configuration window.
		 *
		 * Description: The layout of the Turbo Configuration window.
		 */
		struct LSN_TURBO_WINDOW {
			LSN_UI_RECT											rPresetsGroup;		/**< The rectangle of the presets group box. */
			LSN_UI_RECT											rList;				/**< The rectangle of the list. */
			LSN_UI_RECT											rNew;				/**< The rectangle of the New button. */
			LSN_UI_RECT											rDuplicate;			/**< The rectangle of the Duplicate button. */
			LSN_UI_RECT											rDelete;			/**< The rectangle of the Delete button. */
			LSN_UI_RECT											rPatternGroup;		/**< The rectangle of the pattern group box. */
			LSN_UI_RECT											rNameLabel;			/**< The rectangle of the name label. */
			LSN_UI_RECT											rName;				/**< The rectangle of the name. */
			LSN_UI_RECT											rStatesLabel;		/**< The rectangle of the states label. */
			LSN_UI_RECT											rStates;			/**< The rectangle of the states. */
			LSN_UI_RECT											rLengthLabel;		/**< The rectangle of the pattern-length label. */
			LSN_UI_RECT											rLength;			/**< The rectangle of the pattern-length field. */
			LSN_UI_RECT											rIndex[64];			/**< The rectangles of the step numbers. */
			LSN_UI_RECT											rCheck[64];			/**< The rectangles of the step check boxes. */
			LSN_UI_RECT											rAllOff;			/**< The rectangle of the All Off button. */
			LSN_UI_RECT											rAllOn;				/**< The rectangle of the All On button. */
			LSN_UI_RECT											rAlternate;			/**< The rectangle of the Alternate button. */
			LSN_UI_RECT											rPlaybackGroup;		/**< The rectangle of the playback group box. */
			LSN_UI_RECT											rLoop;				/**< The rectangle of the Loop radio button. */
			LSN_UI_RECT											rRestart;			/**< The rectangle of the Restart radio button. */
			LSN_UI_RECT											rOnce;				/**< The rectangle of the Once radio button. */
			LSN_UI_RECT											rHold;				/**< The rectangle of the Hold radio button. */
			LSN_UI_RECT											rFpsLabel;			/**< The rectangle of the FPS label. */
			LSN_UI_RECT											rFps;				/**< The rectangle of the FPS. */
			LSN_UI_RECT											rGlobal;			/**< The rectangle of the Global check box. */
			LSN_UI_RECT											rInfo;				/**< The rectangle of the information text. */
			LSN_UI_RECT											rSave;				/**< The rectangle of the Save button. */
			LSN_UI_RECT											rClose;				/**< The rectangle of the Close button. */
			int													iW = 0;				/**< The width. */
			int													iH = 0;				/**< The height. */
		};

		/**
		 * Lays out the Input page (console type, players, expansion port, and their Configure buttons).
		 *
		 * \return Returns the rectangles of the page.
		 */
		static LSN_INPUT_PAGE									InputPage() {
			LSN_INPUT_PAGE ipRet;
			const int iW = 440;
			ipRet.rGeneralGroup = { LSN_M, LSN_M, iW - LSN_M * 2, LSN_TITLE + LSN_ROW + LSN_M };
			ipRet.rConsoleLabel = { LSN_M * 2, LSN_M + LSN_TITLE + 3, 110, LSN_LABEL };
			ipRet.rConsoleCombo = { LSN_M * 2 + 112, LSN_M + LSN_TITLE, iW - LSN_M * 4 - 112, LSN_CTRL };
			const int iSetY = ipRet.rGeneralGroup.iY + ipRet.rGeneralGroup.iH + LSN_M;
			int iY = iSetY + LSN_TITLE;
			auto aRow = [&]( LSN_UI_RECT &_rLabel, LSN_UI_RECT &_rCombo, LSN_UI_RECT &_rButton ) {
				_rLabel = { LSN_M * 2, iY + 3, 110, LSN_LABEL };
				_rCombo = { LSN_M * 2 + 112, iY, 190, LSN_CTRL };
				_rButton = { LSN_M * 2 + 112 + 196, iY, iW - LSN_M * 4 - 112 - 196, LSN_CTRL };
				iY += LSN_ROW;
			};
			aRow( ipRet.rPlayerLabel[0], ipRet.rPlayerCombo[0], ipRet.rPlayerButton[0] );
			aRow( ipRet.rPlayerLabel[1], ipRet.rPlayerCombo[1], ipRet.rPlayerButton[1] );
			ipRet.rFourScore = { LSN_M * 2 + 112, iY + 2, 220, LSN_LABEL };
			aRow( ipRet.rExpansionLabel, ipRet.rExpansionCombo, ipRet.rExpansionButton );
			aRow( ipRet.rPlayerLabel[2], ipRet.rPlayerCombo[2], ipRet.rPlayerButton[2] );
			aRow( ipRet.rPlayerLabel[3], ipRet.rPlayerCombo[3], ipRet.rPlayerButton[3] );
			ipRet.rSettingsGroup = { LSN_M, iSetY, iW - LSN_M * 2, iY - iSetY + LSN_M - (LSN_ROW - LSN_CTRL) };
			ipRet.iW = iW;
			ipRet.iH = ipRet.rSettingsGroup.iY + ipRet.rSettingsGroup.iH + LSN_M;
			return ipRet;
		}

		/**
		 * Lays out a standard-controller configuration page (the button and turbo mappings, presets, and turbo patterns).
		 *
		 * \return Returns the rectangles of the page.
		 */
		static LSN_STD_PAGE										StdPage() {
			LSN_STD_PAGE spRet;
			const int iSmallW = 170;
			const int iGroupW = LSN_M + iSmallW + LSN_M;
			const int iGroupH = LSN_TITLE + LSN_CTRL * 3 + LSN_TRACK + 3 * 3 + LSN_M;
			auto aButton = [&]( LSN_BUTTON_GROUP &_bgGroup, int _iX, int _iY ) {
				_bgGroup.rGroup = { _iX, _iY, iGroupW, iGroupH };
				int iY = _iY + LSN_TITLE;
				_bgGroup.rButtonLabel = { _iX + LSN_M, iY + 4, LSN_SMALL_LABEL, LSN_LABEL };
				_bgGroup.rButton = { _iX + LSN_M + LSN_SMALL_LABEL, iY, iSmallW - LSN_SMALL_LABEL, LSN_CTRL };
				iY += LSN_CTRL + 3;
				_bgGroup.rTurboLabel = { _iX + LSN_M, iY + 4, LSN_SMALL_LABEL, LSN_LABEL };
				_bgGroup.rTurbo = { _iX + LSN_M + LSN_SMALL_LABEL, iY, iSmallW - LSN_SMALL_LABEL, LSN_CTRL };
				iY += LSN_CTRL + 3;
				_bgGroup.rCombo = { _iX + LSN_M, iY, iSmallW, LSN_CTRL };
				iY += LSN_CTRL + 3;
				_bgGroup.rDeadLabel = { _iX + LSN_M, iY + 2, LSN_SMALL_LABEL, LSN_LABEL };
				_bgGroup.rDead = { _iX + LSN_M + LSN_SMALL_LABEL, iY, iSmallW - LSN_SMALL_LABEL, LSN_TRACK };
			};
			const int iCrossGap = 64;
			const int iDpadInnerW = iGroupW * 2 + 40;
			const int iDpadX = LSN_M, iDpadY = LSN_M;
			spRet.rDpadGroup = { iDpadX, iDpadY, iDpadInnerW + LSN_M * 2, LSN_TITLE + iGroupH * 3 + iCrossGap * 2 + LSN_M };
			const int iDpadInner = iDpadX + LSN_M;
			const int iDpadBottom = spRet.rDpadGroup.iY + spRet.rDpadGroup.iH;
			aButton( spRet.bgButtons[0], iDpadInner + (iDpadInnerW - iGroupW) / 2, iDpadY + LSN_TITLE );
			aButton( spRet.bgButtons[1], iDpadInner, iDpadY + LSN_TITLE + iGroupH + iCrossGap );
			aButton( spRet.bgButtons[2], iDpadInner + iDpadInnerW - iGroupW, iDpadY + LSN_TITLE + iGroupH + iCrossGap );
			aButton( spRet.bgButtons[3], iDpadInner + (iDpadInnerW - iGroupW) / 2, iDpadY + LSN_TITLE + (iGroupH + iCrossGap) * 2 );

			const int iPairW = LSN_M + iGroupW + LSN_M + iGroupW + LSN_M;
			const int iPairH = LSN_TITLE + iGroupH + LSN_M;
			const int iSsX = spRet.rDpadGroup.iX + spRet.rDpadGroup.iW + LSN_M;
			spRet.rSsGroup = { iSsX, iDpadBottom - iPairH, iPairW, iPairH };
			aButton( spRet.bgButtons[4], iSsX + LSN_M, spRet.rSsGroup.iY + LSN_TITLE );
			aButton( spRet.bgButtons[5], iSsX + LSN_M * 2 + iGroupW, spRet.rSsGroup.iY + LSN_TITLE );
			spRet.rDevicesGroup = { iSsX, iDpadY, iPairW, spRet.rSsGroup.iY - LSN_M - iDpadY };
			spRet.rDevicesList = { iSsX + LSN_M, iDpadY + LSN_TITLE, iPairW - LSN_M * 2, spRet.rDevicesGroup.iH - LSN_TITLE - LSN_M };

			const int iButX = iSsX + iPairW + LSN_M;
			spRet.rButtonsGroup = { iButX, iDpadY + spRet.rDpadGroup.iH / 2 - iPairH / 2, iPairW, iPairH };
			aButton( spRet.bgButtons[6], iButX + LSN_M, spRet.rButtonsGroup.iY + LSN_TITLE );
			aButton( spRet.bgButtons[7], iButX + LSN_M * 2 + iGroupW, spRet.rButtonsGroup.iY + LSN_TITLE );

			const int iInnerW = iPairW - LSN_M * 2;
			spRet.rQuickGroup = { iButX, iDpadY, iPairW, spRet.rButtonsGroup.iY - LSN_M - iDpadY };
			spRet.rSetNormal = { iButX + LSN_M, iDpadY + LSN_TITLE, iInnerW, LSN_CTRL };
			spRet.rSetTurbo = { iButX + LSN_M, spRet.rSetNormal.iY + LSN_CTRL + LSN_M, iInnerW, LSN_CTRL };
			spRet.rClearAll = { iButX + LSN_M, spRet.rQuickGroup.iY + spRet.rQuickGroup.iH - LSN_M - LSN_CTRL, iInnerW, LSN_CTRL };

			spRet.rPresetGroup = { iButX, spRet.rButtonsGroup.iY + spRet.rButtonsGroup.iH + LSN_M, iPairW, LSN_TITLE + LSN_CTRL + LSN_M };
			spRet.rPresetCombo = { iButX + LSN_M, spRet.rPresetGroup.iY + LSN_TITLE, iInnerW, LSN_CTRL };

			const int iTurboY = spRet.rPresetGroup.iY + spRet.rPresetGroup.iH + LSN_M;
			spRet.rTurboGroup = { iButX, iTurboY, iPairW, iDpadBottom - iTurboY };
			const int iTurboGap = std::max( 3, (spRet.rTurboGroup.iH - LSN_TITLE - LSN_M - LSN_CTRL * 2 - LSN_LABEL * 2) / 2 );
			spRet.rTurboConfigure = { iButX + LSN_M, iTurboY + LSN_TITLE, iInnerW, LSN_CTRL };
			const int iSpeedY = spRet.rTurboConfigure.iY + LSN_CTRL + iTurboGap;
			spRet.rTurboSpeedLabel = { iButX + LSN_M, iSpeedY + 4, iInnerW - LSN_M - 60, LSN_LABEL };
			spRet.rTurboSpeed = { iButX + iPairW - LSN_M - 60, iSpeedY, 60, LSN_CTRL };
			spRet.rTurboHint = { iButX + LSN_M, iSpeedY + LSN_CTRL + iTurboGap, iInnerW, LSN_LABEL * 2 + 2 };

			spRet.iW = iButX + iPairW + LSN_M;
			spRet.iH = iDpadBottom + LSN_M;
			return spRet;
		}

		/**
		 * Lays out the Turbo Patterns window.
		 *
		 * \return Returns the rectangles of the window.
		 */
		static LSN_TURBO_WINDOW									TurboWindow() {
			LSN_TURBO_WINDOW twRet;
			const int iColW = 20;
			const int iPatternW = LSN_M * 2 + iColW * 32;
			const int iListW = 330;
			twRet.rPresetsGroup = { LSN_M, LSN_M, iListW, 0 };
			const int iPatX = LSN_M + iListW + LSN_M;
			int iY = LSN_M + LSN_TITLE;
			twRet.rNameLabel = { iPatX + LSN_M, iY + 4, 70, LSN_LABEL };
			twRet.rName = { iPatX + LSN_M + 72, iY, 300, LSN_CTRL };
			iY += LSN_ROW;
			twRet.rStatesLabel = { iPatX + LSN_M, iY + 4, 70, LSN_LABEL };
			twRet.rStates = { iPatX + LSN_M + 72, iY, iPatternW - LSN_M * 2 - 72, LSN_CTRL };
			iY += LSN_ROW;
			twRet.rLengthLabel = { iPatX + LSN_M, iY + 4, 70, LSN_LABEL };
			twRet.rLength = { iPatX + LSN_M + 72, iY, 60, LSN_CTRL };
			iY += LSN_ROW + 4;
			for ( int I = 0; I < 64; ++I ) {
				const int iRow = I / 32, iCol = I % 32;
				const int iRowY = iY + iRow * (LSN_LABEL + 20 + 6);
				twRet.rIndex[I] = { iPatX + LSN_M + iCol * iColW, iRowY, iColW, LSN_LABEL };
				twRet.rCheck[I] = { iPatX + LSN_M + iCol * iColW + (iColW - 16) / 2, iRowY + LSN_LABEL + 2, 16, 18 };
			}
			iY += (LSN_LABEL + 20 + 6) * 2 + 4;
			const int iBtnW = (iPatternW - LSN_M * 4) / 3;
			twRet.rAllOff = { iPatX + LSN_M, iY, iBtnW, LSN_CTRL };
			twRet.rAllOn = { iPatX + LSN_M * 2 + iBtnW, iY, iBtnW, LSN_CTRL };
			twRet.rAlternate = { iPatX + LSN_M * 3 + iBtnW * 2, iY, iPatternW - LSN_M * 4 - iBtnW * 2, LSN_CTRL };
			iY += LSN_CTRL + LSN_M;
			twRet.rPatternGroup = { iPatX, LSN_M, iPatternW, iY - LSN_M };

			const int iPlayY = iY + LSN_M;
			iY = iPlayY + LSN_TITLE;
			twRet.rLoop = { iPatX + LSN_M, iY, 300, LSN_LABEL + 2 };
			twRet.rFpsLabel = { iPatX + 340, iY + 2, 130, LSN_LABEL };
			twRet.rFps = { iPatX + 340 + 132, iY - 2, 60, LSN_CTRL };
			iY += LSN_LABEL + 8;
			twRet.rRestart = { iPatX + LSN_M + 22, iY, 310, LSN_LABEL + 2 };
			twRet.rGlobal = { iPatX + 340, iY + 4, iPatternW - 340 - LSN_M, LSN_LABEL + 2 };
			iY += LSN_LABEL + 8;
			twRet.rOnce = { iPatX + LSN_M, iY, 300, LSN_LABEL + 2 };
			iY += LSN_LABEL + 8;
			twRet.rHold = { iPatX + LSN_M + 22, iY, 310, LSN_LABEL + 2 };
			iY += LSN_LABEL + 10;
			twRet.rInfo = { iPatX + LSN_M, iY, iPatternW - LSN_M * 2, LSN_LABEL };
			iY += LSN_LABEL + LSN_M;
			twRet.rPlaybackGroup = { iPatX, iPlayY, iPatternW, iY - iPlayY };

			const int iBottom = iY;
			twRet.rPresetsGroup.iH = iBottom - LSN_M;
			twRet.rNew = { LSN_M * 2, iBottom - LSN_M - LSN_CTRL, (iListW - LSN_M * 4) / 3, LSN_CTRL };
			twRet.rDuplicate = { LSN_M * 3 + twRet.rNew.iW, twRet.rNew.iY, twRet.rNew.iW, LSN_CTRL };
			twRet.rDelete = { LSN_M * 4 + twRet.rNew.iW * 2, twRet.rNew.iY, iListW - LSN_M * 4 - twRet.rNew.iW * 2, LSN_CTRL };
			twRet.rList = { LSN_M * 2, LSN_M + LSN_TITLE, iListW - LSN_M * 2, twRet.rNew.iY - LSN_M - (LSN_M + LSN_TITLE) };

			twRet.iW = iPatX + iPatternW + LSN_M;
			twRet.rClose = { twRet.iW - LSN_M - 90, iBottom + LSN_M, 90, LSN_CTRL };
			twRet.rSave = { twRet.rClose.iX - LSN_M - 90, iBottom + LSN_M, 90, LSN_CTRL };
			twRet.iH = iBottom + LSN_M + LSN_CTRL + LSN_M;
			return twRet;
		}

		static constexpr int									LSN_M = 8;				/**< The margin between controls. */
		static constexpr int									LSN_TITLE = 22;			/**< The height of the title of a group box. */
		static constexpr int									LSN_CTRL = 24;			/**< The height of a control. */
		static constexpr int									LSN_ROW = 30;			/**< The distance from one row of controls to the next. */
		static constexpr int									LSN_LABEL = 16;			/**< The height of a label. */
		static constexpr int									LSN_TRACK = 20;			/**< The height of a track bar. */
		static constexpr int									LSN_SMALL_W = 180;		/**< The width of the small dialogs. */
		static constexpr int									LSN_SMALL_LABEL = 52;	/**< The width of the labels in the small dialogs. */
		static constexpr int									LSN_TAB_H = 28;			/**< The height of the tabs of a tab view. */
		static constexpr int									LSN_BUTTON_W = 90;		/**< The width of a button. */
	};

}
