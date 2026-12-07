#pragma once

#include "LSNPortableInputLayouts.h"
#include "LSNPortableVideoModel.h"

#include <algorithm>
#include <vector>

namespace lsn {

	/**
	 * Class CPortableVideoLayout
	 * \brief The layout of the Video Options dialog of the portable front ends, built from the video fields.
	 *
	 * Description: The layout of the Video Options dialog of the portable front ends, built from the video fields.
	 */
	class CPortableVideoLayout {
	public :
		/**
		 * Struct LSN_ROW_RECTS
		 * \brief The layout of one row (a label, a control, and an optional description).
		 *
		 * Description: The layout of one row (a label, a control, and an optional description).
		 */
		struct LSN_ROW_RECTS {
			CVideoOptionsFields::LSN_VIDEO_FIELD				vfField = CVideoOptionsFields::LSN_VF_TOTAL;	/**< The field shown in the row. */
			LSN_UI_RECT											rLabel;											/**< The rectangle of the label. */
			LSN_UI_RECT											rControl;										/**< The rectangle of the control. */
			LSN_UI_RECT											rDesc;											/**< The rectangle of the description. */
			bool												bDesc = false;									/**< Whether the row has a description. */
			CVideoOptionsFields::LSN_VIDEO_FIELD				vfCompanion = CVideoOptionsFields::LSN_VF_TOTAL;	/**< The field shown in the place of the description (CVideoOptionsFields::RowCompanion()), or LSN_VF_TOTAL. */
			LSN_UI_RECT											rCompanion;										/**< The rectangle of the edit of the companion field. */
			LSN_UI_RECT											rResult;										/**< The rectangle of the label of the companion field's result (2 lines). */
		};

		/**
		 * Struct LSN_GROUP_RECTS
		 * \brief The layout of one group box and its rows.
		 *
		 * Description: The layout of one group box and its rows.
		 */
		struct LSN_GROUP_RECTS {
			LSN_UI_RECT											rGroup;				/**< The rectangle of the group box. */
			std::vector<LSN_ROW_RECTS>							vRows;				/**< The rows. */
			LSN_UI_RECT											rDefaults;			/**< The rectangle of the Defaults button. */
			bool												bDefaults = false;	/**< Whether the group has a Defaults button. */
			std::string											sLabel;				/**< The UTF-8 title of the group box. */
		};

		/**
		 * Struct LSN_PAGE_RECTS
		 * \brief The layout of one page.
		 *
		 * Description: The layout of one page.
		 */
		struct LSN_PAGE_RECTS {
			LSN_UI_RECT											rPresetLabel;			/**< The rectangle of the preset label. */
			LSN_UI_RECT											rPreset;				/**< The rectangle of the preset combo box. */
			bool												bPresets = false;		/**< Whether the page has presets. */
			std::vector<LSN_GROUP_RECTS>						vGroups;				/**< The group boxes. */
			LSN_UI_RECT											rDefaults;				/**< The rectangle of the page's Defaults button. */
			int													iW = 0;					/**< The width. */
			int													iH = 0;					/**< The height. */
		};

		static constexpr int									LSN_LABEL_W = 176;		/**< The width of the labels. */
		static constexpr int									LSN_CONTROL_W = 208;	/**< The width of the controls. */
		static constexpr int									LSN_DESC_W = 460;		/**< The width of the descriptions. */
		static constexpr int									LSN_DISPLAY_W = 384;	/**< The width of the display (preview) area. */
		static constexpr int									LSN_DISPLAY_H = 128;	/**< The height of the display (preview) area. */
		static constexpr int									LSN_DEFAULTS_W = 150;	/**< The width of the Defaults buttons. */
		static constexpr int									LSN_COMPANION_W = 270;	/**< The width of the edit of a companion field (the label of its result fills the rest of the row). */

		/**
		 * Gets the width of a column of groups.
		 *
		 * \param _bHost True for the Host Machine page, whose rows have a description beside each control.
		 * \return Returns the width of a column, in points.
		 */
		static int												ColumnW( bool _bHost ) {
			const int iM = CPortableInputLayouts::LSN_M;
			return iM + LSN_LABEL_W + iM + (_bHost ? 200 + iM + LSN_DESC_W : std::max( LSN_CONTROL_W, LSN_DISPLAY_W - LSN_LABEL_W - iM )) + iM;
		}

		/**
		 * Estimates the number of lines a description takes when it is wrapped to LSN_DESC_W.
		 *
		 * \param _sText The UTF-8 description.
		 * \return Returns the number of lines.
		 */
		static int												DescLines( const std::string &_sText ) {
			const int iChars = std::max( 1, LSN_DESC_W / 6 );
			int iLines = 0;
			size_t sLineLen = 0;
			size_t sWordLen = 0;
			for ( size_t I = 0; I <= _sText.size(); ++I ) {
				const bool bEnd = I == _sText.size() || _sText[I] == ' ';
				if ( !bEnd ) {
					if ( (static_cast<unsigned char>( _sText[I] ) & 0xC0) != 0x80 ) { ++sWordLen; }
					continue;
				}
				if ( sLineLen && sLineLen + 1 + sWordLen > size_t( iChars ) ) {
					++iLines;
					sLineLen = sWordLen;
				}
				else { sLineLen += (sLineLen ? 1 : 0) + sWordLen; }
				sWordLen = 0;
			}
			return iLines + (sLineLen ? 1 : 0);
		}

