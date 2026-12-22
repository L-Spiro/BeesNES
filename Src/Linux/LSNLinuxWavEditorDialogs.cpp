#ifdef __linux__

#include "../Portable/LSNPortableCheatsModel.h"
#include "../Portable/LSNPortableStrings.h"
#include "../Portable/LSNPortableWavEditorModel.h"
#include "LSNLinuxDialogs.h"

#include <algorithm>
#include <initializer_list>
#include <set>
#include <string>
#include <vector>

namespace lsn {

	namespace {

		/** The IDs of the buttons and menu items of the WAV Editor dialogs. */
		enum LSN_WAV_EDITOR_IDS : int {
			LSN_WT_LOAD_PROJECT									= 1,	/**< Load (project). */
			LSN_WT_SAVE_PROJECT,										/**< Save (project). */
			LSN_WT_ADD_WAV,												/**< Add .WAV Files. */
			LSN_WT_ADD_METADATA,										/**< Add Metadata. */
			LSN_WT_REMOVE,												/**< Remove. */
			LSN_WT_MOVE_UP,												/**< Move Up. */
			LSN_WT_MOVE_DOWN,											/**< Move Down. */
			LSN_WT_SELECT_ALL,											/**< Select All (context menu). */
			LSN_WT_EXPAND_SELECTED,										/**< Expand Selected (context menu). */
			LSN_WT_EXPAND_ALL,											/**< Expand All (context menu). */
			LSN_WT_COLLAPSE_SELECTED,									/**< Collapse Selected (context menu). */
			LSN_WT_COLLAPSE_ALL,										/**< Collapse All (context menu). */
			LSN_WT_FIND_LOOPS,											/**< Find Loop Points. */
			LSN_WT_SAVE_CHAR,											/**< Save (characteristics). */
			LSN_WT_LOAD_CHAR,											/**< Load (characteristics). */
			LSN_WT_APPLY_TO_ALL,										/**< Apply to All. */
			LSN_WT_BROWSE,												/**< Browse (output folder). */
			LSN_WT_EXPORT,												/**< Export All. */
			LSN_WT_CLOSE,												/**< Close. */
			LSN_WT_FILES,												/**< The Files list. */
			LSN_WT_TABS,												/**< The tabs of the pages. */
			LSN_WT_SEQ_TITLE,											/**< The title of the Sequencing page. */
			LSN_WT_SET_TITLE,											/**< The title of the File Settings page. */
			LSN_WT_DESCRIPTION,											/**< The description of the track. */
			LSN_WT_LOOP,												/**< The Loop radio button. */
			LSN_WT_ONE_SHOT,											/**< The One-Shot radio button. */

			LSN_WT_TOOLBAR										= 100,	/**< The toolbar copies of the buttons (+ the ID of the action). */
			LSN_WT_START_MOD									= 200,	/**< The start-modifier radio buttons (+ 0..2). */
			LSN_WT_STOP_MOD										= 210,	/**< The stop-modifier radio buttons (+ 0..2). */
			LSN_WT_VOL_MODE										= 220,	/**< The master-volume radio buttons (+ 0..2). */
			LSN_WT_LOOP_VIEWS									= 230,	/**< The labels shown only for looping tracks (+ 0..3). */
			LSN_WT_SEQ_TEXT										= 1000,	/**< The Sequencing texts (+ LSN_SEQ_TEXTS). */
			LSN_WT_SEQ_COMBO									= 1100,	/**< The metadata combo boxes (+ LSN_SEQ_COMBOS). */
			LSN_WT_SET_TEXT										= 2000,	/**< The File Settings texts (+ LSN_SET_TEXTS). */
			LSN_WT_SET_COMBO									= 2100,	/**< The File Settings combo boxes (+ LSN_SET_COMBOS). */
			LSN_WT_SET_CHECK									= 2200,	/**< The File Settings check boxes (+ LSN_SET_CHECKS). */
			LSN_WT_OUT_TEXT										= 3000,	/**< The Output texts (+ LSN_OUT_TEXTS). */
			LSN_WT_OUT_COMBO									= 3100,	/**< The Output combo boxes (+ LSN_OUT_COMBOS). */
			LSN_WT_OUT_CHECK									= 3200,	/**< The Output check boxes (+ LSN_OUT_CHECKS). */

			LSN_FL_FIND											= 5000,	/**< Find (Find Loop Points). */
			LSN_FL_APPLY,												/**< Apply (Find Loop Points). */
			LSN_FL_CLOSE,												/**< Close (Find Loop Points). */
			LSN_FL_RESULTS,												/**< The loop ranges found (Find Loop Points). */
			LSN_FL_DETAILS,												/**< The details (Find Loop Points). */
			LSN_FL_START_RESULT,										/**< The start in seconds (Find Loop Points). */
			LSN_FL_LOOP_RESULT,											/**< The first loop point in seconds (Find Loop Points). */
			LSN_FL_TEXT											= 5100,	/**< The texts of Find Loop Points (+ 0..4). */
		};

		/** The height of a row of controls in a group box. */
		constexpr int											LSN_ROW_H = 28;

		/** The width of the content of the tab pages. */
		constexpr int											LSN_PAGE_W = 700;

		/** The width of the Files group. */
		constexpr int											LSN_FILES_W = 430;

		/**
		 * Struct LSN_LIST_ROW
		 * \brief A row of the Files list.
		 *
		 * Description: A row of the Files list:  a track, or a file appended to a track.
		 */
		struct LSN_LIST_ROW {
			size_t												sRow;					/**< The index of the track in the rows of the model. */
			int													iExtension;				/**< The index of the appended file, or -1 for the track. */
		};

		/** The color of the description of a track that is longer than its source. */
		constexpr int32_t										LSN_WARNING_COLOR = 0xD00000;

		/**
		 * Converts a localized string that uses Windows line breaks for display.
		 *
		 * \param _pcText The UTF-8 string.
		 * \return Returns the string with "\n" line breaks.
		 */
		std::string												Loc( const char * _pcText ) {
			return CCheatsModel::Lines( _pcText ? _pcText : "" );
		}

		/**
		 * Gets the widest of several texts, at least a given width.
		 *
		 * \param _fFont The font.
		 * \param _ilTexts The UTF-8 texts.
		 * \param _iMin The smallest width to return.
		 * \return Returns the width plus a small gap.
		 */
		int														MaxW( const CLinuxFont &_fFont, std::initializer_list<const char *> _ilTexts, int _iMin ) {
			int iRet = _iMin;
			for ( const char * pcThis : _ilTexts ) { iRet = std::max( iRet, _fFont.TextWidth( Loc( pcThis ) ) + 8 ); }
			return iRet;
		}

		/**
		 * Joins wrapped lines into text for a multi-line edit.
		 *
		 * \param _fFont The font.
		 * \param _sText The UTF-8 text.
		 * \param _iWidth The width to which to wrap.
		 * \return Returns the wrapped text.
		 */
		std::string												Wrapped( const CLinuxFont &_fFont, const std::string &_sText, int _iWidth ) {
			std::string sRet;
			const auto vLines = CLinuxDialog::WrapText( _fFont, _sText, _iWidth );
			for ( size_t I = 0; I < vLines.size(); ++I ) {
				if ( I ) { sRet.push_back( '\n' ); }
				sRet += vLines[I];
			}
			return sRet;
		}

		/**
		 * Makes sure a path ends with an extension.
		 *
		 * \param _sPath The UTF-8 path.
		 * \param _pcExt The extension, with the period.
		 * \return Returns the path, with the extension added if it had none.
		 */
		std::string												WithExtension( const std::string &_sPath, const char * _pcExt ) {
			std::filesystem::path pPath( std::u8string( _sPath.begin(), _sPath.end() ) );
			if ( pPath.has_extension() ) { return _sPath; }
			return _sPath + _pcExt;
		}

		/**
		 * Gets the folder of a path.
		 *
		 * \param _sPath The UTF-8 path.
		 * \return Returns the UTF-8 folder.
		 */
		std::string												FolderOf( const std::string &_sPath ) {
			const std::u8string u8Folder = std::filesystem::path( std::u8string( _sPath.begin(), _sPath.end() ) ).parent_path().u8string();
			return std::string( u8Folder.begin(), u8Folder.end() );
		}

		/**
		 * Gets the file name of a path.
		 *
		 * \param _sPath The UTF-8 path.
		 * \return Returns the UTF-8 file name.
		 */
		std::string												NameOf( const std::string &_sPath ) {
			const std::u8string u8Name = std::filesystem::path( std::u8string( _sPath.begin(), _sPath.end() ) ).filename().u8string();
			return std::string( u8Name.begin(), u8Name.end() );
		}

		/**
		 * Shows a message box over a window.
		 *
		 * \param _cContext The application context.
		 * \param _wParent The parent window.
		 * \param _pcTitle The UTF-8 title.
		 * \param _sText The UTF-8 message.
		 */
		void													ShowMessage( const CLinuxInputDialogs::LSN_CONTEXT &_cContext, Window _wParent, const char * _pcTitle, const std::string &_sText ) {
			CLinuxDialog::MessageBox( _cContext.pdDisplay, _wParent, (*_cContext.pfFont), Loc( _pcTitle ), Loc( _sText.c_str() ), { CPortableStrings::m_pcOk },
				_cContext.fAppIdle, _cContext.fOther );
		}

		/**
		 * Asks a Yes/No question over a window.
		 *
		 * \param _cContext The application context.
		 * \param _wParent The parent window.
		 * \param _pcTitle The UTF-8 title.
		 * \param _pcText The UTF-8 question.
		 * \return Returns true if Yes was pressed.
		 */
		bool													AskYesNo( const CLinuxInputDialogs::LSN_CONTEXT &_cContext, Window _wParent, const char * _pcTitle, const char * _pcText ) {
			return CLinuxDialog::MessageBox( _cContext.pdDisplay, _wParent, (*_cContext.pfFont), Loc( _pcTitle ), Loc( _pcText ),
				{ CPortableStrings::m_pcYes, CPortableStrings::m_pcNo }, _cContext.fAppIdle, _cContext.fOther ) == 0;
		}

