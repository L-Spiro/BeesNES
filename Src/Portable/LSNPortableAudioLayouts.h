#pragma once

#include "LSNPortableAudioModels.h"
#include "LSNPortableInputLayouts.h"

#include <algorithm>

namespace lsn {

	class CPortableAudioLayouts {
	public :
		struct LSN_GENERAL_PAGE {
			LSN_UI_RECT											rGeneralGroup;
			LSN_UI_RECT											rDeviceLabel;
			LSN_UI_RECT											rDevice;
			LSN_UI_RECT											rEnabled;
			LSN_UI_RECT											rFormatLabel;
			LSN_UI_RECT											rFormat;
			LSN_UI_RECT											rDither;
			LSN_UI_RECT											rTrackLabel[CAudioPageModel::LSN_TR_TOTAL];
			LSN_UI_RECT											rTrack[CAudioPageModel::LSN_TR_TOTAL];
			LSN_UI_RECT											rTrackEdit[CAudioPageModel::LSN_TR_TOTAL];
			LSN_UI_RECT											rCharGroup;
			LSN_UI_RECT											rPresetLabel;
			LSN_UI_RECT											rPreset;
			LSN_UI_RECT											rFilterLabel[CAudioPageModel::LSN_FE_TOTAL];
			LSN_UI_RECT											rFilter[CAudioPageModel::LSN_FE_TOTAL];
			LSN_UI_RECT											rFilterCheck[CAudioPageModel::LSN_FE_TOTAL];
			LSN_UI_RECT											rInvert;
			LSN_UI_RECT											rNoise;
			LSN_UI_RECT											rRp2A03;
			int													iW = 0;
			int													iH = 0;
		};

		struct LSN_STREAM_RECTS {
			LSN_UI_RECT											rGroup;
			LSN_UI_RECT											rPathLabel;
			LSN_UI_RECT											rPath;
			LSN_UI_RECT											rBrowse;
			LSN_UI_RECT											rHzLabel;
			LSN_UI_RECT											rHz;
			LSN_UI_RECT											rEnabled;
			LSN_UI_RECT											rFormatLabel;
			LSN_UI_RECT											rFormat;
			LSN_UI_RECT											rBitsLabel;
			LSN_UI_RECT											rBits;
			LSN_UI_RECT											rDither;
			LSN_UI_RECT											rStartLabel;
			LSN_UI_RECT											rStart;
			LSN_UI_RECT											rEndLabel;
			LSN_UI_RECT											rEnd;
			LSN_UI_RECT											rStartParm;
			LSN_UI_RECT											rEndParm;
		};

		struct LSN_RECORDING_PAGE {
			LSN_STREAM_RECTS									srStreams[CAudioRecordingModel::LSN_S_TOTAL];
			LSN_UI_RECT											rMetaGroup;
			LSN_UI_RECT											rMetaFormat;
			LSN_UI_RECT											rMetaEnabled;
			LSN_UI_RECT											rMetaAll;
			LSN_UI_RECT											rMetaNone;
			LSN_UI_RECT											rMeta[CAudioRecordingModel::LSN_M_TOTAL];
			int													iW = 0;
			int													iH = 0;
		};

