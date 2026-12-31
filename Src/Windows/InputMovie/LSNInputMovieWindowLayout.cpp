#ifdef LSN_USE_WINDOWS

/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The layout for the Play Input Movie dialog.
 */

#include "LSNInputMovieWindowLayout.h"
#include "../../Localization/LSNLocalization.h"
#include "../Layout/LSNLayoutMacros.h"
#include "../Layout/LSNLayoutManager.h"



namespace lsn {

#define LSN_IMW_LABEL_L									(LSN_LEFT_JUST + LSN_GROUP_LEFT)
#define LSN_IMW_LABEL_W									70
#define LSN_IMW_CTRL_L									(LSN_IMW_LABEL_L + LSN_IMW_LABEL_W)
#define LSN_IMW_CTRL_W									210
#define LSN_IMW_RIGHT_L									(LSN_IMW_CTRL_L + LSN_IMW_CTRL_W + LSN_LEFT_JUST * 2)
#define LSN_IMW_RIGHT_W									50
#define LSN_IMW_W										(LSN_IMW_RIGHT_L + LSN_IMW_RIGHT_W + (LSN_LEFT_JUST * 2) + LSN_LEFT_JUST)
#define LSN_IMW_GROUP_W									(LSN_IMW_W - LSN_LEFT_JUST * 2)
#define LSN_IMW_CONTENT_W								(LSN_IMW_RIGHT_L + LSN_IMW_RIGHT_W - LSN_IMW_LABEL_L)
#define LSN_IMW_ROW_H									(LSN_DEF_EDIT_HEIGHT + LSN_TOP_JUST)
#define LSN_IMW_INFO_H									(LSN_DEF_STATIC_HEIGHT * 8)
#define LSN_IMW_FIND_W									(LSN_DEF_BUTTON_WIDTH + 20)

#define LSN_IMW_MOVIE_T									LSN_TOP_JUST
#define LSN_IMW_MOVIE_H									(LSN_GROUP_TOP + LSN_IMW_ROW_H + LSN_IMW_INFO_H + LSN_GROUP_BOTTOM)
#define LSN_IMW_FILE_T									(LSN_IMW_MOVIE_T + LSN_GROUP_TOP)
#define LSN_IMW_INFO_T									(LSN_IMW_FILE_T + LSN_IMW_ROW_H)

#define LSN_IMW_PLAYBACK_T								(LSN_IMW_MOVIE_T + LSN_IMW_MOVIE_H)
#define LSN_IMW_PLAYBACK_H								(LSN_GROUP_TOP + LSN_IMW_ROW_H * 4 + LSN_DEF_CHECK_HEIGHT + LSN_TOP_JUST + LSN_GROUP_BOTTOM)
#define LSN_IMW_START_T									(LSN_IMW_PLAYBACK_T + LSN_GROUP_TOP)
#define LSN_IMW_RAM_T									(LSN_IMW_START_T + LSN_IMW_ROW_H)
#define LSN_IMW_PATTERN_T								(LSN_IMW_RAM_T + LSN_IMW_ROW_H)
#define LSN_IMW_OFFSET_T									(LSN_IMW_PATTERN_T + LSN_IMW_ROW_H)
#define LSN_IMW_RECORD_T									(LSN_IMW_OFFSET_T + LSN_IMW_ROW_H)

#define LSN_IMW_BUTTONS_T								(LSN_IMW_PLAYBACK_T + LSN_IMW_PLAYBACK_H + LSN_TOP_JUST)
#define LSN_IMW_H										(LSN_IMW_BUTTONS_T + LSN_DEF_BUTTON_HEIGHT + LSN_TOP_JUST)

