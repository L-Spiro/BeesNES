/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The layout of the Video Recording Settings dialog of the portable front ends.
 */

#pragma once

#include "LSNPortableInputLayouts.h"

namespace lsn {

	/**
	 * Class CPortableVideoRecordingLayout
	 * \brief The layout of the Video Recording Settings dialog of the portable front ends.
	 *
	 * Description: The layout of the Video Recording Settings dialog of the portable front ends, matching the Windows dialog:  the Output,
	 *	Video, Audio, and Conditions groups, then OK, Restore Defaults, and Cancel.
	 */
	class CPortableVideoRecordingLayout {
	public :
		static constexpr int									LSN_M = CPortableInputLayouts::LSN_M;			/**< The margin between controls. */
		static constexpr int									LSN_TITLE = CPortableInputLayouts::LSN_TITLE;	/**< The height of the title of a group box. */
		static constexpr int									LSN_CTRL = CPortableInputLayouts::LSN_CTRL;		/**< The height of a control. */
		static constexpr int									LSN_ROW = CPortableInputLayouts::LSN_ROW;		/**< The distance from one row of controls to the next. */
		static constexpr int									LSN_LABEL = CPortableInputLayouts::LSN_LABEL;	/**< The height of a label. */
		static constexpr int									LSN_W = 660;									/**< The width of the dialog. */
		static constexpr int									LSN_LABEL_W = 120;								/**< The width of the labels. */
		static constexpr int									LSN_BUTTON_W = 100;								/**< The width of the Browse buttons. */
		static constexpr int									LSN_VALUE_W = 80;								/**< The width of the edits beside sliders. */
		static constexpr int									LSN_CHECK_W = 110;								/**< The width of the check boxes beside sliders. */
		static constexpr int									LSN_COND_W = 220;								/**< The width of the condition combo boxes. */

		/**
		 * Struct LSN_ROW_SLIDER
		 * \brief A labeled slider:  the label and hint, then a check box, the slider, and its edit.
		 *
		 * Description: A labeled slider:  the label and hint, then a check box, the slider, and its edit.
		 */
		struct LSN_ROW_SLIDER {
			LSN_UI_RECT											rLabel;											/**< The rectangle of the label. */
			LSN_UI_RECT											rHint;											/**< The rectangle of the hint. */
			LSN_UI_RECT											rCheck;											/**< The rectangle of the check box (if any). */
			LSN_UI_RECT											rSlider;										/**< The rectangle of the slider. */
			LSN_UI_RECT											rEdit;											/**< The rectangle of the edit. */
		};

		/**
		 * Struct LSN_VIDEO_RECORDING_WINDOW
		 * \brief The layout of the Video Recording Settings dialog.
		 *
		 * Description: The layout of the Video Recording Settings dialog.
		 */
		struct LSN_VIDEO_RECORDING_WINDOW {
			LSN_UI_RECT											rOutputGroup;									/**< The rectangle of the Output group box. */
			LSN_UI_RECT											rFolderLabel;									/**< The rectangle of the Folder label. */
			LSN_UI_RECT											rFolder;										/**< The rectangle of the folder edit. */
			LSN_UI_RECT											rFolderBrowse;									/**< The rectangle of the folder Browse button. */
			LSN_UI_RECT											rFfmpegLabel;									/**< The rectangle of the FFmpeg label. */
			LSN_UI_RECT											rFfmpeg;										/**< The rectangle of the FFmpeg edit. */
			LSN_UI_RECT											rFfmpegBrowse;									/**< The rectangle of the FFmpeg Browse button. */

			LSN_UI_RECT											rVideoGroup;									/**< The rectangle of the Video group box. */
			LSN_UI_RECT											rFormatLabel;									/**< The rectangle of the Format label. */
			LSN_UI_RECT											rFormat;										/**< The rectangle of the format combo box. */
			LSN_UI_RECT											rPresetLabel;									/**< The rectangle of the Preset label. */
			LSN_UI_RECT											rPreset;										/**< The rectangle of the preset combo box. */
			LSN_ROW_SLIDER										rsQuality;										/**< The quality (with the Lossless check box). */
			LSN_ROW_SLIDER										rsAltQuality;									/**< The alternative quality (with the Use check box). */
			LSN_UI_RECT											rPixelLabel;									/**< The rectangle of the Pixel Format label. */
			LSN_UI_RECT											rPixel;											/**< The rectangle of the pixel-format combo box. */
			LSN_UI_RECT											rFpsLabel;										/**< The rectangle of the Frame Rate label. */
			LSN_UI_RECT											rFps;											/**< The rectangle of the frame-rate edit. */
			LSN_UI_RECT											rMatchConsole;									/**< The rectangle of the Match Console check box. */
			LSN_UI_RECT											rBlend;											/**< The rectangle of the Blend Frames check box. */

