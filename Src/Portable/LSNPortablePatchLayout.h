#pragma once

#include "LSNPortableInputLayouts.h"

namespace lsn {

	/**
	 * Class CPortablePatchLayout
	 * \brief The layout of the Patch window of the portable front ends.
	 *
	 * Description: The layout of the Patch window of the portable front ends.
	 */
	class CPortablePatchLayout {
	public :
		static constexpr int									LSN_INFO_LINES = 8;								/**< The number of lines of ROM information. */
		static constexpr int									LSN_M = CPortableInputLayouts::LSN_M;			/**< The margin between controls. */
		static constexpr int									LSN_TITLE = CPortableInputLayouts::LSN_TITLE;	/**< The height of the title of a group box. */
		static constexpr int									LSN_CTRL = CPortableInputLayouts::LSN_CTRL;		/**< The height of a control. */
		static constexpr int									LSN_ROW = CPortableInputLayouts::LSN_ROW;		/**< The distance from one row of controls to the next. */
		static constexpr int									LSN_LABEL = CPortableInputLayouts::LSN_LABEL;	/**< The height of a label. */
		static constexpr int									LSN_BUTTON_W = 110;								/**< The width of the buttons. */
		static constexpr int									LSN_LABEL_W = 110;								/**< The width of the labels. */
		static constexpr int									LSN_INFO_NAME_W = 160;							/**< The width of the names of the ROM information. */
		static constexpr int									LSN_TREE_H = 270;								/**< The height of the tree of patches. */
		static constexpr int									LSN_DETAILS_H = 170;							/**< The height of the details. */
		static constexpr int									LSN_W = 820;									/**< The width of the window. */

		/**
		 * Struct LSN_PATCH_WINDOW
		 * \brief The layout of the Patch window.
		 *
		 * Description: The layout of the Patch window.
		 */
		struct LSN_PATCH_WINDOW {
			LSN_UI_RECT											rFileGroup;										/**< The rectangle of the file group box. */
			LSN_UI_RECT											rRomLabel;										/**< The rectangle of the ROM label. */
			LSN_UI_RECT											rRom;											/**< The rectangle of the ROM path field. */
			LSN_UI_RECT											rRomBrowse;										/**< The rectangle of the ROM Browse button. */
			LSN_UI_RECT											rPatchLabel;									/**< The rectangle of the patch label. */
			LSN_UI_RECT											rTree;											/**< The rectangle of the tree of patches. */
			LSN_UI_RECT											rPatchBrowse;									/**< The rectangle of the patch Browse button. */
			LSN_UI_RECT											rQuick;											/**< The rectangle of the Quick Patch button. */
			LSN_UI_RECT											rInfoGroup;										/**< The rectangle of the info group box. */
			LSN_UI_RECT											rInfoName[LSN_INFO_LINES];						/**< The rectangles of the names of the ROM information. */
			LSN_UI_RECT											rInfoValue[LSN_INFO_LINES];						/**< The rectangles of the values of the ROM information. */
			LSN_UI_RECT											rDetails;										/**< The rectangle of the details. */
			int													iW = 0;											/**< The width. */
			int													iH = 0;											/**< The height. */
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