	// == Members.
	/** The layout for the Play Input Movie window. */
	LSW_WIDGET_LAYOUT CInputMovieWindowLayout::m_wlWindow[] = {
		{
			LSN_LT_INPUT_MOVIE_DIALOG,			// ltType
			CWinUtilities::LSN_IMWI_DIALOG,		// wId
			nullptr,							// lpwcClass
			TRUE,								// bEnabled
			FALSE,								// bActive
			0,									// iLeft
			0,									// iTop
			LSN_IMW_W,							// dwWidth
			LSN_IMW_H,							// dwHeight
			WS_CAPTION | WS_POPUP | WS_VISIBLE | WS_CLIPSIBLINGS | WS_SYSMENU | DS_3DLOOK | DS_FIXEDSYS | DS_MODALFRAME | DS_CENTER,	// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_WINDOWEDGE | WS_EX_CONTROLPARENT,	// dwStyleEx
			LSN_LSTR( LSN_IM_TITLE ),			// pwcText
			0,									// sTextLen
			CWinUtilities::LSN_IMWI_NONE,		// dwParentId
		},

		// == Movie.
		{
			LSW_LT_GROUPBOX,					// ltType
			CWinUtilities::LSN_IMWI_MOVIE_GROUP,	// wId
			WC_BUTTONW,							// lpwcClass
			TRUE,								// bEnabled
			FALSE,								// bActive
			LSN_LEFT_JUST,						// iLeft
			LSN_IMW_MOVIE_T,						// iTop
			LSN_IMW_GROUP_W,						// dwWidth
			LSN_IMW_MOVIE_H,						// dwHeight
			LSN_GROUPSTYLE,						// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			LSN_LSTR( LSN_IM_MOVIE ),			// pwcText
			0,									// sTextLen
			CWinUtilities::LSN_IMWI_DIALOG,		// dwParentId
		},
		{
			LSW_LT_LABEL,						// ltType
			CWinUtilities::LSN_IMWI_FILE_LABEL,	// wId
			nullptr,							// lpwcClass
			TRUE,								// bEnabled
			FALSE,								// bActive
			LSN_IMW_LABEL_L,						// iLeft
			LSN_IMW_FILE_T + ((LSN_DEF_EDIT_HEIGHT - LSN_DEF_STATIC_HEIGHT) >> 1),	// iTop
			LSN_IMW_LABEL_W,						// dwWidth
			LSN_DEF_STATIC_HEIGHT,				// dwHeight
			LSN_STATICSTYLE,					// dwStyle
			0,									// dwStyleEx
			LSN_LSTR( LSN_IM_FILE_ ),			// pwcText
			0,									// sTextLen
			CWinUtilities::LSN_IMWI_DIALOG,		// dwParentId
		},
		{
			LSW_LT_EDIT,						// ltType
			CWinUtilities::LSN_IMWI_FILE_EDIT,	// wId
			nullptr,							// lpwcClass
			TRUE,								// bEnabled
			TRUE,								// bActive
			LSN_IMW_CTRL_L,						// iLeft
			LSN_IMW_FILE_T,						// iTop
			LSN_IMW_CTRL_W,						// dwWidth
			LSN_DEF_EDIT_HEIGHT,				// dwHeight
			LSN_EDITSTYLE,						// dwStyle
			WS_EX_CLIENTEDGE,					// dwStyleEx
			nullptr,							// pwcText
			0,									// sTextLen
			CWinUtilities::LSN_IMWI_DIALOG,		// dwParentId
		},
		{
			LSW_LT_BUTTON,						// ltType
			CWinUtilities::LSN_IMWI_FILE_BUTTON,	// wId
			WC_BUTTONW,							// lpwcClass
			TRUE,								// bEnabled
			FALSE,								// bActive
			LSN_IMW_RIGHT_L,						// iLeft
			LSN_IMW_FILE_T,						// iTop
			LSN_IMW_RIGHT_W,						// dwWidth
			LSN_DEF_BUTTON_HEIGHT,				// dwHeight
			LSN_BUTTONSTYLE,					// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			LSN_LSTR( LSN_IM_BROWSE ),			// pwcText
			0,									// sTextLen
			CWinUtilities::LSN_IMWI_DIALOG,		// dwParentId
		},
		{
			LSW_LT_LABEL,						// ltType
			CWinUtilities::LSN_IMWI_INFO_LABEL,	// wId
			nullptr,							// lpwcClass
			TRUE,								// bEnabled
			FALSE,								// bActive
			LSN_IMW_CTRL_L,						// iLeft
			LSN_IMW_INFO_T,						// iTop
			LSN_IMW_CTRL_W + LSN_LEFT_JUST * 2 + LSN_IMW_RIGHT_W,	// dwWidth
			LSN_IMW_INFO_H,						// dwHeight
			LSN_STATICSTYLE | SS_NOPREFIX,		// dwStyle
			0,									// dwStyleEx
			LSN_LSTR( LSN_IM_INFO_NONE ),		// pwcText
			0,									// sTextLen
			CWinUtilities::LSN_IMWI_DIALOG,		// dwParentId
		},

		// == Playback.
		{
			LSW_LT_GROUPBOX,					// ltType
			CWinUtilities::LSN_IMWI_PLAYBACK_GROUP,	// wId
			WC_BUTTONW,							// lpwcClass
			TRUE,								// bEnabled
			FALSE,								// bActive
			LSN_LEFT_JUST,						// iLeft
			LSN_IMW_PLAYBACK_T,					// iTop
			LSN_IMW_GROUP_W,						// dwWidth
			LSN_IMW_PLAYBACK_H,					// dwHeight
			LSN_GROUPSTYLE,						// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			LSN_LSTR( LSN_IM_PLAYBACK ),		// pwcText
			0,									// sTextLen
			CWinUtilities::LSN_IMWI_DIALOG,		// dwParentId
		},
		{
			LSW_LT_LABEL,						// ltType
			CWinUtilities::LSN_IMWI_START_LABEL,	// wId
			nullptr,							// lpwcClass
			TRUE,								// bEnabled
			FALSE,								// bActive
			LSN_IMW_LABEL_L,						// iLeft
			LSN_IMW_START_T + ((LSN_DEF_EDIT_HEIGHT - LSN_DEF_STATIC_HEIGHT) >> 1),	// iTop
			LSN_IMW_LABEL_W,						// dwWidth
			LSN_DEF_STATIC_HEIGHT,				// dwHeight
			LSN_STATICSTYLE,					// dwStyle
			0,									// dwStyleEx
			LSN_LSTR( LSN_IM_START_ ),			// pwcText
			0,									// sTextLen
			CWinUtilities::LSN_IMWI_DIALOG,		// dwParentId
		},
		{
			LSW_LT_COMBOBOX,					// ltType
			CWinUtilities::LSN_IMWI_START_COMBO,	// wId
			WC_COMBOBOXW,						// lpwcClass
			TRUE,								// bEnabled
			FALSE,								// bActive
			LSN_IMW_CTRL_L,						// iLeft
			LSN_IMW_START_T,						// iTop
			LSN_IMW_CTRL_W,						// dwWidth
			LSN_DEF_COMBO_HEIGHT,				// dwHeight
			LSN_COMBOSTYLE_LIST,				// dwStyle
			LSN_COMBOSTYLEEX_LIST,				// dwStyleEx
			nullptr,							// pwcText
			0,									// sTextLen
			CWinUtilities::LSN_IMWI_DIALOG,		// dwParentId
		},
		{
			LSW_LT_LABEL,						// ltType
			CWinUtilities::LSN_IMWI_RAM_LABEL,	// wId
			nullptr,							// lpwcClass
			TRUE,								// bEnabled
			FALSE,								// bActive
			LSN_IMW_LABEL_L,						// iLeft
			LSN_IMW_RAM_T + ((LSN_DEF_EDIT_HEIGHT - LSN_DEF_STATIC_HEIGHT) >> 1),	// iTop
			LSN_IMW_LABEL_W,						// dwWidth
			LSN_DEF_STATIC_HEIGHT,				// dwHeight
			LSN_STATICSTYLE,					// dwStyle
			0,									// dwStyleEx
			LSN_LSTR( LSN_IM_RAM_ ),			// pwcText
			0,									// sTextLen
			CWinUtilities::LSN_IMWI_DIALOG,		// dwParentId
		},
		{
			LSW_LT_COMBOBOX,					// ltType
			CWinUtilities::LSN_IMWI_RAM_COMBO,	// wId
			WC_COMBOBOXW,						// lpwcClass
			TRUE,								// bEnabled
			FALSE,								// bActive
			LSN_IMW_CTRL_L,						// iLeft
			LSN_IMW_RAM_T,						// iTop
			LSN_IMW_CTRL_W,						// dwWidth
			LSN_DEF_COMBO_HEIGHT,				// dwHeight
			LSN_COMBOSTYLE_LIST,				// dwStyle
			LSN_COMBOSTYLEEX_LIST,				// dwStyleEx
			nullptr,							// pwcText
			0,									// sTextLen
			CWinUtilities::LSN_IMWI_DIALOG,		// dwParentId
		},
		{
			LSW_LT_LABEL,						// ltType
			CWinUtilities::LSN_IMWI_PATTERN_LABEL,	// wId
			nullptr,							// lpwcClass
			TRUE,								// bEnabled
			FALSE,								// bActive
			LSN_IMW_LABEL_L,						// iLeft
			LSN_IMW_PATTERN_T + ((LSN_DEF_EDIT_HEIGHT - LSN_DEF_STATIC_HEIGHT) >> 1),	// iTop
			LSN_IMW_LABEL_W,						// dwWidth
			LSN_DEF_STATIC_HEIGHT,				// dwHeight
			LSN_STATICSTYLE,					// dwStyle
			0,									// dwStyleEx
			LSN_LSTR( LSN_IM_PATTERN_ ),		// pwcText
			0,									// sTextLen
			CWinUtilities::LSN_IMWI_DIALOG,		// dwParentId
		},
		{
			LSW_LT_EDIT,						// ltType
			CWinUtilities::LSN_IMWI_PATTERN_EDIT,	// wId
			nullptr,							// lpwcClass
			TRUE,								// bEnabled
			FALSE,								// bActive
			LSN_IMW_CTRL_L,						// iLeft
			LSN_IMW_PATTERN_T,					// iTop
			LSN_IMW_CTRL_W,						// dwWidth
			LSN_DEF_EDIT_HEIGHT,				// dwHeight
			LSN_EDITSTYLE,						// dwStyle
			WS_EX_CLIENTEDGE,					// dwStyleEx
			nullptr,							// pwcText
			0,									// sTextLen
			CWinUtilities::LSN_IMWI_DIALOG,		// dwParentId
		},
		{
			LSW_LT_LABEL,						// ltType
			CWinUtilities::LSN_IMWI_OFFSET_LABEL,	// wId
			nullptr,							// lpwcClass
			TRUE,								// bEnabled
			FALSE,								// bActive
			LSN_IMW_LABEL_L,						// iLeft
			LSN_IMW_OFFSET_T + ((LSN_DEF_EDIT_HEIGHT - LSN_DEF_STATIC_HEIGHT) >> 1),	// iTop
			LSN_IMW_LABEL_W,						// dwWidth
			LSN_DEF_STATIC_HEIGHT,				// dwHeight
			LSN_STATICSTYLE,					// dwStyle
			0,									// dwStyleEx
			LSN_LSTR( LSN_IM_OFFSET_ ),			// pwcText
			0,									// sTextLen
			CWinUtilities::LSN_IMWI_DIALOG,		// dwParentId
		},
		{
			LSW_LT_EDIT,						// ltType
			CWinUtilities::LSN_IMWI_OFFSET_EDIT,	// wId
			nullptr,							// lpwcClass
			TRUE,								// bEnabled
			FALSE,								// bActive
			LSN_IMW_CTRL_L,						// iLeft
			LSN_IMW_OFFSET_T,					// iTop
			LSN_IMW_CTRL_W,						// dwWidth
			LSN_DEF_EDIT_HEIGHT,				// dwHeight
			LSN_EDITSTYLE,						// dwStyle
			WS_EX_CLIENTEDGE,					// dwStyleEx
			nullptr,							// pwcText
			0,									// sTextLen
			CWinUtilities::LSN_IMWI_DIALOG,		// dwParentId
		},
		{
			LSW_LT_CHECK,						// ltType
			CWinUtilities::LSN_IMWI_RECORD_CHECK,	// wId
			WC_BUTTONW,							// lpwcClass
			TRUE,								// bEnabled
			FALSE,								// bActive
			LSN_IMW_LABEL_L,						// iLeft
			LSN_IMW_RECORD_T,					// iTop
			LSN_IMW_CONTENT_W,					// dwWidth
			LSN_DEF_CHECK_HEIGHT,				// dwHeight
			LSN_CHECKSTYLE,						// dwStyle
			0,									// dwStyleEx
			LSN_LSTR( LSN_IM_RECORD ),			// pwcText
			0,									// sTextLen
			CWinUtilities::LSN_IMWI_DIALOG,		// dwParentId
		},

		// == Buttons.
		{
			LSW_LT_BUTTON,						// ltType
			CWinUtilities::LSN_IMWI_FIND,		// wId
			WC_BUTTONW,							// lpwcClass
			TRUE,								// bEnabled
			FALSE,								// bActive
			LSN_LEFT_JUST,						// iLeft
			LSN_IMW_BUTTONS_T,					// iTop
			LSN_IMW_FIND_W,						// dwWidth
			LSN_DEF_BUTTON_HEIGHT,				// dwHeight
			LSN_BUTTONSTYLE,					// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			LSN_LSTR( LSN_IM_FIND_MOVIES ),		// pwcText
			0,									// sTextLen
			CWinUtilities::LSN_IMWI_DIALOG,		// dwParentId
		},
		{
			LSW_LT_BUTTON,						// ltType
			CWinUtilities::LSN_IMWI_PLAY,		// wId
			WC_BUTTONW,							// lpwcClass
			TRUE,								// bEnabled
			TRUE,								// bActive
			LSN_IMW_W - LSN_DEF_BUTTON_WIDTH * 2 - LSN_LEFT_JUST * 2,	// iLeft
			LSN_IMW_BUTTONS_T,					// iTop
			LSN_DEF_BUTTON_WIDTH,				// dwWidth
			LSN_DEF_BUTTON_HEIGHT,				// dwHeight
			LSN_DEFBUTTONSTYLE,					// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			LSN_LSTR( LSN_IM_PLAY ),			// pwcText
			0,									// sTextLen
			CWinUtilities::LSN_IMWI_DIALOG,		// dwParentId
		},
		{
			LSW_LT_BUTTON,						// ltType
			CWinUtilities::LSN_IMWI_CANCEL,		// wId
			WC_BUTTONW,							// lpwcClass
			TRUE,								// bEnabled
			FALSE,								// bActive
			LSN_IMW_W - LSN_DEF_BUTTON_WIDTH - LSN_LEFT_JUST,	// iLeft
			LSN_IMW_BUTTONS_T,					// iTop
			LSN_DEF_BUTTON_WIDTH,				// dwWidth
			LSN_DEF_BUTTON_HEIGHT,				// dwHeight
			LSN_BUTTONSTYLE,					// dwStyle
			WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOPARENTNOTIFY,	// dwStyleEx
			LSN_LSTR( LSN_CANCEL ),				// pwcText
			0,									// sTextLen
			CWinUtilities::LSN_IMWI_DIALOG,		// dwParentId
		},
	};

#undef LSN_IMW_H
#undef LSN_IMW_BUTTONS_T
#undef LSN_IMW_RECORD_T
#undef LSN_IMW_OFFSET_T
#undef LSN_IMW_PATTERN_T
#undef LSN_IMW_RAM_T
#undef LSN_IMW_START_T
#undef LSN_IMW_PLAYBACK_H
#undef LSN_IMW_PLAYBACK_T
#undef LSN_IMW_INFO_T
#undef LSN_IMW_FILE_T
#undef LSN_IMW_MOVIE_H
#undef LSN_IMW_MOVIE_T
#undef LSN_IMW_FIND_W
#undef LSN_IMW_INFO_H
#undef LSN_IMW_ROW_H
#undef LSN_IMW_CONTENT_W
#undef LSN_IMW_GROUP_W
#undef LSN_IMW_W
#undef LSN_IMW_RIGHT_W
#undef LSN_IMW_RIGHT_L
#undef LSN_IMW_CTRL_W
#undef LSN_IMW_CTRL_L
#undef LSN_IMW_LABEL_W
#undef LSN_IMW_LABEL_L