		/**
		 * Shows the Find Loop Points dialog.
		 *
		 * \param _cContext The application context.
		 * \param _wParent The parent window.
		 * \param _wemModel The model of the WAV Editor.
		 * \return Returns true if a loop range was applied.
		 */
		bool													FindLoops( const CLinuxInputDialogs::LSN_CONTEXT &_cContext, Window _wParent, CWavEditorModel &_wemModel ) {
			const CLinuxFont & fFont = (*_cContext.pfFont);
			const int iM = CPortableInputLayouts::LSN_M;
			const int iCtrl = CPortableInputLayouts::LSN_CTRL;
			const int iLabelH = CPortableInputLayouts::LSN_LABEL;
			const int iTitle = CPortableInputLayouts::LSN_TITLE;
			const int iBtnW = CPortableInputLayouts::LSN_BUTTON_W;
			CLinuxDialog dDlg( _cContext.pdDisplay, fFont );
			const int iW = 640;
			const int iH = 520;
			const int iInX = iM * 2;
			const char * pcLabels[] = { CPortableStrings::m_pcWeFlStart, CPortableStrings::m_pcWeFlLoop, CPortableStrings::m_pcWeFlLoops,
				CPortableStrings::m_pcWeFlRange, CPortableStrings::m_pcWeFlMismatch };
			auto & flLoops = _wemModel.FindLoops();
			std::string * psTexts[] = { &flLoops.sStart, &flLoops.sLoop, &flLoops.sLoops, &flLoops.sRange, &flLoops.sMismatch };
			const int iLabelW = MaxW( fFont, { pcLabels[0], pcLabels[1], pcLabels[2], pcLabels[3], pcLabels[4] }, 210 );
			const int iEditW = 150;
			int iY = iM + iTitle;
			auto & cSearch = dDlg.Add( CLinuxDialog::LSN_T_GROUP, 0, { iM, iM, iW - iM * 2, 1 }, Loc( CPortableStrings::m_pcWeFlSearch ) );
			cSearch.Anchor( 0.0f, 0.0f, 1.0f, 0.0f );
			for ( size_t I = 0; I < std::size( pcLabels ); ++I ) {
				dDlg.Add( CLinuxDialog::LSN_T_LABEL, 0, { iInX, iY + 4, iLabelW, iLabelH }, Loc( pcLabels[I] ) );
				auto & cEdit = dDlg.Add( CLinuxDialog::LSN_T_EDIT, LSN_FL_TEXT + int( I ), { iInX + iLabelW, iY, iEditW, iCtrl }, (*psTexts[I]) );
				cEdit.sMaxLen = 1024;
				iY += LSN_ROW_H;
			}
			const int iResultX = iInX + iLabelW + iEditW + 8;
			dDlg.Add( CLinuxDialog::LSN_T_LABEL, LSN_FL_START_RESULT, { iResultX, iM + iTitle + 4, iW - iM * 2 - iResultX, iLabelH } ).Anchor( 0.0f, 0.0f, 1.0f, 0.0f );
			dDlg.Add( CLinuxDialog::LSN_T_LABEL, LSN_FL_LOOP_RESULT, { iResultX, iM + iTitle + LSN_ROW_H + 4, iW - iM * 2 - iResultX, iLabelH } ).Anchor( 0.0f, 0.0f, 1.0f, 0.0f );
			dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_FL_FIND, { iW - iM * 2 - 100, iY - LSN_ROW_H, 100, iCtrl }, Loc( CPortableStrings::m_pcWeFlFind ) ).Anchor( 1.0f, 0.0f, 1.0f, 0.0f );
			cSearch.iH = iY + 4 - iM;
			iY += 4 + 8;

			const int iButtonsY = iH - iM - iCtrl;
			const int iResultsTop = iY;
			const int iResultsBottom = iButtonsY - iM;
			dDlg.Add( CLinuxDialog::LSN_T_GROUP, 0, { iM, iResultsTop, iW - iM * 2, iResultsBottom - iResultsTop }, Loc( CPortableStrings::m_pcWeFlResults ) ).Anchor( 0.0f, 0.0f, 1.0f, 1.0f );
			const int iDetailsH = 84;
			const int iListY = iResultsTop + iTitle;
			const int iListH = iResultsBottom - iM - iDetailsH - 8 - iListY;
			auto & cList = dDlg.Add( CLinuxDialog::LSN_T_LIST, LSN_FL_RESULTS, { iInX, iListY, iW - iInX * 2, iListH } );
			cList.bDoubleClick = true;
			cList.Anchor( 0.0f, 0.0f, 1.0f, 1.0f );
			auto & cDetails = dDlg.Add( CLinuxDialog::LSN_T_EDIT, LSN_FL_DETAILS, { iInX, iListY + iListH + 8, iW - iInX * 2, iDetailsH } );
			cDetails.bMultiLine = true;
			cDetails.bReadOnly = true;
			cDetails.sMaxLen = 1 << 20;
			cDetails.Anchor( 0.0f, 1.0f, 1.0f, 1.0f );

			dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_FL_APPLY, { iW - iM - iBtnW * 2 - iM, iButtonsY, iBtnW, iCtrl }, Loc( CPortableStrings::m_pcWeFlApply ) ).Anchor( 1.0f, 1.0f, 1.0f, 1.0f );
			dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_FL_CLOSE, { iW - iM - iBtnW, iButtonsY, iBtnW, iCtrl }, Loc( CPortableStrings::m_pcWeGenClose ) ).Anchor( 1.0f, 1.0f, 1.0f, 1.0f );
			dDlg.iDefault = LSN_FL_FIND;
			dDlg.iCancel = LSN_FL_CLOSE;
			dDlg.SetEnabled( LSN_FL_APPLY, false );

			bool bApplied = false;
			std::string sDetails;
			int iDetailsW = 0;
			auto aShowDetails = [&]( const std::string &_sText ) {
				sDetails = _sText;
				const auto * pcDetails = dDlg.Find( LSN_FL_DETAILS );
				iDetailsW = pcDetails ? pcDetails->iW : 0;
				dDlg.SetText( LSN_FL_DETAILS, Wrapped( fFont, sDetails, iDetailsW - 12 ) );
			};
			auto aUpdateResults = [&]() {
				const auto * pcStart = dDlg.Find( LSN_FL_TEXT + 0 );
				const auto * pcLoop = dDlg.Find( LSN_FL_TEXT + 1 );
				dDlg.SetText( LSN_FL_START_RESULT, CWavEditorModel::FindLoopsSeconds( pcStart ? pcStart->sText : std::string() ) );
				dDlg.SetText( LSN_FL_LOOP_RESULT, CWavEditorModel::FindLoopsSeconds( pcLoop ? pcLoop->sText : std::string() ) );
			};
			auto aApply = [&]() {
				const auto * pcList = dDlg.Find( LSN_FL_RESULTS );
				if ( !pcList || pcList->iSel < 0 || size_t( pcList->iSel ) >= _wemModel.FindLoops().vResults.size() ) { return; }
				_wemModel.FindLoopsApply( size_t( pcList->iSel ) );
				bApplied = true;
				dDlg.End( 1 );
			};
			auto aFind = [&]() {
				std::string sError;
				int32_t i32Field = -1;
				const std::string sSummary = _wemModel.FindLoopsSearch( sError, i32Field );
				std::vector<std::string> vItems;
				for ( size_t I = 0; I < _wemModel.FindLoops().vResults.size(); ++I ) { vItems.push_back( _wemModel.FindLoopsResult( I ) ); }
				if ( auto * pcList = dDlg.Find( LSN_FL_RESULTS ) ) { pcList->iScroll = 0; }
				dDlg.SetItems( LSN_FL_RESULTS, vItems, -1 );
				dDlg.SetEnabled( LSN_FL_APPLY, false );
				if ( sError.size() ) {
					aShowDetails( std::string() );
					ShowMessage( _cContext, dDlg.Wnd(), CPortableStrings::m_pcError, sError );
					if ( i32Field >= 0 && size_t( i32Field ) < std::size( pcLabels ) ) { dDlg.SetFocus( LSN_FL_TEXT + i32Field, true ); }
					return;
				}
				aShowDetails( Loc( sSummary.c_str() ) );
			};
			dDlg.fAppIdle = _cContext.fAppIdle;
			dDlg.fOther = _cContext.fOther;
			dDlg.fShouldEnd = _cContext.fShouldEnd;
			dDlg.bPassInput = _cContext.bModeless;
			dDlg.fClose = [&]() { dDlg.End( 0 ); };
			dDlg.fIdle = [&]() {
				const auto * pcDetails = dDlg.Find( LSN_FL_DETAILS );
				if ( pcDetails && pcDetails->iW != iDetailsW ) { aShowDetails( sDetails ); }
			};
			dDlg.fCommand = [&]( int _iId, CLinuxDialog::LSN_EVENT _eEvent ) {
				if ( _iId >= LSN_FL_TEXT && _iId < LSN_FL_TEXT + int( std::size( pcLabels ) ) ) {
					if ( _eEvent != CLinuxDialog::LSN_E_CHANGE ) { return; }
					if ( const auto * pcEdit = dDlg.Find( _iId ) ) {
						try {
							(*psTexts[size_t( _iId - LSN_FL_TEXT )]) = pcEdit->sText;
						}
						catch ( ... ) {}
					}
					aUpdateResults();
					return;
				}
				switch ( _iId ) {
					case LSN_FL_RESULTS : {
						const auto * pcList = dDlg.Find( LSN_FL_RESULTS );
						if ( !pcList ) { break; }
						if ( _eEvent == CLinuxDialog::LSN_E_CLICK ) {
							aApply();
							break;
						}
						const bool bValid = pcList->iSel >= 0 && size_t( pcList->iSel ) < _wemModel.FindLoops().vResults.size();
						dDlg.SetEnabled( LSN_FL_APPLY, bValid );
						if ( bValid ) { aShowDetails( _wemModel.FindLoopsDetails( size_t( pcList->iSel ) ) ); }
						break;
					}
					case LSN_FL_FIND : { aFind(); break; }
					case LSN_FL_APPLY : { aApply(); break; }
					case LSN_FL_CLOSE : { dDlg.End( 0 ); break; }
					default : {}
				}
			};
			aUpdateResults();
			dDlg.SetFocus( LSN_FL_TEXT + 0, true );
			dDlg.Create( _wParent, Loc( CPortableStrings::m_pcWeFindLoops ), iW, iH, true );
			dDlg.Run();
			return bApplied;
		}

	}

	/**
	 * Shows the WAV Editor dialog.  With _cContext.bModeless, the main window stays usable while it is open (fOther receives all of the
	 *	main window's events) and _cContext.fShouldEnd closes it.
	 *
	 * \param _cContext The application context.
	 * \param _pPresetsFolder The folder of the user-defined presets (the WAV Editor keeps its characteristics in WAVEditor/ in it).
	 * \param _wewoOptions The WAV Editor window options (LSN_OPTIONS::wewoWavEditorWindow), updated when the dialog closes.
	 */
	void CLinuxInputDialogs::ShowWavEditor( const LSN_CONTEXT &_cContext, const std::filesystem::path &_pPresetsFolder, LSN_WAV_EDITOR_WINDOW_OPTIONS &_wewoOptions ) {
		using WEM = CWavEditorModel;
		const CLinuxFont & fFont = (*_cContext.pfFont);
		const int iM = CPortableInputLayouts::LSN_M;
		const int iCtrl = CPortableInputLayouts::LSN_CTRL;
		const int iLabelH = CPortableInputLayouts::LSN_LABEL;
		const int iTitle = CPortableInputLayouts::LSN_TITLE;
		WEM wemModel;
		wemModel.Init( _wewoOptions, _pPresetsFolder / "WAVEditor" );

		CLinuxDialog dDlg( _cContext.pdDisplay, fFont );
		const int iTabsX = iM + LSN_FILES_W + iM;
		const int iTabsY = iM + iCtrl + iM;
		const int iTabH = CPortableInputLayouts::LSN_TAB_H;
		auto & cTabs = dDlg.Add( CLinuxDialog::LSN_T_TABS, LSN_WT_TABS, { iTabsX, iTabsY, LSN_PAGE_W, 1 } );
		cTabs.vItems = { Loc( CPortableStrings::m_pcWeSequencing ), Loc( CPortableStrings::m_pcWeFileSettings ), Loc( CPortableStrings::m_pcWeOutput ) };
		cTabs.iSel = 0;
		const int iPx = iTabsX;
		const int iPy = iTabsY + iTabH;
		const int iBoxX = 8;
		const int iBoxW = LSN_PAGE_W - 16;
		int iPageH = 0;

		auto aAdd = [&]( int _iPage, CLinuxDialog::LSN_TYPE _tType, int _iId, int _iX, int _iY, int _iW, int _iH, const std::string &_sText = std::string(),
			const char * _pcTip = nullptr ) -> CLinuxDialog::LSN_CONTROL & {
			auto & cRet = dDlg.Add( _tType, _iId, { iPx + _iX, iPy + _iY, _iW, _iH }, _sText, _iPage, LSN_WT_TABS );
			if ( _pcTip ) { cRet.sTip = Loc( _pcTip ); }
			if ( _tType == CLinuxDialog::LSN_T_EDIT ) { cRet.sMaxLen = 4096; }
			return cRet;
		};
		auto aLabel = [&]( int _iPage, int _iX, int _iY, int _iW, const char * _pcText, int _iId = 0, const char * _pcTip = nullptr ) -> CLinuxDialog::LSN_CONTROL & {
			return aAdd( _iPage, CLinuxDialog::LSN_T_LABEL, _iId, _iX, _iY + 4, _iW, iLabelH, Loc( _pcText ), _pcTip );
		};
		auto aGroup = [&]( int _iPage, int _iY, const char * _pcText ) -> CLinuxDialog::LSN_CONTROL & {
			return aAdd( _iPage, CLinuxDialog::LSN_T_GROUP, 0, iBoxX, _iY, iBoxW, 1, Loc( _pcText ) );
		};
		auto aCombo = [&]( int _iPage, int _iId, int _iX, int _iY, int _iW, const std::vector<std::string> &_vItems, const char * _pcTip = nullptr ) -> CLinuxDialog::LSN_CONTROL & {
			auto & cRet = aAdd( _iPage, CLinuxDialog::LSN_T_COMBO, _iId, _iX, _iY, _iW, iCtrl, std::string(), _pcTip );
			cRet.vItems = _vItems;
			return cRet;
		};

		{
			const int iInX = iBoxX + 10;
			const int iInW = iBoxW - 20;
			const int iLabelW = MaxW( fFont, { CPortableStrings::m_pcWeStartTime, CPortableStrings::m_pcWeStopTime, CPortableStrings::m_pcWeDelay, CPortableStrings::m_pcWeFadeTime }, 100 );
			const int iComboW = 330;
			int iY = 6;
			aAdd( 0, CLinuxDialog::LSN_T_LABEL, LSN_WT_SEQ_TITLE, iBoxX, iY, iBoxW, 20 );
			iY += 26;
			auto aTimeRow = [&]( WEM::LSN_SEQ_COMBOS _sqcCombo, WEM::LSN_SEQ_TEXTS _sqtText, const char * _pcLabel, const char * _pcTip ) {
				aLabel( 0, iInX, iY, iLabelW, _pcLabel );
				aCombo( 0, LSN_WT_SEQ_COMBO + _sqcCombo, iInX + iLabelW, iY, iComboW, {}, CPortableStrings::m_pcWeTtTimeCombo );
				const int iEditX = iInX + iLabelW + iComboW + 8;
				aAdd( 0, CLinuxDialog::LSN_T_EDIT, LSN_WT_SEQ_TEXT + _sqtText, iEditX, iY, iInX + iInW - iEditX, iCtrl, std::string(), _pcTip );
				iY += LSN_ROW_H;
			};
			const int iModW[3] = { 110, 150, iInW - 110 - 150 - 16 };

			auto & cRange = aGroup( 0, iY, CPortableStrings::m_pcWeRange );
			const int iRangeY = iY;
			iY += iTitle;
			aTimeRow( WEM::LSN_SQC_START, WEM::LSN_SQT_START, CPortableStrings::m_pcWeStartTime, CPortableStrings::m_pcWeTtStartTime );
			{
				const char * pcTexts[3] = { CPortableStrings::m_pcWeExactTime, CPortableStrings::m_pcWeMinusOne, CPortableStrings::m_pcWeStartSnap };
				const char * pcTips[3] = { CPortableStrings::m_pcWeTtExactTime, CPortableStrings::m_pcWeTtStartMinusOne, CPortableStrings::m_pcWeTtStartSnap };
				int iX = iInX;
				for ( int I = 0; I < 3; ++I ) {
					aAdd( 0, CLinuxDialog::LSN_T_RADIO, LSN_WT_START_MOD + I, iX, iY, iModW[I], iCtrl, Loc( pcTexts[I] ), pcTips[I] ).iGroup = 1;
					iX += iModW[I] + 8;
				}
				iY += LSN_ROW_H;
			}
			cRange.iH = iY + 4 - iRangeY;
			iY += 4 + 8;

			auto & cLoops = aGroup( 0, iY, CPortableStrings::m_pcWeLoops );
			const int iLoopsY = iY;
			iY += iTitle;
			aAdd( 0, CLinuxDialog::LSN_T_RADIO, LSN_WT_LOOP, iInX, iY, 110, iCtrl, Loc( CPortableStrings::m_pcWeLoop ), CPortableStrings::m_pcWeTtLooping ).iGroup = 3;
			aAdd( 0, CLinuxDialog::LSN_T_RADIO, LSN_WT_ONE_SHOT, iInX + 118, iY, 150, iCtrl, Loc( CPortableStrings::m_pcWeOneShot ), CPortableStrings::m_pcWeTtOneShot ).iGroup = 3;
			const int iFindW = MaxW( fFont, { CPortableStrings::m_pcWeFindLoops }, 160 ) + 16;
			aAdd( 0, CLinuxDialog::LSN_T_BUTTON, LSN_WT_FIND_LOOPS, iInX + iInW - iFindW, iY, iFindW, iCtrl, Loc( CPortableStrings::m_pcWeFindLoops ) );
			iY += LSN_ROW_H;
			aTimeRow( WEM::LSN_SQC_STOP, WEM::LSN_SQT_STOP, CPortableStrings::m_pcWeStopTime, CPortableStrings::m_pcWeTtEndTime );
			{
				const char * pcTexts[3] = { CPortableStrings::m_pcWeExactTime, CPortableStrings::m_pcWePlusOne, CPortableStrings::m_pcWeStopSnap };
				const char * pcTips[3] = { CPortableStrings::m_pcWeTtExactTime, CPortableStrings::m_pcWeTtStopPlusOne, CPortableStrings::m_pcWeTtStopSnap };
				int iX = iInX;
				for ( int I = 0; I < 3; ++I ) {
					aAdd( 0, CLinuxDialog::LSN_T_RADIO, LSN_WT_STOP_MOD + I, iX, iY, iModW[I], iCtrl, Loc( pcTexts[I] ), pcTips[I] ).iGroup = 2;
					iX += iModW[I] + 8;
				}
				const int iHalfW = (iInW - 16) / 2;
				const struct {
					const char *								pcLabel;
					WEM::LSN_SEQ_TEXTS							sqtText;
					const char *								pcTip;
				} sFields[] = {
					{ CPortableStrings::m_pcWeDelay, WEM::LSN_SQT_PRE_FADE, CPortableStrings::m_pcWeTtPrefade },
					{ CPortableStrings::m_pcWeFadeTime, WEM::LSN_SQT_FADE, CPortableStrings::m_pcWeTtFade },
				};
				iX = iInX;
				int iView = 0;
				for ( const auto & fThis : sFields ) {
					aLabel( 0, iX, iY, iLabelW, fThis.pcLabel, LSN_WT_LOOP_VIEWS + iView++ );
					aAdd( 0, CLinuxDialog::LSN_T_EDIT, LSN_WT_SEQ_TEXT + fThis.sqtText, iX + iLabelW, iY, iHalfW - iLabelW - 70, iCtrl, std::string(), fThis.pcTip );
					aLabel( 0, iX + iHalfW - 64, iY, 64, CPortableStrings::m_pcWeSeconds, LSN_WT_LOOP_VIEWS + iView++ );
					iX += iHalfW + 16;
				}
				iY += LSN_ROW_H;
			}
			aAdd( 0, CLinuxDialog::LSN_T_LABEL, LSN_WT_DESCRIPTION, iInX, iY + 2, iInW, 52 ).bWrap = true;
			iY += 58;
			cLoops.iH = iY + 4 - iLoopsY;
			iY += 4 + 8;

			auto & cSilence = aGroup( 0, iY, CPortableStrings::m_pcWeSilences );
			const int iSilenceY = iY;
			iY += iTitle;
			{
				const int iHalfW = (iInW - 16) / 2;
				const int iSilLabelW = MaxW( fFont, { CPortableStrings::m_pcWeOpeningSil, CPortableStrings::m_pcWeTrail }, 120 );
				const struct {
					const char *								pcLabel;
					WEM::LSN_SEQ_TEXTS							sqtText;
					const char *								pcTip;
				} sFields[] = {
					{ CPortableStrings::m_pcWeOpeningSil, WEM::LSN_SQT_OPEN_SILENCE, CPortableStrings::m_pcWeTtOpeningSilence },
					{ CPortableStrings::m_pcWeTrail, WEM::LSN_SQT_TRAIL_SILENCE, CPortableStrings::m_pcWeTtTrailingSilence },
				};
				int iX = iInX;
				for ( const auto & fThis : sFields ) {
					aLabel( 0, iX, iY, iSilLabelW, fThis.pcLabel );
					aAdd( 0, CLinuxDialog::LSN_T_EDIT, LSN_WT_SEQ_TEXT + fThis.sqtText, iX + iSilLabelW, iY, iHalfW - iSilLabelW - 70, iCtrl, std::string(), fThis.pcTip );
					aLabel( 0, iX + iHalfW - 64, iY, 64, CPortableStrings::m_pcWeSeconds );
					iX += iHalfW + 16;
				}
				iY += LSN_ROW_H;
			}
			cSilence.iH = iY + 4 - iSilenceY;
			iPageH = std::max( iPageH, iY + 4 + 8 );
		}

		{
			int iY = 6;
			aAdd( 1, CLinuxDialog::LSN_T_LABEL, LSN_WT_SET_TITLE, iBoxX, iY, iBoxW, 20 );
			iY += 26;
			const int iColW = (iBoxW - 8) / 2;
			const int iTopBoxH = iTitle + LSN_ROW_H * 5 + 4;
			aAdd( 1, CLinuxDialog::LSN_T_GROUP, 0, iBoxX, iY, iColW, iTopBoxH, Loc( CPortableStrings::m_pcWeFileData ) );
			aAdd( 1, CLinuxDialog::LSN_T_GROUP, 0, iBoxX + iColW + 8, iY, iColW, iTopBoxH, Loc( CPortableStrings::m_pcWeMetadata ) );
			{
				const int iInX = iBoxX + 10;
				const int iInW = iColW - 20;
				const int iColLabelW = MaxW( fFont, { CPortableStrings::m_pcWeTrackTitle, CPortableStrings::m_pcWeFileNamePrefix, CPortableStrings::m_pcWeFileNamePostfix,
					CPortableStrings::m_pcWeActualHz, CPortableStrings::m_pcWeAoHz }, 116 );
				int iRowY = iY + iTitle;
				const struct {
					const char *								pcLabel;
					WEM::LSN_SET_TEXTS							sttText;
					const char *								pcTip;
				} sLeft[] = {
					{ CPortableStrings::m_pcWeTrackTitle, WEM::LSN_STT_TITLE, CPortableStrings::m_pcWeTtTitle },
					{ CPortableStrings::m_pcWeFileNamePrefix, WEM::LSN_STT_PREFIX, CPortableStrings::m_pcWeTtPrefix },
					{ CPortableStrings::m_pcWeFileNamePostfix, WEM::LSN_STT_POSTFIX, CPortableStrings::m_pcWeTtPostfix },
				}, sRight[] = {
					{ CPortableStrings::m_pcWeArtist, WEM::LSN_STT_ARTIST, CPortableStrings::m_pcWeTtArtist },
					{ CPortableStrings::m_pcWeAlbum, WEM::LSN_STT_ALBUM, CPortableStrings::m_pcWeTtAlbum },
					{ CPortableStrings::m_pcWeYear, WEM::LSN_STT_YEAR, CPortableStrings::m_pcWeTtYear },
					{ CPortableStrings::m_pcWeComments, WEM::LSN_STT_COMMENT, CPortableStrings::m_pcWeTtComment },
				};
				for ( const auto & fThis : sLeft ) {
					aLabel( 1, iInX, iRowY, iColLabelW, fThis.pcLabel );
					aAdd( 1, CLinuxDialog::LSN_T_EDIT, LSN_WT_SET_TEXT + fThis.sttText, iInX + iColLabelW, iRowY, iInW - iColLabelW, iCtrl, std::string(), fThis.pcTip );
					iRowY += LSN_ROW_H;
				}
				aLabel( 1, iInX, iRowY, iColLabelW, CPortableStrings::m_pcWeActualHz );
				aCombo( 1, LSN_WT_SET_COMBO + WEM::LSN_STC_HZ, iInX + iColLabelW, iRowY, iInW - iColLabelW, WEM::SetComboItems( WEM::LSN_STC_HZ ), CPortableStrings::m_pcWeTtActualHz );
				iRowY += LSN_ROW_H;
				aLabel( 1, iInX, iRowY, iColLabelW, CPortableStrings::m_pcWeAoHz );
				aAdd( 1, CLinuxDialog::LSN_T_EDIT, LSN_WT_SET_TEXT + WEM::LSN_STT_HZ, iInX + iColLabelW, iRowY, iInW - iColLabelW, iCtrl, std::string(), CPortableStrings::m_pcWeTtActualHzEdit );

				const int iRightX = iBoxX + iColW + 8 + 10;
				const int iRightLabelW = MaxW( fFont, { CPortableStrings::m_pcWeArtist, CPortableStrings::m_pcWeAlbum, CPortableStrings::m_pcWeYear, CPortableStrings::m_pcWeComments }, 80 );
				iRowY = iY + iTitle;
				for ( const auto & fThis : sRight ) {
					aLabel( 1, iRightX, iRowY, iRightLabelW, fThis.pcLabel );
					aAdd( 1, CLinuxDialog::LSN_T_EDIT, LSN_WT_SET_TEXT + fThis.sttText, iRightX + iRightLabelW, iRowY, iInW - iRightLabelW, iCtrl, std::string(), fThis.pcTip );
					iRowY += LSN_ROW_H;
				}
			}
			iY += iTopBoxH + 8;

			auto & cChar = aGroup( 1, iY, CPortableStrings::m_pcWeCharacteristics );
			const int iCharY = iY;
			iY += iTitle;
			{
				const int iInX = iBoxX + 10;
				const int iInW = iBoxW - 20;
				const int iLabelW = MaxW( fFont, { CPortableStrings::m_pcWePresets, CPortableStrings::m_pcWeAoVolume }, 110 );
				const int iCheckW = MaxW( fFont, { CPortableStrings::m_pcWeAoLpfHzZ, CPortableStrings::m_pcWeAoHpf1Hz, CPortableStrings::m_pcWeAoHpf2Hz, CPortableStrings::m_pcWeAoHpf3Hz }, 110 ) + 20;
				const int iColX = std::max( iLabelW, iCheckW );
				aLabel( 1, iInX, iY, iColX, CPortableStrings::m_pcWePresets );
				aCombo( 1, LSN_WT_SET_COMBO + WEM::LSN_STC_PRESET, iInX + iColX, iY, 320, WEM::SetComboItems( WEM::LSN_STC_PRESET ), CPortableStrings::m_pcWeTtPresets );
				aAdd( 1, CLinuxDialog::LSN_T_BUTTON, LSN_WT_SAVE_CHAR, iInX + iInW - 90 * 2 - 8, iY, 90, iCtrl, Loc( CPortableStrings::m_pcWeSave ), CPortableStrings::m_pcWeTtPresetsSave );
				aAdd( 1, CLinuxDialog::LSN_T_BUTTON, LSN_WT_LOAD_CHAR, iInX + iInW - 90, iY, 90, iCtrl, Loc( CPortableStrings::m_pcWeLoad ), CPortableStrings::m_pcWeTtPresetsLoad );
				iY += LSN_ROW_H;

				aLabel( 1, iInX, iY, iColX, CPortableStrings::m_pcWeAoVolume );
				aAdd( 1, CLinuxDialog::LSN_T_EDIT, LSN_WT_SET_TEXT + WEM::LSN_STT_VOLUME, iInX + iColX, iY, 200, iCtrl, std::string(), CPortableStrings::m_pcWeTtCharVol );
				const int iLockX = iInX + iColX + 216;
				const int iLockW = (iInX + iInW - iLockX - 8) / 2;
				aAdd( 1, CLinuxDialog::LSN_T_CHECK, LSN_WT_SET_CHECK + WEM::LSN_STK_LOCK, iLockX, iY, iLockW, iCtrl, Loc( CPortableStrings::m_pcWeAoLockVol ), CPortableStrings::m_pcWeTtCharLock );
				aAdd( 1, CLinuxDialog::LSN_T_CHECK, LSN_WT_SET_CHECK + WEM::LSN_STK_INVERT, iLockX + iLockW + 8, iY, iLockW, iCtrl, Loc( CPortableStrings::m_pcWeAoInvertN ), CPortableStrings::m_pcWeTtCharInvert );
				iY += LSN_ROW_H;

				const struct {
					const char *								pcLabel;
					WEM::LSN_SET_CHECKS							stkCheck;
					WEM::LSN_SET_TEXTS							sttHz;
					WEM::LSN_SET_COMBOS							stcType;
					WEM::LSN_SET_TEXTS							sttFalloff;
					const char *								pcCheckTip;
					const char *								pcHzTip;
				} sFilters[] = {
					{ CPortableStrings::m_pcWeAoLpfHzZ, WEM::LSN_STK_LPF, WEM::LSN_STT_LPF, WEM::LSN_STC_LPF_TYPE, WEM::LSN_STT_LPF_FALLOFF,
						CPortableStrings::m_pcWeTtCharLpfCheck, CPortableStrings::m_pcWeTtCharLpf },
					{ CPortableStrings::m_pcWeAoHpf1Hz, WEM::LSN_STK_HPF0, WEM::LSN_STT_HPF0, WEM::LSN_STC_HPF0_TYPE, WEM::LSN_STT_HPF0_FALLOFF,
						CPortableStrings::m_pcWeTtCharHpf0Check, CPortableStrings::m_pcWeTtCharHpf0 },
					{ CPortableStrings::m_pcWeAoHpf2Hz, WEM::LSN_STK_HPF1, WEM::LSN_STT_HPF1, WEM::LSN_STC_HPF1_TYPE, WEM::LSN_STT_HPF1_FALLOFF,
						CPortableStrings::m_pcWeTtCharHpf1Check, CPortableStrings::m_pcWeTtCharHpf1 },
					{ CPortableStrings::m_pcWeAoHpf3Hz, WEM::LSN_STK_HPF2, WEM::LSN_STT_HPF2, WEM::LSN_STC_HPF2_TYPE, WEM::LSN_STT_HPF2_FALLOFF,
						CPortableStrings::m_pcWeTtCharHpf2Check, CPortableStrings::m_pcWeTtCharHpf2 },
				};
				const int iFalloffW = MaxW( fFont, { CPortableStrings::m_pcWeFalloff }, 64 );
				for ( const auto & fThis : sFilters ) {
					aAdd( 1, CLinuxDialog::LSN_T_CHECK, LSN_WT_SET_CHECK + fThis.stkCheck, iInX, iY, iColX, iCtrl, Loc( fThis.pcLabel ), fThis.pcCheckTip );
					int iX = iInX + iColX;
					aAdd( 1, CLinuxDialog::LSN_T_EDIT, LSN_WT_SET_TEXT + fThis.sttHz, iX, iY, 166, iCtrl, std::string(), fThis.pcHzTip );
					iX += 174;
					aCombo( 1, LSN_WT_SET_COMBO + fThis.stcType, iX, iY, 90, WEM::SetComboItems( fThis.stcType ) );
					iX += 98;
					aLabel( 1, iX, iY, iFalloffW, CPortableStrings::m_pcWeFalloff );
					iX += iFalloffW;
					aAdd( 1, CLinuxDialog::LSN_T_EDIT, LSN_WT_SET_TEXT + fThis.sttFalloff, iX, iY, 84, iCtrl );
					iX += 90;
					aLabel( 1, iX, iY, std::max( iInX + iInW - iX, 10 ), CPortableStrings::m_pcWeDbPerOctave );
					iY += LSN_ROW_H;
				}

				const struct {
					const char *								pcLabel;
					WEM::LSN_SET_CHECKS							stkCheck;
					int											iW;
				} sChecks[] = {
					{ CPortableStrings::m_pcWeRf1, WEM::LSN_STK_RF1, 130 },
					{ CPortableStrings::m_pcWeRf2, WEM::LSN_STK_RF2, 130 },
					{ CPortableStrings::m_pcWeSunsoft5b, WEM::LSN_STK_SUNSOFT_5B, iInW - 276 },
				};
				int iX = iInX;
				for ( const auto & cThis : sChecks ) {
					aAdd( 1, CLinuxDialog::LSN_T_CHECK, LSN_WT_SET_CHECK + cThis.stkCheck, iX, iY, cThis.iW, iCtrl, Loc( cThis.pcLabel ), CPortableStrings::m_pcWeTtCharLock );
					iX += cThis.iW + 8;
				}
				iY += LSN_ROW_H;
			}
			cChar.iH = iY + 4 - iCharY;
			iY += 4 + 8;
			const int iApplyW = MaxW( fFont, { CPortableStrings::m_pcWeApplyToAll }, 140 ) + 16;
			aAdd( 1, CLinuxDialog::LSN_T_BUTTON, LSN_WT_APPLY_TO_ALL, iBoxX + iBoxW - iApplyW, iY, iApplyW, iCtrl, Loc( CPortableStrings::m_pcWeApplyToAll ), CPortableStrings::m_pcWeTtApplyToAll );
			iY += iCtrl;
			iPageH = std::max( iPageH, iY + 8 );
		}

		{
			const int iInX = iBoxX + 10;
			const int iInW = iBoxW - 20;
			int iY = 8;
			auto & cNoise = aGroup( 2, iY, CPortableStrings::m_pcWeNoise );
			const int iNoiseY = iY;
			iY += iTitle;
			{
				const struct {
					WEM::LSN_OUT_CHECKS							okCheck;
					WEM::LSN_OUT_COMBOS							ocCombo;
					WEM::LSN_OUT_TEXTS							otVolume;
					const char *								pcCheckTip;
					const char *								pcComboTip;
					const char *								pcVolumeTip;
				} sRows[] = {
					{ WEM::LSN_OK_MAINS, WEM::LSN_OC_MAINS, WEM::LSN_OT_MAINS_VOL,
						CPortableStrings::m_pcWeTtMainsHum, CPortableStrings::m_pcWeTtMainsColor, CPortableStrings::m_pcWeTtMainsVolume },
					{ WEM::LSN_OK_NOISE, WEM::LSN_OC_NOISE, WEM::LSN_OT_NOISE_VOL,
						CPortableStrings::m_pcWeTtWhiteNoise, CPortableStrings::m_pcWeTtWhiteNoiseCombo, CPortableStrings::m_pcWeTtWhiteNoiseVolume },
				};
				const int iVolW = MaxW( fFont, { CPortableStrings::m_pcWeAoVolume }, 70 );
				for ( const auto & rThis : sRows ) {
					aAdd( 2, CLinuxDialog::LSN_T_CHECK, LSN_WT_OUT_CHECK + rThis.okCheck, iInX, iY, 22, iCtrl, std::string(), rThis.pcCheckTip );
					aCombo( 2, LSN_WT_OUT_COMBO + rThis.ocCombo, iInX + 26, iY, 220, WEM::OutComboItems( rThis.ocCombo ), rThis.pcComboTip );
					aLabel( 2, iInX + 262, iY, iVolW, CPortableStrings::m_pcWeAoVolume );
					aAdd( 2, CLinuxDialog::LSN_T_EDIT, LSN_WT_OUT_TEXT + rThis.otVolume, iInX + 262 + iVolW, iY, iInW - 262 - iVolW, iCtrl, std::string(), rThis.pcVolumeTip );
					iY += LSN_ROW_H;
				}
			}
			cNoise.iH = iY + 4 - iNoiseY;
			iY += 4 + 8;

			auto & cMaster = aGroup( 2, iY, CPortableStrings::m_pcWeMasterVolume );
			const int iMasterY = iY;
			iY += iTitle;
			{
				const struct {
					const char *								pcLabel;
					WEM::LSN_OUT_TEXTS							otText;
					const char *								pcRadioTip;
					const char *								pcEditTip;
				} sRows[] = {
					{ CPortableStrings::m_pcWeAbsolute, WEM::LSN_OT_ABSOLUTE, CPortableStrings::m_pcWeTtVolAbs, CPortableStrings::m_pcWeTtVolEdit },
					{ CPortableStrings::m_pcWeNormalize, WEM::LSN_OT_NORMALIZE, CPortableStrings::m_pcWeTtVolNormal, CPortableStrings::m_pcWeTtVolNormalEdit },
					{ CPortableStrings::m_pcWeSetLoudnessTo, WEM::LSN_OT_LOUDNESS, CPortableStrings::m_pcWeTtVolLoudness, CPortableStrings::m_pcWeTtVolLoudnessEdit },
				};
				const int iRadioW = MaxW( fFont, { sRows[0].pcLabel, sRows[1].pcLabel, sRows[2].pcLabel }, 160 ) + 20;
				for ( int I = 0; I < int( std::size( sRows ) ); ++I ) {
					aAdd( 2, CLinuxDialog::LSN_T_RADIO, LSN_WT_VOL_MODE + I, iInX, iY, iRadioW, iCtrl, Loc( sRows[I].pcLabel ), sRows[I].pcRadioTip ).iGroup = 4;
					aAdd( 2, CLinuxDialog::LSN_T_EDIT, LSN_WT_OUT_TEXT + sRows[I].otText, iInX + iRadioW + 8, iY, iInW - iRadioW - 8, iCtrl, std::string(), sRows[I].pcEditTip );
					iY += LSN_ROW_H;
				}
			}
			cMaster.iH = iY + 4 - iMasterY;
			iY += 4 + 8;

			auto & cFormat = aGroup( 2, iY, CPortableStrings::m_pcWeFormat );
			const int iFormatY = iY;
			iY += iTitle;
			{
				const int iHzW = MaxW( fFont, { CPortableStrings::m_pcWeAoHz }, 40 );
				const int iFmtW = MaxW( fFont, { CPortableStrings::m_pcWeAoFormat }, 60 );
				const int iBitsW = MaxW( fFont, { CPortableStrings::m_pcWeAoBits }, 40 );
				int iX = iInX;
				aLabel( 2, iX, iY, iHzW, CPortableStrings::m_pcWeAoHz );
				iX += iHzW;
				aAdd( 2, CLinuxDialog::LSN_T_EDIT, LSN_WT_OUT_TEXT + WEM::LSN_OT_HZ, iX, iY, 130, iCtrl, std::string(), CPortableStrings::m_pcWeTtOutputHz );
				iX += 146;
				aLabel( 2, iX, iY, iFmtW, CPortableStrings::m_pcWeAoFormat );
				const int iFormatX = iX + iFmtW;
				aCombo( 2, LSN_WT_OUT_COMBO + WEM::LSN_OC_FORMAT, iFormatX, iY, 190, WEM::OutComboItems( WEM::LSN_OC_FORMAT ), CPortableStrings::m_pcWeTtOutputFmt );
				iX = iFormatX + 206;
				aLabel( 2, iX, iY, iBitsW, CPortableStrings::m_pcWeAoBits );
				aCombo( 2, LSN_WT_OUT_COMBO + WEM::LSN_OC_BITS, iX + iBitsW, iY, std::min( 80, iInX + iInW - iX - iBitsW ), WEM::OutComboItems( WEM::LSN_OC_BITS ), CPortableStrings::m_pcWeTtOutputBits );
				iY += LSN_ROW_H;
				aAdd( 2, CLinuxDialog::LSN_T_CHECK, LSN_WT_OUT_CHECK + WEM::LSN_OK_DITHER, iInX, iY, iFormatX - iInX - 8, iCtrl, Loc( CPortableStrings::m_pcWeAoDither ), CPortableStrings::m_pcWeTtOutputDither );
				aCombo( 2, LSN_WT_OUT_COMBO + WEM::LSN_OC_CHANNELS, iFormatX, iY, 190, WEM::OutComboItems( WEM::LSN_OC_CHANNELS ), CPortableStrings::m_pcWeTtOutputChans );
				iY += LSN_ROW_H;
			}
			cFormat.iH = iY + 4 - iFormatY;
			iY += 4 + 8;

			auto & cFolder = aGroup( 2, iY, CPortableStrings::m_pcWeOutputFolder );
			const int iFolderY = iY;
			iY += iTitle;
			aAdd( 2, CLinuxDialog::LSN_T_EDIT, LSN_WT_OUT_TEXT + WEM::LSN_OT_FOLDER, iInX, iY, iInW - 108, iCtrl, std::string(), CPortableStrings::m_pcWeTtFolder );
			aAdd( 2, CLinuxDialog::LSN_T_BUTTON, LSN_WT_BROWSE, iInX + iInW - 100, iY, 100, iCtrl, Loc( CPortableStrings::m_pcWeAoBrowse ), CPortableStrings::m_pcWeTtBrowse );
			iY += LSN_ROW_H;
			aAdd( 2, CLinuxDialog::LSN_T_CHECK, LSN_WT_OUT_CHECK + WEM::LSN_OK_NUMBERED, iInX, iY, 260, iCtrl, Loc( CPortableStrings::m_pcWeNumbered ), CPortableStrings::m_pcWeTtNumbered );
			iY += LSN_ROW_H;
			cFolder.iH = iY + 4 - iFolderY;
			iPageH = std::max( iPageH, iY + 4 + 8 );
		}
		const int iTabsH = iTabH + iPageH;
		cTabs.iH = iTabsH;
		const int iW = iTabsX + LSN_PAGE_W + iM;
		const int iButtonsY = iTabsY + iTabsH + iM;
		const int iH = iButtonsY + iCtrl + iM;

		{
			int iX = iM;
			const struct {
				const char *									pcText;
				int												iId;
				int												iMinW;
				int												iGapAfter;
				const char *									pcTip;
			} sTools[] = {
				{ CPortableStrings::m_pcWeLoad, LSN_WT_LOAD_PROJECT, 70, 4, nullptr },
				{ CPortableStrings::m_pcWeSave, LSN_WT_SAVE_PROJECT, 70, 16, nullptr },
				{ CPortableStrings::m_pcWeAddWav, LSN_WT_TOOLBAR + LSN_WT_ADD_WAV, 120, 4, CPortableStrings::m_pcWeTtLoadWav },
				{ CPortableStrings::m_pcWeRemove, LSN_WT_TOOLBAR + LSN_WT_REMOVE, 84, 4, CPortableStrings::m_pcWeTtRemove },
				{ CPortableStrings::m_pcWeMoveUp, LSN_WT_TOOLBAR + LSN_WT_MOVE_UP, 84, 4, CPortableStrings::m_pcWeTtMoveUp },
				{ CPortableStrings::m_pcWeMoveDown, LSN_WT_TOOLBAR + LSN_WT_MOVE_DOWN, 96, 4, CPortableStrings::m_pcWeTtMoveDown },
			};
			for ( const auto & tThis : sTools ) {
				const int iThisW = MaxW( fFont, { tThis.pcText }, tThis.iMinW ) + 16;
				auto & cButton = dDlg.Add( CLinuxDialog::LSN_T_BUTTON, tThis.iId, { iX, iM, iThisW, iCtrl }, Loc( tThis.pcText ) );
				if ( tThis.pcTip ) { cButton.sTip = Loc( tThis.pcTip ); }
				iX += iThisW + tThis.iGapAfter;
			}
		}

		{
			const int iBoxH = iTabsH;
			dDlg.Add( CLinuxDialog::LSN_T_GROUP, 0, { iM, iTabsY, LSN_FILES_W, iBoxH }, Loc( CPortableStrings::m_pcWeFiles ) );
			const int iInX = iM * 2;
			const int iInW = LSN_FILES_W - iM * 2;
			const int iButtonsBottom = iTabsY + iBoxH - iM;
			const int iRow2Y = iButtonsBottom - iCtrl;
			const int iRow1Y = iRow2Y - 4 - iCtrl;
			const int iListY = iTabsY + iTitle;
			auto & cFiles = dDlg.Add( CLinuxDialog::LSN_T_LIST, LSN_WT_FILES, { iInX, iListY, iInW, iRow1Y - 8 - iListY },
				Loc( CPortableStrings::m_pcWeFiles ) + "\t" + CPortableStrings::m_pcPatchDetails );
			cFiles.vColumns = { 160, iInW - 160 };
			cFiles.bMulti = true;
			cFiles.sTip = Loc( CPortableStrings::m_pcWeTtTreeview );
			const int iHalfW = (iInW - 8) / 2;
			dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_WT_ADD_WAV, { iInX, iRow1Y, iHalfW, iCtrl }, Loc( CPortableStrings::m_pcWeAddWav ) ).sTip = Loc( CPortableStrings::m_pcWeTtLoadWav );
			dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_WT_ADD_METADATA, { iInX + iHalfW + 8, iRow1Y, iInW - iHalfW - 8, iCtrl }, Loc( CPortableStrings::m_pcWeAddMetadata ) ).sTip =
				Loc( CPortableStrings::m_pcWeTtLoadMeta );
			const int iThirdW = (iInW - 16) / 3;
			dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_WT_REMOVE, { iInX, iRow2Y, iThirdW, iCtrl }, Loc( CPortableStrings::m_pcWeRemove ) ).sTip = Loc( CPortableStrings::m_pcWeTtRemove );
			dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_WT_MOVE_UP, { iInX + iThirdW + 8, iRow2Y, iThirdW, iCtrl }, Loc( CPortableStrings::m_pcWeMoveUp ) ).sTip = Loc( CPortableStrings::m_pcWeTtMoveUp );
			dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_WT_MOVE_DOWN, { iInX + (iThirdW + 8) * 2, iRow2Y, iInW - (iThirdW + 8) * 2, iCtrl }, Loc( CPortableStrings::m_pcWeMoveDown ) ).sTip =
				Loc( CPortableStrings::m_pcWeTtMoveDown );
		}

		const int iExportW = MaxW( fFont, { CPortableStrings::m_pcWeExportAll }, 120 ) + 16;
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_WT_EXPORT, { iW - iM - 100 - iM - iExportW, iButtonsY, iExportW, iCtrl }, Loc( CPortableStrings::m_pcWeExportAll ) );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_WT_CLOSE, { iW - iM - 100, iButtonsY, 100, iCtrl }, Loc( CPortableStrings::m_pcWeGenClose ) );
		dDlg.iCancel = LSN_WT_CLOSE;

		std::vector<WEM::LSN_FILE_ROW> vRows;
		std::vector<LSN_LIST_ROW> vListRows;
		std::set<uint32_t> sExpanded;
		const int iSelectionIds[] = { LSN_WT_ADD_METADATA, LSN_WT_REMOVE, LSN_WT_MOVE_UP, LSN_WT_MOVE_DOWN,
			LSN_WT_TOOLBAR + LSN_WT_REMOVE, LSN_WT_TOOLBAR + LSN_WT_MOVE_UP, LSN_WT_TOOLBAR + LSN_WT_MOVE_DOWN };

		auto aSetText = [&]( int _iId, const std::string &_sText ) {
			if ( dDlg.Focus() == _iId ) { return; }
			dDlg.SetText( _iId, _sText );
		};
		auto aSetCheck = [&]( int _iId, int8_t _i8State ) {
			if ( auto * pcCheck = dDlg.Find( _iId ) ) {
				pcCheck->bMixed = _i8State == WEM::LSN_CS_MIXED;
				pcCheck->bChecked = _i8State == WEM::LSN_CS_ON;
				dDlg.Dirty();
			}
		};
		auto aRefresh = [&]() {
			const auto & tShown = wemModel.Shown();
			const bool bSelected = !wemModel.Selection().empty();
			for ( int iId : iSelectionIds ) { dDlg.SetEnabled( iId, bSelected ); }

			dDlg.SetText( LSN_WT_SEQ_TITLE, wemModel.SequencingTitle() );
			const auto ssState = wemModel.SequencingState();
			for ( int I = 0; I < WEM::LSN_SQT_TOTAL; ++I ) { aSetText( LSN_WT_SEQ_TEXT + I, WEM::ToUtf8( tShown.wsSeqText[I] ) ); }
			std::vector<std::string> vMeta;
			if ( ssState.bHasMetadata ) {
				for ( size_t I = 0; I < wemModel.MetadataCount(); ++I ) { vMeta.push_back( wemModel.MetadataItem( I ) ); }
			}
			for ( int I = 0; I < WEM::LSN_SQC_TOTAL; ++I ) {
				const int32_t i32Sel = tShown.i32SeqCombo[I];
				dDlg.SetItems( LSN_WT_SEQ_COMBO + I, vMeta, (ssState.bHasMetadata && i32Sel >= 0 && size_t( i32Sel ) < vMeta.size()) ? int( i32Sel ) : -1 );
				dDlg.SetEnabled( LSN_WT_SEQ_COMBO + I, ssState.bHasMetadata );
			}
			for ( int I = 0; I < 3; ++I ) {
				dDlg.SetChecked( LSN_WT_START_MOD + I, tShown.i32StartMod == I );
				dDlg.SetChecked( LSN_WT_STOP_MOD + I, tShown.i32StopMod == I );
				dDlg.SetVisible( LSN_WT_STOP_MOD + I, !ssState.bLooping );
			}
			dDlg.SetChecked( LSN_WT_LOOP, tShown.i32Loop == 1 );
			dDlg.SetChecked( LSN_WT_ONE_SHOT, tShown.i32Loop == 0 );
			for ( int I = 0; I < 4; ++I ) { dDlg.SetVisible( LSN_WT_LOOP_VIEWS + I, ssState.bLooping ); }
			dDlg.SetVisible( LSN_WT_SEQ_TEXT + WEM::LSN_SQT_PRE_FADE, ssState.bLooping );
			dDlg.SetVisible( LSN_WT_SEQ_TEXT + WEM::LSN_SQT_FADE, ssState.bLooping );
			dDlg.SetEnabled( LSN_WT_FIND_LOOPS, ssState.bHasMetadata );
			dDlg.SetText( LSN_WT_DESCRIPTION, Loc( ssState.sDescription.c_str() ) );
			if ( auto * pcDesc = dDlg.Find( LSN_WT_DESCRIPTION ) ) { pcDesc->i32Color = ssState.bWarning ? LSN_WARNING_COLOR : -1; }

			dDlg.SetText( LSN_WT_SET_TITLE, wemModel.SettingsTitle() );
			for ( int I = 0; I < WEM::LSN_STT_TOTAL; ++I ) {
				aSetText( LSN_WT_SET_TEXT + I, WEM::ToUtf8( tShown.wsSetText[I] ) );
				dDlg.SetEnabled( LSN_WT_SET_TEXT + I, wemModel.SetTextEnabled( WEM::LSN_SET_TEXTS( I ) ) );
			}
			for ( int I = 0; I < WEM::LSN_STC_TOTAL; ++I ) {
				if ( auto * pcCombo = dDlg.Find( LSN_WT_SET_COMBO + I ) ) {
					const int32_t i32Sel = tShown.i32SetCombo[I];
					dDlg.SetItems( LSN_WT_SET_COMBO + I, pcCombo->vItems, (i32Sel >= 0 && size_t( i32Sel ) < pcCombo->vItems.size()) ? int( i32Sel ) : -1 );
				}
			}
			for ( int I = 0; I < WEM::LSN_STK_TOTAL; ++I ) { aSetCheck( LSN_WT_SET_CHECK + I, tShown.i8SetCheck[I] ); }

			for ( int I = 0; I < WEM::LSN_OT_TOTAL; ++I ) { aSetText( LSN_WT_OUT_TEXT + I, wemModel.OutText( WEM::LSN_OUT_TEXTS( I ) ) ); }
			for ( int I = 0; I < WEM::LSN_OC_TOTAL; ++I ) {
				if ( auto * pcCombo = dDlg.Find( LSN_WT_OUT_COMBO + I ) ) {
					const int32_t i32Sel = wemModel.OutCombo( WEM::LSN_OUT_COMBOS( I ) );
					dDlg.SetItems( LSN_WT_OUT_COMBO + I, pcCombo->vItems, (i32Sel >= 0 && size_t( i32Sel ) < pcCombo->vItems.size()) ? int( i32Sel ) : -1 );
				}
				dDlg.SetEnabled( LSN_WT_OUT_COMBO + I, wemModel.OutComboEnabled( WEM::LSN_OUT_COMBOS( I ) ) );
			}
			for ( int I = 0; I < WEM::LSN_OK_TOTAL; ++I ) { dDlg.SetChecked( LSN_WT_OUT_CHECK + I, wemModel.OutCheck( WEM::LSN_OUT_CHECKS( I ) ) ); }
			dDlg.SetEnabled( LSN_WT_OUT_CHECK + WEM::LSN_OK_DITHER, wemModel.DitherEnabled() );
			dDlg.SetEnabled( LSN_WT_OUT_TEXT + WEM::LSN_OT_MAINS_VOL, wemModel.OutCheck( WEM::LSN_OK_MAINS ) );
			dDlg.SetEnabled( LSN_WT_OUT_TEXT + WEM::LSN_OT_NOISE_VOL, wemModel.OutCheck( WEM::LSN_OK_NOISE ) );
			const WEM::LSN_VOLUME_MODES vmMode = wemModel.VolumeMode();
			const WEM::LSN_OUT_TEXTS otVolumes[3] = { WEM::LSN_OT_ABSOLUTE, WEM::LSN_OT_NORMALIZE, WEM::LSN_OT_LOUDNESS };
			for ( int I = 0; I < 3; ++I ) {
				dDlg.SetChecked( LSN_WT_VOL_MODE + I, vmMode == WEM::LSN_VOLUME_MODES( I ) );
				dDlg.SetEnabled( LSN_WT_OUT_TEXT + otVolumes[I], vmMode == WEM::LSN_VOLUME_MODES( I ) );
			}
			dDlg.Dirty();
		};
		auto aBuildList = [&]( bool _bScroll ) {
			auto * pcFiles = dDlg.Find( LSN_WT_FILES );
			if ( !pcFiles ) { return; }
			const auto & vSelected = wemModel.Selection();
			vListRows.clear();
			std::vector<std::string> vItems;
			pcFiles->vMarked.clear();
			int iFirst = -1;
			for ( size_t I = 0; I < vRows.size(); ++I ) {
				const auto & frRow = vRows[I];
				const bool bExpanded = sExpanded.count( frRow.ui32Id ) != 0;
				std::string sRow = frRow.vExtensions.size() ? (bExpanded ? "[-] " : "[+] ") : "    ";
				vItems.push_back( sRow + frRow.sName + "\t" + frRow.sDetails );
				vListRows.push_back( { I, -1 } );
				const bool bSel = std::find( vSelected.begin(), vSelected.end(), frRow.ui32Id ) != vSelected.end();
				pcFiles->vMarked.push_back( bSel ? 1 : 0 );
				if ( bSel && iFirst < 0 ) { iFirst = int( vItems.size() ) - 1; }
				if ( !bExpanded ) { continue; }
				for ( size_t J = 0; J < frRow.vExtensions.size(); ++J ) {
					vItems.push_back( "        " + frRow.vExtensions[J].first + "\t" + frRow.vExtensions[J].second );
					vListRows.push_back( { I, int( J ) } );
					pcFiles->vMarked.push_back( 0 );
				}
			}
			pcFiles->vItems = vItems;
			if ( pcFiles->iSel >= int( vItems.size() ) ) { pcFiles->iSel = iFirst; }
			const int iRowH = fFont.Height() + 4;
			const int iVisibleRows = std::max( (pcFiles->iH - 2 - iRowH) / iRowH, 1 );
			if ( _bScroll && iFirst >= 0 && (iFirst < pcFiles->iScroll || iFirst >= pcFiles->iScroll + iVisibleRows) ) { pcFiles->iScroll = iFirst; }
			pcFiles->iScroll = std::clamp( pcFiles->iScroll, 0, std::max( int( vItems.size() ) - iVisibleRows, 0 ) );
			dDlg.Dirty();
		};
		auto aReloadFiles = [&]() {
			vRows = wemModel.FileRows();
			aBuildList( true );
			aRefresh();
		};
		auto aSyncSelection = [&]() {
			const auto * pcFiles = dDlg.Find( LSN_WT_FILES );
			if ( !pcFiles ) { return; }
			std::vector<uint32_t> vIds;
			for ( size_t I = 0; I < vListRows.size() && I < pcFiles->vMarked.size(); ++I ) {
				if ( !pcFiles->vMarked[I] ) { continue; }
				const uint32_t ui32Id = vRows[vListRows[I].sRow].ui32Id;
				if ( std::find( vIds.begin(), vIds.end(), ui32Id ) == vIds.end() ) { vIds.push_back( ui32Id ); }
			}
			wemModel.SetSelection( vIds );
			aRefresh();
		};
		auto aAnyTrack = [&]( bool _bSelectedOnly, bool _bExpanded ) {
			const auto & vSelected = wemModel.Selection();
			for ( const auto & frRow : vRows ) {
				if ( frRow.vExtensions.empty() ) { continue; }
				if ( _bSelectedOnly && std::find( vSelected.begin(), vSelected.end(), frRow.ui32Id ) == vSelected.end() ) { continue; }
				if ( (sExpanded.count( frRow.ui32Id ) != 0) == _bExpanded ) { return true; }
			}
			return false;
		};
		auto aSelectPage = [&]( int _iPage ) {
			if ( auto * pcTabs = dDlg.Find( LSN_WT_TABS ) ) {
				pcTabs->iSel = _iPage;
				dDlg.Dirty();
			}
		};
		auto aAddWavFiles = [&]() {
			if ( !_cContext.fOpenFiles ) { return; }
			const std::vector<std::string> vFiles = _cContext.fOpenFiles( Loc( CPortableStrings::m_pcWeAddWav ), "WAV", "*.wav *.WAV", wemModel.LastWavFolder() );
			if ( vFiles.empty() ) { return; }
			const std::string sFailed = wemModel.AddWavFiles( vFiles );
			aReloadFiles();
			if ( sFailed.size() ) { ShowMessage( _cContext, dDlg.Wnd(), CPortableStrings::m_pcError, std::string( CPortableStrings::m_pcFailedToOpenFile ) + "\n\n" + sFailed ); }
		};
		auto aAddMetadata = [&]() {
			const std::string sWav = wemModel.FirstSelectedPath();
			if ( sWav.empty() || !_cContext.fOpenFile ) { return; }
			const std::string sFile = _cContext.fOpenFile( Loc( CPortableStrings::m_pcWeAddMetadata ) + ":  " + NameOf( sWav ), "TXT", "*.txt *.TXT", FolderOf( sWav ) );
			if ( sFile.empty() ) { return; }
			if ( !wemModel.SetMetadata( sFile ) ) {
				ShowMessage( _cContext, dDlg.Wnd(), CPortableStrings::m_pcError, CPortableStrings::m_pcWeAddMetaFailed );
				return;
			}
			aRefresh();
		};
		auto aLoadProject = [&]() {
			if ( !_cContext.fOpenFile ) { return; }
			const std::string sPath = _cContext.fOpenFile( Loc( CPortableStrings::m_pcWeLoad ), "BWAV", "*.bwav *.BWAV", wemModel.LastProjectsFolder() );
			if ( sPath.empty() ) { return; }
			wemModel.SetLastProjectsFolder( FolderOf( sPath ) );
			wemModel.SetLastProjectPath( sPath );
			LSN_WAV_EDITOR_WINDOW_OPTIONS wewoProject;
			std::string sError = WEM::ReadProject( sPath, wewoProject );
			if ( sError.size() ) {
				ShowMessage( _cContext, dDlg.Wnd(), CPortableStrings::m_pcError, sError );
				return;
			}
			if ( wemModel.TrackCount() && !AskYesNo( _cContext, dDlg.Wnd(), CPortableStrings::m_pcWeGenContinue, CPortableStrings::m_pcWeLoadVerify ) ) { return; }
			sError = wemModel.LoadProject( wewoProject );
			sExpanded.clear();
			aReloadFiles();
			if ( sError.size() ) { ShowMessage( _cContext, dDlg.Wnd(), CPortableStrings::m_pcError, sError ); }
		};
		auto aSaveProject = [&]() {
			if ( !_cContext.fSaveFile ) { return; }
			const std::string sPath = _cContext.fSaveFile( Loc( CPortableStrings::m_pcWeSave ), "BWAV", "*.bwav *.BWAV", wemModel.LastProjectsFolder(),
				wemModel.LastProjectName().size() ? wemModel.LastProjectName() + ".bwav" : std::string() );
			if ( sPath.empty() ) { return; }
			const std::string sError = wemModel.SaveProject( WithExtension( sPath, ".bwav" ) );
			if ( sError.size() ) { ShowMessage( _cContext, dDlg.Wnd(), CPortableStrings::m_pcError, sError ); }
		};
		auto aSaveCharacteristics = [&]() {
			if ( !_cContext.fSaveFile ) { return; }
			std::error_code ecErr;
			std::filesystem::create_directories( wemModel.CharacteristicsFolder(), ecErr );
			const std::u8string u8Folder = wemModel.CharacteristicsFolder().u8string();
			const std::string sPath = _cContext.fSaveFile( Loc( CPortableStrings::m_pcWeSave ), "BWC", "*.bwc *.BWC", std::string( u8Folder.begin(), u8Folder.end() ), std::string() );
			if ( sPath.empty() ) { return; }
			const std::string sError = wemModel.SaveCharacteristics( WithExtension( sPath, ".bwc" ) );
			if ( sError.size() ) { ShowMessage( _cContext, dDlg.Wnd(), CPortableStrings::m_pcError, sError ); }
		};
		auto aLoadCharacteristics = [&]() {
			if ( !_cContext.fOpenFile ) { return; }
			std::error_code ecErr;
			std::string sFolder;
			if ( std::filesystem::is_directory( wemModel.CharacteristicsFolder(), ecErr ) ) {
				const std::u8string u8Folder = wemModel.CharacteristicsFolder().u8string();
				sFolder.assign( u8Folder.begin(), u8Folder.end() );
			}
			const std::string sPath = _cContext.fOpenFile( Loc( CPortableStrings::m_pcWeLoad ), "BWC", "*.bwc *.BWC", sFolder );
			if ( sPath.empty() ) { return; }
			const std::string sError = wemModel.LoadCharacteristics( sPath );
			aRefresh();
			if ( sError.size() ) { ShowMessage( _cContext, dDlg.Wnd(), CPortableStrings::m_pcError, sError ); }
		};
		auto aBrowseOutputFolder = [&]() {
			if ( !_cContext.fPickFolder ) { return; }
			const std::string sFolder = _cContext.fPickFolder( Loc( CPortableStrings::m_pcWeBrowseOutputFolder ), wemModel.OutText( WEM::LSN_OT_FOLDER ) );
			if ( sFolder.empty() ) { return; }
			wemModel.SetOutText( WEM::LSN_OT_FOLDER, sFolder );
			dDlg.SetText( LSN_WT_OUT_TEXT + WEM::LSN_OT_FOLDER, sFolder );
			aRefresh();
		};
		auto aExportAll = [&]() {
			WEM::LSN_ERROR eError;
			if ( wemModel.Export( eError ) ) { return; }
			aReloadFiles();
			int iField = 0;
			switch ( eError.pPage ) {
				case WEM::LSN_P_SEQUENCING : {
					aSelectPage( 0 );
					if ( eError.i32Field >= 0 && eError.i32Field < WEM::LSN_SQT_TOTAL ) { iField = LSN_WT_SEQ_TEXT + eError.i32Field; }
					break;
				}
				case WEM::LSN_P_SETTINGS : {
					aSelectPage( 1 );
					if ( eError.i32Field >= 0 && eError.i32Field < WEM::LSN_STT_TOTAL ) { iField = LSN_WT_SET_TEXT + eError.i32Field; }
					break;
				}
				case WEM::LSN_P_OUTPUT : {
					aSelectPage( 2 );
					if ( eError.i32Field >= 0 && eError.i32Field < WEM::LSN_OT_TOTAL ) { iField = LSN_WT_OUT_TEXT + eError.i32Field; }
					break;
				}
				default : {}
			}
			ShowMessage( _cContext, dDlg.Wnd(), CPortableStrings::m_pcError, eError.sMessage );
			const auto * pcField = iField ? dDlg.Find( iField ) : nullptr;
			if ( pcField && pcField->bVisible && pcField->bEnabled ) { dDlg.SetFocus( iField, true ); }
		};
		auto aAction = [&]( int _iId ) {
			switch ( _iId ) {
				case LSN_WT_LOAD_PROJECT : { aLoadProject(); break; }
				case LSN_WT_SAVE_PROJECT : { aSaveProject(); break; }
				case LSN_WT_ADD_WAV : { aAddWavFiles(); break; }
				case LSN_WT_ADD_METADATA : { aAddMetadata(); break; }
				case LSN_WT_REMOVE : {
					wemModel.RemoveSelected();
					aReloadFiles();
					break;
				}
				case LSN_WT_MOVE_UP : {}							LSN_FALLTHROUGH
				case LSN_WT_MOVE_DOWN : {
					wemModel.MoveSelected( _iId == LSN_WT_MOVE_UP );
					aReloadFiles();
					break;
				}
				case LSN_WT_SELECT_ALL : {
					if ( auto * pcFiles = dDlg.Find( LSN_WT_FILES ) ) {
						pcFiles->vMarked.assign( pcFiles->vItems.size(), 1 );
						aSyncSelection();
					}
					break;
				}
				case LSN_WT_EXPAND_SELECTED : {}					LSN_FALLTHROUGH
				case LSN_WT_EXPAND_ALL : {}							LSN_FALLTHROUGH
				case LSN_WT_COLLAPSE_SELECTED : {}					LSN_FALLTHROUGH
				case LSN_WT_COLLAPSE_ALL : {
					const bool bExpand = _iId == LSN_WT_EXPAND_SELECTED || _iId == LSN_WT_EXPAND_ALL;
					const bool bSelectedOnly = _iId == LSN_WT_EXPAND_SELECTED || _iId == LSN_WT_COLLAPSE_SELECTED;
					const auto vSelected = wemModel.Selection();
					for ( const auto & frRow : vRows ) {
						if ( frRow.vExtensions.empty() ) { continue; }
						if ( bSelectedOnly && std::find( vSelected.begin(), vSelected.end(), frRow.ui32Id ) == vSelected.end() ) { continue; }
						if ( bExpand ) { sExpanded.insert( frRow.ui32Id ); }
						else { sExpanded.erase( frRow.ui32Id ); }
					}
					aBuildList( false );
					break;
				}
				case LSN_WT_FIND_LOOPS : {
					if ( !wemModel.SequencingState().bHasMetadata ) { break; }
					if ( FindLoops( _cContext, dDlg.Wnd(), wemModel ) ) {
						dDlg.SetFocus( LSN_WT_FIND_LOOPS );
						aRefresh();
					}
					break;
				}
				case LSN_WT_SAVE_CHAR : { aSaveCharacteristics(); break; }
				case LSN_WT_LOAD_CHAR : { aLoadCharacteristics(); break; }
				case LSN_WT_APPLY_TO_ALL : {
					wemModel.ApplyToAll();
					aRefresh();
					break;
				}
				case LSN_WT_BROWSE : { aBrowseOutputFolder(); break; }
				case LSN_WT_EXPORT : { aExportAll(); break; }
				case LSN_WT_CLOSE : { dDlg.End( 0 ); break; }
				default : {}
			}
		};

		dDlg.fAppIdle = _cContext.fAppIdle;
		dDlg.fOther = _cContext.fOther;
		dDlg.fShouldEnd = _cContext.fShouldEnd;
		dDlg.bPassInput = _cContext.bModeless;
		dDlg.fClose = [&]() { dDlg.End( 0 ); };
		dDlg.fContext = [&]( int _iId, int _iX, int _iY ) {
			if ( _iId != LSN_WT_FILES ) { return; }
			auto * pcFiles = dDlg.Find( LSN_WT_FILES );
			if ( !pcFiles ) { return; }
			const int iRowH = fFont.Height() + 4;
			const int iRowY = _iY - pcFiles->iY - 1 - iRowH;
			const int iRow = (iRowY >= 0) ? pcFiles->iScroll + iRowY / iRowH : -1;
			if ( iRow >= 0 && iRow < int( vListRows.size() ) && (size_t( iRow ) >= pcFiles->vMarked.size() || !pcFiles->vMarked[size_t( iRow )]) ) {
				pcFiles->vMarked.assign( vListRows.size(), 0 );
				pcFiles->vMarked[size_t( iRow )] = 1;
				pcFiles->iSel = iRow;
				pcFiles->iAnchor = iRow;
				aSyncSelection();
			}
			auto aItem = []( const char * _pcText, uint32_t _ui32Id, bool _bEnabled ) {
				LSN_MENU_ITEM miItem;
				miItem.sText = Loc( _pcText );
				miItem.ui32Id = _ui32Id;
				miItem.bEnabled = _bEnabled;
				return miItem;
			};
			LSN_MENU_ITEM miSep;
			miSep.bSeparator = true;
			const bool bSelected = !wemModel.Selection().empty();
			const bool bHasItems = !vRows.empty();
			const std::vector<LSN_MENU_ITEM> vMenu = {
				aItem( CPortableStrings::m_pcWeAddWav, LSN_WT_ADD_WAV, true ),
				aItem( CPortableStrings::m_pcWeAddMetadata, LSN_WT_ADD_METADATA, bSelected && bHasItems ),
				aItem( CPortableStrings::m_pcWeRemove, LSN_WT_REMOVE, bSelected && bHasItems ),
				aItem( CPortableStrings::m_pcWeMoveUp, LSN_WT_MOVE_UP, bSelected && bHasItems ),
				aItem( CPortableStrings::m_pcWeMoveDown, LSN_WT_MOVE_DOWN, bSelected && bHasItems ),
				miSep,
				aItem( CPortableStrings::m_pcWeSelectAll, LSN_WT_SELECT_ALL, bHasItems ),
				miSep,
				aItem( CPortableStrings::m_pcPatchExpandSelected, LSN_WT_EXPAND_SELECTED, aAnyTrack( true, false ) ),
				aItem( CPortableStrings::m_pcPatchExpandAll, LSN_WT_EXPAND_ALL, aAnyTrack( false, false ) ),
				aItem( CPortableStrings::m_pcPatchCollapseSelected, LSN_WT_COLLAPSE_SELECTED, aAnyTrack( true, true ) ),
				aItem( CPortableStrings::m_pcPatchCollapseAll, LSN_WT_COLLAPSE_ALL, aAnyTrack( false, true ) ),
			};
			const uint32_t ui32Choice = dDlg.Popup( vMenu, _iX, _iY );
			if ( ui32Choice ) { aAction( int( ui32Choice ) ); }
		};
		dDlg.fCommand = [&]( int _iId, CLinuxDialog::LSN_EVENT _eEvent ) {
			const auto * pcCtrl = dDlg.Find( _iId );
			if ( _iId >= LSN_WT_SEQ_TEXT && _iId < LSN_WT_SEQ_TEXT + WEM::LSN_SQT_TOTAL ) {
				if ( _eEvent == CLinuxDialog::LSN_E_CHANGE && pcCtrl ) {
					wemModel.SetSeqText( WEM::LSN_SEQ_TEXTS( _iId - LSN_WT_SEQ_TEXT ), pcCtrl->sText );
					aRefresh();
				}
				return;
			}
			if ( _iId >= LSN_WT_SET_TEXT && _iId < LSN_WT_SET_TEXT + WEM::LSN_STT_TOTAL ) {
				if ( _eEvent == CLinuxDialog::LSN_E_CHANGE && pcCtrl ) {
					wemModel.SetSetText( WEM::LSN_SET_TEXTS( _iId - LSN_WT_SET_TEXT ), pcCtrl->sText );
					aRefresh();
				}
				return;
			}
			if ( _iId >= LSN_WT_OUT_TEXT && _iId < LSN_WT_OUT_TEXT + WEM::LSN_OT_TOTAL ) {
				if ( _eEvent == CLinuxDialog::LSN_E_CHANGE && pcCtrl ) {
					wemModel.SetOutText( WEM::LSN_OUT_TEXTS( _iId - LSN_WT_OUT_TEXT ), pcCtrl->sText );
					aRefresh();
				}
				return;
			}
			if ( _iId >= LSN_WT_SEQ_COMBO && _iId < LSN_WT_SEQ_COMBO + WEM::LSN_SQC_TOTAL ) {
				if ( pcCtrl && pcCtrl->iSel >= 0 ) {
					wemModel.SetSeqCombo( WEM::LSN_SEQ_COMBOS( _iId - LSN_WT_SEQ_COMBO ), int32_t( pcCtrl->iSel ) );
					aRefresh();
				}
				return;
			}
			if ( _iId >= LSN_WT_SET_COMBO && _iId < LSN_WT_SET_COMBO + WEM::LSN_STC_TOTAL ) {
				if ( pcCtrl ) {
					wemModel.SetSetCombo( WEM::LSN_SET_COMBOS( _iId - LSN_WT_SET_COMBO ), int32_t( pcCtrl->iSel ) );
					aRefresh();
				}
				return;
			}
			if ( _iId >= LSN_WT_SET_CHECK && _iId < LSN_WT_SET_CHECK + WEM::LSN_STK_TOTAL ) {
				if ( pcCtrl ) {
					wemModel.SetSetCheck( WEM::LSN_SET_CHECKS( _iId - LSN_WT_SET_CHECK ), pcCtrl->bChecked );
					aRefresh();
				}
				return;
			}
			if ( _iId >= LSN_WT_OUT_COMBO && _iId < LSN_WT_OUT_COMBO + WEM::LSN_OC_TOTAL ) {
				if ( pcCtrl ) {
					wemModel.SetOutCombo( WEM::LSN_OUT_COMBOS( _iId - LSN_WT_OUT_COMBO ), int32_t( pcCtrl->iSel ) );
					aRefresh();
				}
				return;
			}
			if ( _iId >= LSN_WT_OUT_CHECK && _iId < LSN_WT_OUT_CHECK + WEM::LSN_OK_TOTAL ) {
				if ( pcCtrl ) {
					wemModel.SetOutCheck( WEM::LSN_OUT_CHECKS( _iId - LSN_WT_OUT_CHECK ), pcCtrl->bChecked );
					aRefresh();
				}
				return;
			}
			if ( _iId >= LSN_WT_START_MOD && _iId < LSN_WT_START_MOD + 3 ) {
				wemModel.SetStartMod( LSN_START_STOP_TIME( _iId - LSN_WT_START_MOD ) );
				aRefresh();
				return;
			}
			if ( _iId >= LSN_WT_STOP_MOD && _iId < LSN_WT_STOP_MOD + 3 ) {
				wemModel.SetStopMod( LSN_START_STOP_TIME( _iId - LSN_WT_STOP_MOD ) );
				aRefresh();
				return;
			}
			if ( _iId >= LSN_WT_VOL_MODE && _iId < LSN_WT_VOL_MODE + 3 ) {
				wemModel.SetVolumeMode( WEM::LSN_VOLUME_MODES( _iId - LSN_WT_VOL_MODE ) );
				aRefresh();
				return;
			}
			if ( _iId > LSN_WT_TOOLBAR && _iId < LSN_WT_START_MOD ) {
				aAction( _iId - LSN_WT_TOOLBAR );
				return;
			}
			switch ( _iId ) {
				case LSN_WT_LOOP : {}								LSN_FALLTHROUGH
				case LSN_WT_ONE_SHOT : {
					wemModel.SetLoop( _iId == LSN_WT_LOOP );
					aRefresh();
					break;
				}
				case LSN_WT_TABS : { break; }
				case LSN_WT_FILES : {
					if ( !pcCtrl ) { break; }
					const int iRow = pcCtrl->iSel;
					if ( iRow >= 0 && size_t( iRow ) < vListRows.size() && vListRows[size_t( iRow )].iExtension < 0 ) {
						const auto & frRow = vRows[vListRows[size_t( iRow )].sRow];
						const int iToggleW = 4 + fFont.TextWidth( "[-] " );
						if ( frRow.vExtensions.size() && pcCtrl->iClickX < iToggleW ) {
							aSyncSelection();
							if ( sExpanded.count( frRow.ui32Id ) ) { sExpanded.erase( frRow.ui32Id ); }
							else { sExpanded.insert( frRow.ui32Id ); }
							aBuildList( false );
							break;
						}
					}
					aSyncSelection();
					break;
				}
				default : {
					if ( _eEvent == CLinuxDialog::LSN_E_CLICK ) { aAction( _iId ); }
				}
			}
		};
		aReloadFiles();
		dDlg.SetFocus( LSN_WT_FILES );
		dDlg.Create( _cContext.wParent, Loc( CPortableStrings::m_pcWeWavEditor ), iW, iH );
		dDlg.Run();
		_wewoOptions = wemModel.WindowOptions();
	}

}

#endif