		/**
		 * Lays out a page of the Video window:  the preset row, the groups in one or two columns, and the Defaults button.
		 *
		 * \param _pPage The page to lay out.
		 * \return Returns the rectangles of the page and its size.
		 */
		static LSN_PAGE_RECTS									Page( const CVideoOptionsModel::LSN_PAGE &_pPage ) {
			const int iM = CPortableInputLayouts::LSN_M;
			const int iRow = CPortableInputLayouts::LSN_CTRL + 4;
			const int iCtrl = CPortableInputLayouts::LSN_CTRL;
			const int iLabel = CPortableInputLayouts::LSN_LABEL;
			const int iTitle = CPortableInputLayouts::LSN_TITLE;
			const bool bHost = _pPage.vpkKind == CVideoOptionsFields::LSN_VPK_HOST;
			const int iColW = ColumnW( bHost );
			LSN_PAGE_RECTS prRet;
			int iTop = iM;
			if ( _pPage.vPresets.size() ) {
				prRet.bPresets = true;
				prRet.rPresetLabel = { iM * 2, iTop + (iCtrl - iLabel) / 2, LSN_LABEL_W, iLabel };
				prRet.rPreset = { iM * 3 + LSN_LABEL_W, iTop, LSN_CONTROL_W, iCtrl };
				iTop += iRow;
			}
			int iBottom = iTop;
			for ( int C = 0; C < 2; ++C ) {
				const auto & vGroups = C == 0 ? _pPage.vLeft : _pPage.vRight;
				const int iX = iM + C * (iColW + iM);
				int iY = iTop;
				for ( const auto & gThis : vGroups ) {
					LSN_GROUP_RECTS grGroup;
					grGroup.sLabel = gThis.sLabel;
					int iRowY = iY + iTitle;
					for ( auto vfField : gThis.vFields ) {
						LSN_ROW_RECTS rrRow;
						rrRow.vfField = vfField;
						const auto vftType = CVideoOptionsFields::Info( vfField ).vftType;
						const int iLabelX = iX + iM;
						const int iCtrlX = iLabelX + LSN_LABEL_W + iM;
						if ( vftType == CVideoOptionsFields::LSN_VFT_DISPLAY ) {
							rrRow.rControl = { iLabelX, iRowY, LSN_DISPLAY_W, LSN_DISPLAY_H };
							iRowY += LSN_DISPLAY_H + iM;
						}
						else if ( vftType == CVideoOptionsFields::LSN_VFT_CHECK && !bHost ) {
							rrRow.rControl = { iLabelX, iRowY + (iCtrl - iLabel) / 2, iColW - iM * 2, iLabel };
							iRowY += iRow;
						}
						else {
							const int iCtrlW = bHost ? 200 : LSN_CONTROL_W;
							const CVideoOptionsFields::LSN_VIDEO_FIELD vfCompanion = bHost ? CVideoOptionsFields::RowCompanion( vfField ) : CVideoOptionsFields::LSN_VF_TOTAL;
							if ( vftType == CVideoOptionsFields::LSN_VFT_CHECK ) {
								rrRow.rControl = { iLabelX, iRowY + (iCtrl - iLabel) / 2, LSN_LABEL_W + iM + iCtrlW, iLabel };
							}
							else {
								rrRow.rLabel = { iLabelX, iRowY + (iCtrl - iLabel) / 2, LSN_LABEL_W, iLabel };
								rrRow.rControl = { iCtrlX, iRowY, iCtrlW, iCtrl };
							}
							int iH = iRow;
							if ( vfCompanion != CVideoOptionsFields::LSN_VF_TOTAL ) {
								const int iEditX = iCtrlX + iCtrlW + iM;
								rrRow.vfCompanion = vfCompanion;
								rrRow.rCompanion = { iEditX, iRowY, LSN_COMPANION_W, iCtrl };
								rrRow.rResult = { iEditX + LSN_COMPANION_W + iM, iRowY + (iCtrl - iLabel) / 2, LSN_DESC_W - LSN_COMPANION_W - iM, iLabel * 2 };
								iH = std::max( iRow, (iCtrl - iLabel) / 2 + iLabel * 2 + iM );
							}
							else if ( bHost ) {
								const int iLines = DescLines( CVideoOptionsModel::ToolTip( vfField ) );
								rrRow.bDesc = true;
								rrRow.rDesc = { iCtrlX + iCtrlW + iM, iRowY + (iCtrl - iLabel) / 2, LSN_DESC_W, iLines * iLabel };
								iH = std::max( iRow, (iCtrl - iLabel) / 2 + iLines * iLabel + iM );
							}
							iRowY += iH;
						}
						grGroup.vRows.push_back( rrRow );
					}
					if ( gThis.bDefaults ) {
						grGroup.bDefaults = true;
						grGroup.rDefaults = { iX + iColW - iM - LSN_DEFAULTS_W, iRowY, LSN_DEFAULTS_W, iCtrl };
						iRowY += iRow;
					}
					grGroup.rGroup = { iX, iY, iColW, iRowY - iY + iM };
					iY = grGroup.rGroup.iY + grGroup.rGroup.iH + iM;
					prRet.vGroups.push_back( grGroup );
				}
				iBottom = std::max( iBottom, iY );
				if ( bHost ) { break; }
			}
			prRet.rDefaults = { iM, iBottom, LSN_DEFAULTS_W, iCtrl };
			prRet.iW = iM + (bHost ? 1 : 2) * (iColW + iM);
			prRet.iH = iBottom + iCtrl + iM;
			return prRet;
		}
	};

}