		/**
		 * Lays out the General page of the Audio window.
		 *
		 * \param _bOwnHeight If true, the page is only as tall as its own contents; otherwise it is as tall as the taller of the General
		 *	and Recording pages, so that both pages fit the same window.
		 * \return Returns the rectangles of the page.
		 */
		static LSN_GENERAL_PAGE									GeneralPage( bool _bOwnHeight = false ) {
			LSN_GENERAL_PAGE gpRet;
			const int iInX = LSN_M * 2;
			const int iCtrlX = iInX + LSN_LABEL_W;
			const int iCheckX = iCtrlX + LSN_CTRL_W + LSN_M;
			gpRet.iW = iCheckX + LSN_CHECK_W + LSN_M * 2;
			const int iGroupW = gpRet.iW - LSN_M * 2;
			const int iEditX = iCheckX + LSN_CHECK_W - LSN_EDIT_W;
			int iY = LSN_M + LSN_TITLE;
			auto aRow = [&]( LSN_UI_RECT &_rLabel, LSN_UI_RECT &_rCtrl, int _iCtrlW ) {
				_rLabel = { iInX, iY + (LSN_CTRL - LSN_LABEL) / 2, LSN_LABEL_W - 4, LSN_LABEL };
				_rCtrl = { iCtrlX, iY, _iCtrlW, LSN_CTRL };
			};
			auto aTrack = [&]( size_t _sIdx ) {
				gpRet.rTrackLabel[_sIdx] = { iInX, iY + (LSN_TRACK_ROW - LSN_LABEL) / 2, LSN_LABEL_W - 4, LSN_LABEL };
				gpRet.rTrack[_sIdx] = { iCtrlX, iY + (LSN_TRACK_ROW - LSN_TRACK) / 2, LSN_CTRL_W, LSN_TRACK };
				gpRet.rTrackEdit[_sIdx] = { iEditX, iY + (LSN_TRACK_ROW - LSN_CTRL) / 2, LSN_EDIT_W, LSN_CTRL };
				iY += LSN_TRACK_ROW;
			};
			aRow( gpRet.rDeviceLabel, gpRet.rDevice, LSN_CTRL_W );
			gpRet.rEnabled = { iCheckX, iY + (LSN_CTRL - LSN_LABEL) / 2, LSN_CHECK_W, LSN_LABEL + 2 };
			iY += LSN_ROW;
			aRow( gpRet.rFormatLabel, gpRet.rFormat, LSN_CTRL_W );
			gpRet.rDither = { iCheckX, iY + (LSN_CTRL - LSN_LABEL) / 2, LSN_CHECK_W, LSN_LABEL + 2 };
			iY += LSN_ROW;
			aTrack( CAudioPageModel::LSN_TR_VOLUME );
			aTrack( CAudioPageModel::LSN_TR_BG_VOL );
			gpRet.rGeneralGroup = { LSN_M, LSN_M, iGroupW, iY };

			const int iCharY = gpRet.rGeneralGroup.iY + gpRet.rGeneralGroup.iH + LSN_M;
			iY = iCharY + LSN_TITLE;
			aRow( gpRet.rPresetLabel, gpRet.rPreset, gpRet.iW - LSN_M * 2 - iCtrlX );
			iY += LSN_ROW + LSN_M;
			for ( size_t I = 0; I < CAudioPageModel::LSN_FE_TOTAL; ++I ) {
				aRow( gpRet.rFilterLabel[I], gpRet.rFilter[I], LSN_CTRL_W );
				gpRet.rFilterCheck[I] = { iCheckX, iY + (LSN_CTRL - LSN_LABEL) / 2, LSN_CHECK_W, LSN_LABEL + 2 };
				iY += LSN_ROW;
			}
			for ( size_t I = CAudioPageModel::LSN_TR_CHAR_VOLUME; I < CAudioPageModel::LSN_TR_TOTAL; ++I ) { aTrack( I ); }
			iY += LSN_M;
			const int iThird = (iGroupW - LSN_M * 2) / 3;
			gpRet.rInvert = { iInX, iY, iThird - LSN_M, LSN_LABEL + 2 };
			gpRet.rNoise = { iInX + iThird, iY, iThird - LSN_M, LSN_LABEL + 2 };
			gpRet.rRp2A03 = { iInX + iThird * 2, iY, iGroupW - LSN_M * 2 - iThird * 2, LSN_LABEL + 2 };
			iY += LSN_LABEL + 2 + LSN_M;
			gpRet.rCharGroup = { LSN_M, iCharY, iGroupW, iY - iCharY };
			gpRet.iH = _bOwnHeight ? iY + LSN_M : std::max( iY + LSN_M, RecordingPage( true ).iH );
			return gpRet;
		}