			LSN_UI_RECT											rAudioGroup;									/**< The rectangle of the Audio group box. */
			LSN_UI_RECT											rCodecLabel;									/**< The rectangle of the Codec label. */
			LSN_UI_RECT											rCodec;											/**< The rectangle of the codec combo box. */
			LSN_ROW_SLIDER										rsBitrate;										/**< The bitrate. */

			LSN_UI_RECT											rCondGroup;										/**< The rectangle of the Conditions group box. */
			LSN_UI_RECT											rStartLabel;									/**< The rectangle of the Start Condition label. */
			LSN_UI_RECT											rStartCond;										/**< The rectangle of the start-condition combo box. */
			LSN_UI_RECT											rStart;											/**< The rectangle of the start-value edit. */
			LSN_UI_RECT											rEndLabel;										/**< The rectangle of the End Condition label. */
			LSN_UI_RECT											rEndCond;										/**< The rectangle of the end-condition combo box. */
			LSN_UI_RECT											rEnd;											/**< The rectangle of the end-value edit. */

			LSN_UI_RECT											rOk;											/**< The rectangle of the OK button. */
			LSN_UI_RECT											rDefaults;										/**< The rectangle of the Restore Defaults button. */
			LSN_UI_RECT											rCancel;										/**< The rectangle of the Cancel button. */
			int													iW = 0;											/**< The width. */
			int													iH = 0;											/**< The height. */
		};

