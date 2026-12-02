#pragma once

#include "../LSNLSpiroNes.h"

#include <algorithm>

namespace lsn {

	struct LSN_UI_RECT {
		int														iX = 0;
		int														iY = 0;
		int														iW = 0;
		int														iH = 0;
	};

	class CPortableInputLayouts {
	public :
		struct LSN_INPUT_PAGE {
			LSN_UI_RECT											rGeneralGroup;
			LSN_UI_RECT											rConsoleLabel;
			LSN_UI_RECT											rConsoleCombo;
			LSN_UI_RECT											rSettingsGroup;
			LSN_UI_RECT											rPlayerLabel[4];
			LSN_UI_RECT											rPlayerCombo[4];
			LSN_UI_RECT											rPlayerButton[4];
			LSN_UI_RECT											rFourScore;
			LSN_UI_RECT											rExpansionLabel;
			LSN_UI_RECT											rExpansionCombo;
			LSN_UI_RECT											rExpansionButton;
			int													iW = 0;
			int													iH = 0;
		};

		struct LSN_BUTTON_GROUP {
			LSN_UI_RECT											rGroup;
			LSN_UI_RECT											rButtonLabel;
			LSN_UI_RECT											rButton;
			LSN_UI_RECT											rTurboLabel;
			LSN_UI_RECT											rTurbo;
			LSN_UI_RECT											rCombo;
			LSN_UI_RECT											rDeadLabel;
			LSN_UI_RECT											rDead;
		};

		struct LSN_STD_PAGE {
			LSN_UI_RECT											rDpadGroup;
			LSN_UI_RECT											rSsGroup;
			LSN_UI_RECT											rButtonsGroup;
			LSN_BUTTON_GROUP									bgButtons[8];
			LSN_UI_RECT											rDevicesGroup;
			LSN_UI_RECT											rDevicesList;
			LSN_UI_RECT											rQuickGroup;
			LSN_UI_RECT											rSetNormal;
			LSN_UI_RECT											rSetTurbo;
			LSN_UI_RECT											rClearAll;
			LSN_UI_RECT											rPresetGroup;
			LSN_UI_RECT											rPresetCombo;
			LSN_UI_RECT											rTurboGroup;
			LSN_UI_RECT											rTurboConfigure;
			LSN_UI_RECT											rTurboSpeedLabel;
			LSN_UI_RECT											rTurboSpeed;
			LSN_UI_RECT											rTurboHint;
			int													iW = 0;
			int													iH = 0;
		};

		struct LSN_TURBO_WINDOW {
			LSN_UI_RECT											rPresetsGroup;
			LSN_UI_RECT											rList;
			LSN_UI_RECT											rNew;
			LSN_UI_RECT											rDuplicate;
			LSN_UI_RECT											rDelete;
			LSN_UI_RECT											rPatternGroup;
			LSN_UI_RECT											rNameLabel;
			LSN_UI_RECT											rName;
			LSN_UI_RECT											rStatesLabel;
			LSN_UI_RECT											rStates;
			LSN_UI_RECT											rLengthLabel;
			LSN_UI_RECT											rLength;
			LSN_UI_RECT											rIndex[64];
			LSN_UI_RECT											rCheck[64];
			LSN_UI_RECT											rAllOff;
			LSN_UI_RECT											rAllOn;
			LSN_UI_RECT											rAlternate;
			LSN_UI_RECT											rPlaybackGroup;
			LSN_UI_RECT											rLoop;
			LSN_UI_RECT											rRestart;
			LSN_UI_RECT											rOnce;
			LSN_UI_RECT											rHold;
			LSN_UI_RECT											rFpsLabel;
			LSN_UI_RECT											rFps;
			LSN_UI_RECT											rGlobal;
			LSN_UI_RECT											rInfo;
			LSN_UI_RECT											rSave;
			LSN_UI_RECT											rClose;
			int													iW = 0;
			int													iH = 0;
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

		static constexpr int									LSN_M = 8;
		static constexpr int									LSN_TITLE = 22;
		static constexpr int									LSN_CTRL = 24;
		static constexpr int									LSN_ROW = 30;
		static constexpr int									LSN_LABEL = 16;
		static constexpr int									LSN_TRACK = 20;
		static constexpr int									LSN_SMALL_W = 180;
		static constexpr int									LSN_SMALL_LABEL = 52;
		static constexpr int									LSN_TAB_H = 28;
		static constexpr int									LSN_BUTTON_W = 90;
	};

}
