#pragma once

#include "LSNPortableInputLayouts.h"

namespace lsn {

	class CPortablePatchLayout {
	public :
		static constexpr int									LSN_INFO_LINES = 8;
		static constexpr int									LSN_M = CPortableInputLayouts::LSN_M;
		static constexpr int									LSN_TITLE = CPortableInputLayouts::LSN_TITLE;
		static constexpr int									LSN_CTRL = CPortableInputLayouts::LSN_CTRL;
		static constexpr int									LSN_ROW = CPortableInputLayouts::LSN_ROW;
		static constexpr int									LSN_LABEL = CPortableInputLayouts::LSN_LABEL;
		static constexpr int									LSN_BUTTON_W = 110;
		static constexpr int									LSN_LABEL_W = 110;
		static constexpr int									LSN_INFO_NAME_W = 160;
		static constexpr int									LSN_TREE_H = 270;
		static constexpr int									LSN_DETAILS_H = 170;
		static constexpr int									LSN_W = 820;

		struct LSN_PATCH_WINDOW {
			LSN_UI_RECT											rFileGroup;
			LSN_UI_RECT											rRomLabel;
			LSN_UI_RECT											rRom;
			LSN_UI_RECT											rRomBrowse;
			LSN_UI_RECT											rPatchLabel;
			LSN_UI_RECT											rTree;
			LSN_UI_RECT											rPatchBrowse;
			LSN_UI_RECT											rQuick;
			LSN_UI_RECT											rInfoGroup;
			LSN_UI_RECT											rInfoName[LSN_INFO_LINES];
			LSN_UI_RECT											rInfoValue[LSN_INFO_LINES];
			LSN_UI_RECT											rDetails;
			int													iW = 0;
			int													iH = 0;
		};

		/**
		 * Lays out the Patch window.
		 *
		 * \return Returns the rectangles of the window.
		 */
		static LSN_PATCH_WINDOW									PatchWindow() {
			LSN_PATCH_WINDOW pwRet;
			pwRet.iW = LSN_W;
			const int iGroupW = LSN_W - LSN_M * 2;
			const int iInX = LSN_M * 2;
			const int iCtrlX = iInX + LSN_LABEL_W;
			const int iBtnX = LSN_W - LSN_M * 2 - LSN_BUTTON_W;
			const int iCtrlW = iBtnX - LSN_M - iCtrlX;
			int iY = LSN_M + LSN_TITLE;
			pwRet.rRomLabel = { iInX, iY + (LSN_CTRL - LSN_LABEL) / 2, LSN_LABEL_W - 4, LSN_LABEL };
			pwRet.rRom = { iCtrlX, iY, iCtrlW, LSN_CTRL };
			pwRet.rRomBrowse = { iBtnX, iY, LSN_BUTTON_W, LSN_CTRL };
			iY += LSN_ROW;
			pwRet.rPatchLabel = { iInX, iY + (LSN_CTRL - LSN_LABEL) / 2, LSN_LABEL_W - 4, LSN_LABEL };
			pwRet.rTree = { iCtrlX, iY, iCtrlW, LSN_TREE_H };
			pwRet.rPatchBrowse = { iBtnX, iY, LSN_BUTTON_W, LSN_CTRL };
			pwRet.rQuick = { iBtnX, iY + LSN_TREE_H - LSN_CTRL, LSN_BUTTON_W, LSN_CTRL };
			iY += LSN_TREE_H + LSN_M;
			pwRet.rFileGroup = { LSN_M, LSN_M, iGroupW, iY - LSN_M };

			const int iInfoY = iY + LSN_M;
			iY = iInfoY + LSN_TITLE;
			for ( int I = 0; I < LSN_INFO_LINES; ++I ) {
				pwRet.rInfoName[I] = { iInX, iY, LSN_INFO_NAME_W, LSN_LABEL + 2 };
				pwRet.rInfoValue[I] = { iInX + LSN_INFO_NAME_W, iY, iGroupW - LSN_M * 2 - LSN_INFO_NAME_W, LSN_LABEL + 2 };
				iY += LSN_LABEL + 4;
			}
			iY += LSN_M;
			pwRet.rInfoGroup = { LSN_M, iInfoY, iGroupW, iY - iInfoY };
			iY += LSN_M;
			pwRet.rDetails = { LSN_M, iY, iGroupW, LSN_DETAILS_H };
			iY += LSN_DETAILS_H + LSN_M;
			pwRet.iH = iY;
			return pwRet;
		}
	};

}