		/**
		 * Lays out the Video Recording Settings dialog.
		 *
		 * \return Returns the rectangles of the dialog.
		 */
		static LSN_VIDEO_RECORDING_WINDOW						VideoRecordingWindow() {
			LSN_VIDEO_RECORDING_WINDOW vrwRet;
			vrwRet.iW = LSN_W;
			const int iGroupW = LSN_W - LSN_M * 2;
			const int iInX = LSN_M * 2;
			const int iInW = iGroupW - LSN_M * 2;
			const int iCtrlX = iInX + LSN_LABEL_W;
			const int iCtrlW = iInX + iInW - iCtrlX;
			const int iLabelOff = (LSN_CTRL - LSN_LABEL) / 2;
			/**
			 * Lays out a labeled row.
			 *
			 * \param _iY The top of the row.
			 * \param _rLabel Receives the rectangle of the label.
			 * \param _rCtrl Receives the rectangle of the control.
			 * \param _iW The width of the control, or 0 for the rest of the row.
			 */
			auto aRow = [&]( int _iY, LSN_UI_RECT &_rLabel, LSN_UI_RECT &_rCtrl, int _iW ) {
				_rLabel = { iInX, _iY + iLabelOff, LSN_LABEL_W - 4, LSN_LABEL };
				_rCtrl = { iCtrlX, _iY, _iW ? _iW : iCtrlW, LSN_CTRL };
			};
			/**
			 * Lays out a labeled slider (2 rows).
			 *
			 * \param _iY The top of the slider (updated to the next row).
			 * \param _rsSlider Receives the rectangles.
			 */
			auto aSlider = [&]( int &_iY, LSN_ROW_SLIDER &_rsSlider ) {
				_rsSlider.rLabel = { iInX, _iY + iLabelOff, LSN_LABEL_W - 4, LSN_LABEL };
				_rsSlider.rHint = { iCtrlX, _iY + iLabelOff, iCtrlW, LSN_LABEL };
				_iY += LSN_ROW;
				_rsSlider.rCheck = { iInX, _iY, LSN_CHECK_W, LSN_CTRL };
				_rsSlider.rEdit = { iInX + iInW - LSN_VALUE_W, _iY, LSN_VALUE_W, LSN_CTRL };
				_rsSlider.rSlider = { iCtrlX, _iY, _rsSlider.rEdit.iX - LSN_M - iCtrlX, LSN_CTRL };
				_iY += LSN_ROW;
			};

			// == Output.
			int iY = LSN_M;
			int iGroupY = iY;
			iY += LSN_TITLE;
			const int iBrowseX = iInX + iInW - LSN_BUTTON_W;
			aRow( iY, vrwRet.rFolderLabel, vrwRet.rFolder, iBrowseX - LSN_M - iCtrlX );
			vrwRet.rFolderBrowse = { iBrowseX, iY, LSN_BUTTON_W, LSN_CTRL };
			iY += LSN_ROW;
			aRow( iY, vrwRet.rFfmpegLabel, vrwRet.rFfmpeg, iBrowseX - LSN_M - iCtrlX );
			vrwRet.rFfmpegBrowse = { iBrowseX, iY, LSN_BUTTON_W, LSN_CTRL };
			iY += LSN_ROW;
			vrwRet.rOutputGroup = { LSN_M, iGroupY, iGroupW, iY - iGroupY };
			iY += LSN_M;

			// == Video.
			iGroupY = iY;
			iY += LSN_TITLE;
			aRow( iY, vrwRet.rFormatLabel, vrwRet.rFormat, 0 );
			iY += LSN_ROW;
			aRow( iY, vrwRet.rPresetLabel, vrwRet.rPreset, 0 );
			iY += LSN_ROW;
			aSlider( iY, vrwRet.rsQuality );
			aSlider( iY, vrwRet.rsAltQuality );
			aRow( iY, vrwRet.rPixelLabel, vrwRet.rPixel, 0 );
			iY += LSN_ROW;
			aRow( iY, vrwRet.rFpsLabel, vrwRet.rFps, 200 );
			vrwRet.rMatchConsole = { iCtrlX + 200 + LSN_M, iY, iInX + iInW - (iCtrlX + 200 + LSN_M), LSN_CTRL };
			iY += LSN_ROW;
			vrwRet.rBlend = { iCtrlX, iY, iCtrlW, LSN_CTRL };
			iY += LSN_ROW;
			vrwRet.rVideoGroup = { LSN_M, iGroupY, iGroupW, iY - iGroupY };
			iY += LSN_M;

			// == Audio.
			iGroupY = iY;
			iY += LSN_TITLE;
			aRow( iY, vrwRet.rCodecLabel, vrwRet.rCodec, 0 );
			iY += LSN_ROW;
			aSlider( iY, vrwRet.rsBitrate );
			vrwRet.rsBitrate.rCheck = {};
			vrwRet.rAudioGroup = { LSN_M, iGroupY, iGroupW, iY - iGroupY };
			iY += LSN_M;

			// == Conditions.
			iGroupY = iY;
			iY += LSN_TITLE;
			const int iValueX = iCtrlX + LSN_COND_W + LSN_M;
			aRow( iY, vrwRet.rStartLabel, vrwRet.rStartCond, LSN_COND_W );
			vrwRet.rStart = { iValueX, iY, iInX + iInW - iValueX, LSN_CTRL };
			iY += LSN_ROW;
			aRow( iY, vrwRet.rEndLabel, vrwRet.rEndCond, LSN_COND_W );
			vrwRet.rEnd = { iValueX, iY, iInX + iInW - iValueX, LSN_CTRL };
			iY += LSN_ROW;
			vrwRet.rCondGroup = { LSN_M, iGroupY, iGroupW, iY - iGroupY };
			iY += LSN_M;

			// == Buttons.
			constexpr int iButtonW = 130;
			vrwRet.rOk = { LSN_M, iY, iButtonW, LSN_CTRL };
			vrwRet.rDefaults = { (LSN_W - iButtonW) / 2, iY, iButtonW, LSN_CTRL };
			vrwRet.rCancel = { LSN_W - LSN_M - iButtonW, iY, iButtonW, LSN_CTRL };
			iY += LSN_CTRL + LSN_M;
			vrwRet.iH = iY;
			return vrwRet;
		}
	};

}	// namespace lsn