	// == Functions.
	/**
	 * Creates the Play Input Movie dialog.
	 *
	 * \param _pwParent The parent of the dialog.
	 * \param _imoOptions The playback options to edit.  They are changed only if the dialog is closed with Play.
	 * \param _wsPath The path of the movie file.  It is changed only if the dialog is closed with Play.
	 * \param _imMovie Receives the loaded movie if the dialog is closed with Play.
	 * \return Returns TRUE if the dialog was closed with Play.
	 */
	BOOL CInputMovieWindowLayout::CreateInputMovieDialog( CWidget * _pwParent, LSN_INPUT_MOVIE_OPTIONS &_imoOptions, std::wstring &_wsPath, std::wstring &_wsFolder, CInputMovie &_imMovie ) {
		LSN_INPUT_MOVIE_DATA imdData;
		imdData.pimoOptions = &_imoOptions;
		imdData.pwsPath = &_wsPath;
		imdData.pwsFolder = &_wsFolder;
		imdData.pimMovie = &_imMovie;

		lsn::CLayoutManager * plmLayout = static_cast<lsn::CLayoutManager *>(lsw::CBase::LayoutManager());
		INT_PTR ipProc = plmLayout->DialogBoxX( m_wlWindow, std::size( m_wlWindow ), _pwParent, reinterpret_cast<uint64_t>(&imdData) );
		return ipProc == 1 ? TRUE : FALSE;
	}

}	// namespace lsn

#endif	// #ifdef LSN_USE_WINDOWS