		/**
		 * Lays out the Recording page of the Audio window.
		 *
		 * \param _bOwnHeight If true, the page is only as tall as its own contents; otherwise it is as tall as the taller of the General
		 *	and Recording pages, so that both pages fit the same window.
		 * \return Returns the rectangles of the page.
		 */
		static LSN_RECORDING_PAGE								RecordingPage( bool _bOwnHeight = false ) {
			LSN_RECORDING_PAGE rpRet;
			rpRet.iW = LSN_M * 2 + LSN_LABEL_W + LSN_CTRL_W + LSN_M + LSN_CHECK_W + LSN_M * 2;
			const int iGroupW = rpRet.iW - LSN_M * 2;
			const int iInX = LSN_M * 2;
			const int iInW = iGroupW - LSN_M * 2;
			const int iCtrlX = iInX + LSN_LABEL_W;
			const int iCheckX = iCtrlX + LSN_CTRL_W + LSN_M;
			const int iQuarter = (iInW - LSN_M * 3) / 4;
			const int iHalf = (iInW - LSN_M) / 2;
			int iY = LSN_M;
			for ( int S = 0; S < CAudioRecordingModel::LSN_S_TOTAL; ++S ) {
				LSN_STREAM_RECTS & srThis = rpRet.srStreams[S];
				const int iGroupY = iY;
				iY += LSN_TITLE;
				auto aRow = [&]( LSN_UI_RECT &_rLabel, LSN_UI_RECT &_rCtrl ) {
					_rLabel = { iInX, iY + (LSN_CTRL - LSN_LABEL) / 2, LSN_LABEL_W - 4, LSN_LABEL };
					_rCtrl = { iCtrlX, iY, LSN_CTRL_W, LSN_CTRL };
				};
				aRow( srThis.rPathLabel, srThis.rPath );
				srThis.rBrowse = { iCheckX, iY, LSN_CHECK_W, LSN_CTRL };
				iY += LSN_ROW;
				aRow( srThis.rHzLabel, srThis.rHz );
				srThis.rEnabled = { iCheckX, iY + (LSN_CTRL - LSN_LABEL) / 2, LSN_CHECK_W, LSN_LABEL + 2 };
				iY += LSN_ROW;
				aRow( srThis.rFormatLabel, srThis.rFormat );
				iY += LSN_ROW;
				aRow( srThis.rBitsLabel, srThis.rBits );
				srThis.rDither = { iCheckX, iY + (LSN_CTRL - LSN_LABEL) / 2, LSN_CHECK_W, LSN_LABEL + 2 };
				iY += LSN_ROW;
				srThis.rStartLabel = { iInX, iY + (LSN_CTRL - LSN_LABEL) / 2, iQuarter, LSN_LABEL };
				srThis.rStart = { iInX + iQuarter + LSN_M, iY, iQuarter, LSN_CTRL };
				srThis.rEndLabel = { iInX + (iQuarter + LSN_M) * 2, iY + (LSN_CTRL - LSN_LABEL) / 2, iQuarter, LSN_LABEL };
				srThis.rEnd = { iInX + (iQuarter + LSN_M) * 3, iY, iInW - (iQuarter + LSN_M) * 3, LSN_CTRL };
				iY += LSN_ROW;
				srThis.rStartParm = { iInX, iY, iHalf, LSN_CTRL };
				srThis.rEndParm = { iInX + iHalf + LSN_M, iY, iInW - iHalf - LSN_M, LSN_CTRL };
				iY += LSN_ROW;
				if ( S == CAudioRecordingModel::LSN_S_RAW ) {
					const int iMetaY = iY + LSN_M;
					iY = iMetaY + LSN_TITLE;
					const int iMetaX = iInX + LSN_M;
					const int iMetaW = iInW - LSN_M * 2;
					rpRet.rMetaFormat = { iMetaX, iY, iMetaW - LSN_CHECK_W - LSN_M, LSN_CTRL };
					rpRet.rMetaEnabled = { iMetaX + iMetaW - LSN_CHECK_W, iY + (LSN_CTRL - LSN_LABEL) / 2, LSN_CHECK_W, LSN_LABEL + 2 };
					iY += LSN_ROW;
					const int iCol = (iMetaW - LSN_M * 2) / 3;
					LSN_UI_RECT * prCells[] = {
						&rpRet.rMetaAll, &rpRet.rMetaNone, &rpRet.rMeta[CAudioRecordingModel::LSN_M_PULSE1],
						&rpRet.rMeta[CAudioRecordingModel::LSN_M_PULSE2], &rpRet.rMeta[CAudioRecordingModel::LSN_M_TRIANGLE], &rpRet.rMeta[CAudioRecordingModel::LSN_M_NOISE],
						&rpRet.rMeta[CAudioRecordingModel::LSN_M_DMC], &rpRet.rMeta[CAudioRecordingModel::LSN_M_STATUS], &rpRet.rMeta[CAudioRecordingModel::LSN_M_FRAME],
					};
					for ( size_t I = 0; I < std::size( prCells ); ++I ) {
						(*prCells[I]) = { iMetaX + int( I % 3 ) * (iCol + LSN_M), iY + int( I / 3 ) * LSN_CHECK_ROW, iCol, LSN_LABEL + 2 };
					}
					iY += LSN_CHECK_ROW * 3;
					rpRet.rMeta[CAudioRecordingModel::LSN_M_REDUNDANT] = { iMetaX, iY, iMetaW, LSN_LABEL + 2 };
					iY += LSN_CHECK_ROW + LSN_M;
					rpRet.rMetaGroup = { iInX, iMetaY, iInW, iY - iMetaY };
				}
				iY += LSN_M;
				srThis.rGroup = { LSN_M, iGroupY, iGroupW, iY - iGroupY };
				iY += LSN_M;
			}
			rpRet.iH = _bOwnHeight ? iY : std::max( iY, GeneralPage( true ).iH );
			return rpRet;
		}

		static constexpr int									LSN_M = CPortableInputLayouts::LSN_M;
		static constexpr int									LSN_TITLE = CPortableInputLayouts::LSN_TITLE;
		static constexpr int									LSN_CTRL = CPortableInputLayouts::LSN_CTRL;
		static constexpr int									LSN_ROW = CPortableInputLayouts::LSN_ROW;
		static constexpr int									LSN_LABEL = CPortableInputLayouts::LSN_LABEL;
		static constexpr int									LSN_TRACK = CPortableInputLayouts::LSN_TRACK;
		static constexpr int									LSN_TRACK_ROW = 28;
		static constexpr int									LSN_CHECK_ROW = 24;
		static constexpr int									LSN_LABEL_W = 110;
		static constexpr int									LSN_CTRL_W = 340;
		static constexpr int									LSN_CHECK_W = 100;
		static constexpr int									LSN_EDIT_W = 90;
	};

}
