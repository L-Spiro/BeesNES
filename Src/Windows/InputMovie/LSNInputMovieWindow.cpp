#ifdef LSN_USE_WINDOWS

/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The Play Input Movie dialog.
 */

#include "LSNInputMovieWindow.h"
#include "../../Localization/LSNLocalization.h"
#include "../../Utilities/LSNUtilities.h"

#include <CheckButton/LSWCheckButton.h>
#include <ComboBox/LSWComboBox.h>

#include <commdlg.h>
#include <cwchar>
#include <filesystem>
#include <format>
#include <shellapi.h>


namespace lsn {

	CInputMovieWindow::CInputMovieWindow( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		lsw::CMainWindow( _wlLayout, _pwParent, _bCreateWidget, _hMenu, _ui64Data ),
		m_pimdData( reinterpret_cast<CInputMovieWindowLayout::LSN_INPUT_MOVIE_DATA *>(_ui64Data) ) {
	}

	// == Functions.
	/**
	 * The WM_INITDIALOG handler.
	 *
	 * \return Returns an LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CInputMovieWindow::InitDialog() {
		Parent::InitDialog();
		if ( !m_pimdData || !m_pimdData->pimoOptions || !m_pimdData->pwsPath || !m_pimdData->pimMovie ) { return LSW_H_CONTINUE; }
		m_bUpdating = true;
		const LSN_INPUT_MOVIE_OPTIONS & imoOptions = (*m_pimdData->pimoOptions);

		lsw::CComboBox * pcbCombo = reinterpret_cast<lsw::CComboBox *>(FindChild( Layout::LSN_IMWI_START_COMBO ));
		if ( pcbCombo ) {
			const CWinUtilities::LSN_COMBO_ENTRY ceEntries[] = {
				{ LSN_LSTR( LSN_IM_FROM_POWER_ON ),			1 },
				{ LSN_LSTR( LSN_IM_FROM_CURRENT ),			0 },
			};
			CWinUtilities::FillComboBox( pcbCombo, ceEntries, std::size( ceEntries ), imoOptions.bFromPowerOn ? 1 : 0, 1 );
		}
		pcbCombo = reinterpret_cast<lsw::CComboBox *>(FindChild( Layout::LSN_IMWI_RAM_COMBO ));
		if ( pcbCombo ) {
			const CWinUtilities::LSN_COMBO_ENTRY ceEntries[] = {
				{ LSN_LSTR( LSN_IM_RAM_FCEUX ),				CInputMovie::LSN_RP_FCEUX },
				{ LSN_LSTR( LSN_IM_RAM_FCEUX_INVERTED ),	CInputMovie::LSN_RP_FCEUX_INVERTED },
				{ LSN_LSTR( LSN_IM_RAM_ZEROS ),				CInputMovie::LSN_RP_ZEROS },
				{ LSN_LSTR( LSN_IM_RAM_ONES ),				CInputMovie::LSN_RP_ONES },
				{ LSN_LSTR( LSN_IM_RAM_RANDOM ),			CInputMovie::LSN_RP_RANDOM },
				{ LSN_LSTR( LSN_IM_RAM_CUSTOM ),			CInputMovie::LSN_RP_CUSTOM },
				{ LSN_LSTR( LSN_IM_RAM_EMULATOR ),			CInputMovie::LSN_RP_EMULATOR },
			};
			CWinUtilities::FillComboBox( pcbCombo, ceEntries, std::size( ceEntries ), imoOptions.rpRamPattern, CInputMovie::LSN_RP_FCEUX );
			pcbCombo->AutoSetMinListWidth();
		}
		SetText( Layout::LSN_IMWI_PATTERN_EDIT, PatternText( imoOptions.vCustomPattern ) );
		SetText( Layout::LSN_IMWI_OFFSET_EDIT, imoOptions.i32FrameOffset ? std::to_wstring( imoOptions.i32FrameOffset ) : std::wstring() );
		CWidget * pwWidget = FindChild( Layout::LSN_IMWI_PATTERN_EDIT );
		if ( pwWidget ) { ::SendMessageW( pwWidget->Wnd(), EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(LSN_LSTR( LSN_IM_PATTERN_CUE )) ); }
		pwWidget = FindChild( Layout::LSN_IMWI_OFFSET_EDIT );
		if ( pwWidget ) { ::SendMessageW( pwWidget->Wnd(), EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(LSN_LSTR( LSN_IM_OFFSET_CUE )) ); }
		lsw::CCheckButton * pcbCheck = reinterpret_cast<lsw::CCheckButton *>(FindChild( Layout::LSN_IMWI_RECORD_CHECK ));
		if ( pcbCheck ) { pcbCheck->SetCheck( imoOptions.bRecordVideo ? TRUE : FALSE ); }

		SetText( Layout::LSN_IMWI_FILE_EDIT, (*m_pimdData->pwsPath) );
		if ( !m_pimdData->pwsPath->empty() ) { LoadMovie( (*m_pimdData->pwsPath), false ); }
		m_bUpdating = false;
		Update();
		return LSW_H_CONTINUE;
	}

	/**
	 * The WM_CLOSE handler.
	 *
	 * \return Returns an LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CInputMovieWindow::Close() {
		::EndDialog( Wnd(), 0 );
		return LSW_H_HANDLED;
	}

	/**
	 * Handles the WM_COMMAND message.
	 *
	 * \param _wCtrlCode 0 = from menu, 1 = from accelerator, otherwise it is a Control-defined notification code.
	 * \param _wId The ID of the control if _wCtrlCode is not 0 or 1.
	 * \param _pwSrc The source control if _wCtrlCode is not 0 or 1.
	 * \return Returns an LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CInputMovieWindow::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		if ( m_bUpdating ) { return LSW_H_CONTINUE; }
		switch ( _wId ) {
			case Layout::LSN_IMWI_PLAY : {
				SaveAndClose();
				return LSW_H_HANDLED;
			}
			case Layout::LSN_IMWI_CANCEL : {
				return Close();
			}
			case Layout::LSN_IMWI_FILE_BUTTON : {
				Browse();
				break;
			}
			case Layout::LSN_IMWI_FIND : {
				::ShellExecuteW( Wnd(), L"open", CInputMovieWindowLayout::TasVideosUrl(), nullptr, nullptr, SW_SHOWNORMAL );
				break;
			}
			case Layout::LSN_IMWI_FILE_EDIT : {
				if ( _wCtrlCode == EN_KILLFOCUS ) {
					std::wstring wsPath = Text( Layout::LSN_IMWI_FILE_EDIT );
					if ( !wsPath.empty() && wsPath != m_wsLoaded ) { LoadMovie( wsPath, true ); }
				}
				break;
			}
		}
		Update();
		return LSW_H_CONTINUE;
	}

	/**
	 * Handles WM_COMMAND from a menu.
	 *
	 * \param _wId The menu command identifier.
	 * \return Returns a LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CInputMovieWindow::MenuCommand( WORD _wId ) {
		switch ( _wId ) {
			case IDCANCEL : {}													LSN_FALLTHROUGH
			case Layout::LSN_IMWI_CANCEL : {
				return Close();
			}
		}
		return Parent::MenuCommand( _wId );
	}

	/**
	 * Gets the message for a movie that failed to load.
	 *
	 * \param _eError The error.
	 * \return Returns the message.
	 */
	const wchar_t * CInputMovieWindow::ErrorText( CInputMovie::LSN_ERRORS _eError ) {
		switch ( _eError ) {
			case CInputMovie::LSN_E_OPEN : { return LSN_LSTR( LSN_IM_E_OPEN ); }
			case CInputMovie::LSN_E_UNKNOWN_FORMAT : { return LSN_LSTR( LSN_IM_E_UNKNOWN_FORMAT ); }
			case CInputMovie::LSN_E_BAD_FILE : { return LSN_LSTR( LSN_IM_E_BAD_FILE ); }
			case CInputMovie::LSN_E_NO_FRAMES : { return LSN_LSTR( LSN_IM_E_NO_FRAMES ); }
			case CInputMovie::LSN_E_SAVESTATE : { return LSN_LSTR( LSN_IM_E_SAVESTATE ); }
			case CInputMovie::LSN_E_BINARY : { return LSN_LSTR( LSN_IM_E_BINARY ); }
			case CInputMovie::LSN_E_CONSOLE : { return LSN_LSTR( LSN_IM_E_CONSOLE ); }
			case CInputMovie::LSN_E_DEVICE : { return LSN_LSTR( LSN_IM_E_DEVICE ); }
			case CInputMovie::LSN_E_FDS : { return LSN_LSTR( LSN_IM_E_FDS ); }
			case CInputMovie::LSN_E_FCM_VERSION : { return LSN_LSTR( LSN_IM_E_FCM_VERSION ); }
			case CInputMovie::LSN_E_OUT_OF_MEMORY : { return LSN_LSTR( LSN_OUT_OF_MEMORY ); }
			default : { return L""; }
		}
	}

	/**
	 * Loads a movie and shows what it is (or why it could not be loaded).
	 *
	 * \param _wsPath The path of the movie.
	 * \param _bApplyDefaults If true, the RAM pattern of the emulator that made the movie is selected.
	 */
	void CInputMovieWindow::LoadMovie( const std::wstring &_wsPath, bool _bApplyDefaults ) {
		try {
			m_wsLoaded = _wsPath;
			m_eLoadError = m_imMovie.LoadFromFile( std::u16string( reinterpret_cast<const char16_t *>(_wsPath.c_str()) ) );
			if ( m_eLoadError != CInputMovie::LSN_E_NONE ) {
				SetText( Layout::LSN_IMWI_INFO_LABEL, ErrorText( m_eLoadError ) );
				return;
			}
			std::string sInfo = m_imMovie.InfoText();
			std::u16string u16Info = CUtilities::Utf8ToUtf16( reinterpret_cast<const char8_t *>(sInfo.c_str()) );
			std::wstring wsInfo;
			for ( char16_t cThis : u16Info ) {
				if ( cThis == u'\n' ) { wsInfo += L"\r\n"; }
				else { wsInfo += wchar_t( cThis ); }
			}
			SetText( Layout::LSN_IMWI_INFO_LABEL, wsInfo );
			if ( _bApplyDefaults ) {
				lsw::CComboBox * pcbCombo = reinterpret_cast<lsw::CComboBox *>(FindChild( Layout::LSN_IMWI_RAM_COMBO ));
				bool bOld = m_bUpdating;
				m_bUpdating = true;
				if ( pcbCombo ) { pcbCombo->SetCurSelByItemData( LPARAM( m_imMovie.RamPattern() ) ); }
				if ( m_imMovie.RamPattern() == CInputMovie::LSN_RP_CUSTOM ) {
					SetText( Layout::LSN_IMWI_PATTERN_EDIT, PatternText( m_imMovie.CustomRamPattern() ) );
				}
				m_bUpdating = bOld;
			}
		}
		catch ( ... ) {
			m_eLoadError = CInputMovie::LSN_E_OUT_OF_MEMORY;
			SetText( Layout::LSN_IMWI_INFO_LABEL, LSN_LSTR( LSN_OUT_OF_MEMORY ) );
		}
	}

	/**
	 * Asks for a movie file.
	 */
	void CInputMovieWindow::Browse() {
		try {
			OPENFILENAMEW ofnOpenFile = { sizeof( ofnOpenFile ) };
			std::wstring wsFileName;
			wsFileName.resize( 0xFFFF + 2 );
			std::wstring wsInitialDir;
			std::wstring wsCur = Text( Layout::LSN_IMWI_FILE_EDIT );
			if ( !wsCur.empty() ) { wsInitialDir = std::filesystem::path( wsCur ).parent_path().wstring(); }
			if ( wsInitialDir.empty() && m_pimdData && m_pimdData->pwsFolder ) { wsInitialDir = (*m_pimdData->pwsFolder); }

			std::wstring wsFilter = std::wstring( LSN_LSTR( LSN_IM_FILE_TYPES ), std::size( LSN_LSTR( LSN_IM_FILE_TYPES ) ) - 1 );
			ofnOpenFile.hwndOwner = Wnd();
			ofnOpenFile.lpstrFilter = wsFilter.c_str();
			ofnOpenFile.lpstrFile = wsFileName.data();
			ofnOpenFile.nMaxFile = DWORD( wsFileName.size() );
			ofnOpenFile.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
			ofnOpenFile.lpstrInitialDir = wsInitialDir.empty() ? nullptr : wsInitialDir.c_str();

			if ( ::GetOpenFileNameW( &ofnOpenFile ) ) {
				std::wstring wsPath = ofnOpenFile.lpstrFile;
				if ( m_pimdData && m_pimdData->pwsFolder ) { (*m_pimdData->pwsFolder) = std::filesystem::path( wsPath ).parent_path().wstring(); }
				SetText( Layout::LSN_IMWI_FILE_EDIT, wsPath );
				LoadMovie( wsPath, true );
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Enables and disables controls according to the choices.
	 */
	void CInputMovieWindow::Update() {
		const bool bPowerOn = ComboValue( Layout::LSN_IMWI_START_COMBO, 1 ) != 0;
		const bool bCustom = bPowerOn && ComboValue( Layout::LSN_IMWI_RAM_COMBO, CInputMovie::LSN_RP_FCEUX ) == CInputMovie::LSN_RP_CUSTOM;
		const struct {
			WORD											wId;
			bool											bEnabled;
		} cControls[] = {
			{ Layout::LSN_IMWI_RAM_LABEL, bPowerOn },
			{ Layout::LSN_IMWI_RAM_COMBO, bPowerOn },
			{ Layout::LSN_IMWI_PATTERN_LABEL, bCustom },
			{ Layout::LSN_IMWI_PATTERN_EDIT, bCustom },
		};
		for ( size_t I = 0; I < std::size( cControls ); ++I ) {
			CWidget * pwThis = FindChild( cControls[I].wId );
			if ( pwThis ) { pwThis->SetEnabled( cControls[I].bEnabled ); }
		}
	}

	/**
	 * Verifies the choices, copies them to the options, and closes the dialog.  If a choice is invalid, the error is shown instead.
	 */
	void CInputMovieWindow::SaveAndClose() {
		if ( !m_pimdData || !m_pimdData->pimoOptions || !m_pimdData->pwsPath || !m_pimdData->pimMovie ) {
			Close();
			return;
		}
		try {
			LSN_INPUT_MOVIE_OPTIONS imoNew = (*m_pimdData->pimoOptions);
			std::wstring wsPath = Text( Layout::LSN_IMWI_FILE_EDIT );
			if ( wsPath.empty() ) {
				Error( LSN_LSTR( LSN_IM_E_NO_FILE ), Layout::LSN_IMWI_FILE_EDIT );
				return;
			}
			if ( wsPath != m_wsLoaded || m_eLoadError != CInputMovie::LSN_E_NONE ) { LoadMovie( wsPath, false ); }
			if ( m_eLoadError != CInputMovie::LSN_E_NONE ) {
				Error( ErrorText( m_eLoadError ), Layout::LSN_IMWI_FILE_EDIT );
				return;
			}

			imoNew.bFromPowerOn = ComboValue( Layout::LSN_IMWI_START_COMBO, 1 ) != 0;
			imoNew.rpRamPattern = CInputMovie::LSN_RAM_PATTERN( ComboValue( Layout::LSN_IMWI_RAM_COMBO, CInputMovie::LSN_RP_FCEUX ) );
			std::wstring wsPattern = Text( Layout::LSN_IMWI_PATTERN_EDIT );
			std::u8string u8Pattern = CUtilities::Utf16ToUtf8( reinterpret_cast<const char16_t *>(wsPattern.c_str()) );
			std::vector<uint8_t> vPattern;
			const bool bPatternOk = CInputMovie::ParseRamPattern( std::string( u8Pattern.begin(), u8Pattern.end() ), vPattern );
			if ( imoNew.bFromPowerOn && imoNew.rpRamPattern == CInputMovie::LSN_RP_CUSTOM && !bPatternOk ) {
				Error( LSN_LSTR( LSN_IM_E_PATTERN ), Layout::LSN_IMWI_PATTERN_EDIT );
				return;
			}
			if ( bPatternOk ) { imoNew.vCustomPattern = vPattern; }

			std::wstring wsOffset = Text( Layout::LSN_IMWI_OFFSET_EDIT );
			int32_t i32Offset = 0;
			if ( !wsOffset.empty() ) {
				wchar_t * pwcEnd = nullptr;
				long lVal = std::wcstol( wsOffset.c_str(), &pwcEnd, 10 );
				while ( pwcEnd && (*pwcEnd) == L' ' ) { ++pwcEnd; }
				if ( !pwcEnd || (*pwcEnd) != L'\0' || lVal < -600 || lVal > 600 ) {
					Error( LSN_LSTR( LSN_IM_E_OFFSET ), Layout::LSN_IMWI_OFFSET_EDIT );
					return;
				}
				i32Offset = int32_t( lVal );
			}
			imoNew.i32FrameOffset = i32Offset;
			const lsw::CCheckButton * pcbCheck = reinterpret_cast<const lsw::CCheckButton *>(FindChild( Layout::LSN_IMWI_RECORD_CHECK ));
			imoNew.bRecordVideo = pcbCheck && pcbCheck->IsChecked();

			(*m_pimdData->pimoOptions) = std::move( imoNew );
			(*m_pimdData->pwsPath) = wsPath;
			if ( m_pimdData->pwsFolder ) { (*m_pimdData->pwsFolder) = std::filesystem::path( wsPath ).parent_path().wstring(); }
			(*m_pimdData->pimMovie) = std::move( m_imMovie );
			::EndDialog( Wnd(), 1 );
		}
		catch ( ... ) {
			Error( LSN_LSTR( LSN_OUT_OF_MEMORY ), 0 );
		}
	}

	/**
	 * Gets the parameter of the selected item of a combo box.
	 *
	 * \param _wId The ID of the combo box.
	 * \param _lpDefault The value to return if nothing is selected.
	 * \return Returns the parameter of the selected item.
	 */
	LPARAM CInputMovieWindow::ComboValue( WORD _wId, LPARAM _lpDefault ) const {
		const lsw::CComboBox * pcbCombo = reinterpret_cast<const lsw::CComboBox *>(FindChild( _wId ));
		if ( !pcbCombo || pcbCombo->GetCurSel() == CB_ERR ) { return _lpDefault; }
		return pcbCombo->GetCurSelItemData();
	}

	/**
	 * Gets the text of a control.
	 *
	 * \param _wId The ID of the control.
	 * \return Returns the text of the control.
	 */
	std::wstring CInputMovieWindow::Text( WORD _wId ) const {
		const CWidget * pwWidget = FindChild( _wId );
		if ( !pwWidget ) { return std::wstring(); }
		std::wstring wsRet = pwWidget->GetTextW();
		while ( !wsRet.empty() && (wsRet.back() == L' ' || wsRet.back() == L'\t') ) { wsRet.pop_back(); }
		size_t sStart = 0;
		while ( sStart < wsRet.size() && (wsRet[sStart] == L' ' || wsRet[sStart] == L'\t') ) { ++sStart; }
		if ( wsRet.size() >= sStart + 2 && wsRet[sStart] == L'"' && wsRet.back() == L'"' ) {
			return wsRet.substr( sStart + 1, wsRet.size() - sStart - 2 );
		}
		return wsRet.substr( sStart );
	}

	/**
	 * Sets the text of a control without reacting to its change notification.
	 *
	 * \param _wId The ID of the control.
	 * \param _wsText The text to set.
	 */
	void CInputMovieWindow::SetText( WORD _wId, const std::wstring &_wsText ) {
		CWidget * pwWidget = FindChild( _wId );
		if ( !pwWidget ) { return; }
		bool bOld = m_bUpdating;
		m_bUpdating = true;
		pwWidget->SetTextW( _wsText.c_str() );
		m_bUpdating = bOld;
	}

	/**
	 * Shows an error and moves the focus to the control at fault.
	 *
	 * \param _pwcText The error.
	 * \param _wId The ID of the control at fault, or 0.
	 */
	void CInputMovieWindow::Error( const wchar_t * _pwcText, WORD _wId ) {
		lsw::CBase::MessageBoxError( Wnd(), _pwcText, LSN_LSTR( LSN_IM_TITLE ) );
		if ( _wId ) {
			CWidget * pwWidget = FindChild( _wId );
			if ( pwWidget ) { pwWidget->SetFocus(); }
		}
	}

	/**
	 * Converts a RAM pattern to text (hexadecimal bytes separated by spaces).
	 *
	 * \param _vPattern The pattern.
	 * \return Returns the text.
	 */
	std::wstring CInputMovieWindow::PatternText( const std::vector<uint8_t> &_vPattern ) {
		std::wstring wsRet;
		try {
			for ( size_t I = 0; I < _vPattern.size(); ++I ) {
				if ( I ) { wsRet += L' '; }
				wsRet += std::format( L"{:02X}", _vPattern[I] );
			}
		}
		catch ( ... ) {}
		return wsRet;
	}

}	// namespace lsn

#endif	// #ifdef LSN_USE_WINDOWS
