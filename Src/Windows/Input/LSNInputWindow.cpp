#ifdef LSN_USE_WINDOWS

/**
 * Copyright L. Spiro 2023
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The input window.
 */

#include "LSNInputWindow.h"
#include "../../Localization/LSNLocalization.h"
#include "../Layout/LSNLayoutMacros.h"

#include <ListBox/LSWListBox.h>
#include <Tab/LSWTab.h>

#include <dbt.h>

#include "../../../resource.h"


namespace lsn {

	CInputWindow::CInputWindow( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		lsw::CMainWindow( _wlLayout, _pwParent, _bCreateWidget, _hMenu, _ui64Data ),
		m_poOptions( reinterpret_cast<LSN_CONTROLLER_SETUP_DATA *>(_ui64Data)->poOptions ),
		m_pmwMainWindow( reinterpret_cast<LSN_CONTROLLER_SETUP_DATA *>(_ui64Data)->pmwMainWindow ) {
	}

	// == Functions.
	/**
	 * The WM_INITDIALOG handler.
	 *
	 * \return Returns an LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CInputWindow::InitDialog() {
		Parent::InitDialog();

		SetIcons( reinterpret_cast<HICON>(::LoadImageW( CBase::GetModuleHandleW( nullptr ), MAKEINTRESOURCEW( IDI_JOYSTICK_16 ), IMAGE_ICON, 0, 0, LR_LOADTRANSPARENT )),
			reinterpret_cast<HICON>(::LoadImageW( CBase::GetModuleHandleW( nullptr ), MAKEINTRESOURCEW( IDI_JOYSTICK_32 ), IMAGE_ICON, 0, 0, LR_LOADTRANSPARENT )) );

		CTab * ptTab = static_cast<CTab *>(FindChild( Layout::LSN_IWI_TAB ));
		// Order of pushing them here determines the order in the window/list.
		CWidget * pwGlobal = CInputWindowLayout::CreateGlobalPage( this, (*m_poOptions), m_pmwMainWindow );
		CWidget * pwPerGame = CInputWindowLayout::CreatePerGamePage( this, (*m_poOptions), m_pmwMainWindow );
		/*CWidget * pwGlobal = Layout::CreateGlobalPage( ptTab, (*m_poOptions) );
		CWidget * pwPerGame = Layout::CreatePerGamePage( ptTab, (*m_poOptions) );*/
		m_vPages.push_back( static_cast<CInputPage *>(pwGlobal) );
		m_vPages.push_back( static_cast<CInputPage *>(pwPerGame) );

		if ( ptTab ) {
			ptTab->SetShowCloseBoxes( false );
			ptTab->SetWidthMode( CTab::LSW_TWM_FILL );
			TCITEMW tciItem = { 0 };
			tciItem.mask = TCIF_TEXT;
			for ( size_t I = 0; I < m_vPages.size(); ++I ) {
				std::wstring wsTitle = m_vPages[I]->GetName();
				tciItem.pszText = const_cast<LPWSTR>(wsTitle.c_str());
				ptTab->InsertItem( int( I ), &tciItem, m_vPages[I] );
			}
			ptTab->SetCheckable( 1 );

			ptTab->SetChecked( 1, !m_poOptions->ioThisGameInputOptions.bUseGlobal );
			if ( m_poOptions && !m_poOptions->ioThisGameInputOptions.bUseGlobal ) {
				ptTab->SetCurSel( 1 );
			}
			else {
				ptTab->SetCurSel( 0 );
			}

			LSW_RECT rPanelClient = pwGlobal->WindowRect();
			ptTab->AdjustRect( TRUE, &rPanelClient );
			LSW_RECT rWindow = ptTab->WindowRect();
			::MoveWindow( ptTab->Wnd(), rWindow.left, rWindow.top, rPanelClient.Width(), rPanelClient.Height(), FALSE );
		

			LSW_RECT rTab = ptTab->WindowRect();
			// Add the OK and Cancel buttons.
			CWidget * pwOkButton = FindChild( Layout::LSN_IWI_OK );
			CWidget * pwCancelButton = FindChild( Layout::LSN_IWI_CANCEL );
			LSW_RECT rTmp;
			rTmp.Zero();
			if ( pwOkButton ) {
				rTmp = pwOkButton->WindowRect();
				rTmp.MoveBy( -rTmp.left, -rTmp.top );
				rTmp.MoveBy( rTab.Width() - rTmp.Width() * 2 - LSN_LEFT_JUST * 2, rTab.Height() + 2 );
				::MoveWindow( pwOkButton->Wnd(), rTmp.left, rTmp.top, rTmp.Width(), rTmp.Height(), FALSE );
			}
			if ( pwCancelButton ) {
				rTmp = pwCancelButton->WindowRect();
				rTmp.MoveBy( -rTmp.left, -rTmp.top );
				rTmp.MoveBy( rTab.Width() - rTmp.Width() - LSN_LEFT_JUST, rTab.Height() + 2 );
				::MoveWindow( pwCancelButton->Wnd(), rTmp.left, rTmp.top, rTmp.Width(), rTmp.Height(), FALSE );
			}
			rTab.SetHeight( rTab.Height() + rTmp.Height() + 2 * 2 );
			::AdjustWindowRectEx( &rTab, GetStyle(), FALSE, GetStyleEx() );
			rWindow = WindowRect();
			::MoveWindow( Wnd(), rWindow.left, rWindow.top, rTab.Width(), rTab.Height(), FALSE );
		}

		static const WORD wTrailingButtons[] = { WORD( Layout::LSN_IWI_OK ), WORD( Layout::LSN_IWI_CANCEL ) };
		for ( auto wId : wTrailingButtons ) {
			CWidget * pwButton = FindChild( wId );
			if ( pwButton ) {
				::SetWindowPos( pwButton->Wnd(), HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE );
			}
		}
		ForceSizeUpdate();
		return CMainWindow::InitDialog();
	}

	/**
	 * The WM_CLOSE handler.
	 *
	 * \return Returns an LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CInputWindow::Close() {
		::EndDialog( Wnd(), -1 );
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
	CWidget::LSW_HANDLED CInputWindow::Command( WORD /*_wCtrlCode*/, WORD _wId, CWidget * /*_pwSrc*/ ) {
		switch ( _wId ) {
			case Layout::LSN_IWI_CANCEL : {
				return Close();
			}
			case Layout::LSN_IWI_OK : {
				SaveAndClose();
				return LSW_H_HANDLED;
			}
		}
		return LSW_H_CONTINUE;
	}

	/**
	 * Virtual client rectangle.  Can be used for things that need to be adjusted based on whether or not status bars, toolbars, etc. are present.
	 *	pwChild can be nullptr.  If not nullptr, it is assumed to be a child of the widget, and this widget might create a specific rectangle for
	 *	the pwChild, such as for splitter controls.
	 *
	 * \param pwChild The child window for whom the virtual client rectangle should be returned.
	 * \return Returns the virtual client rectangle for this window for the given widget.
	 */
	const LSW_RECT CInputWindow::VirtualClientRect( const CWidget * pwChild ) const {
		if ( pwChild->Id() == Layout::LSN_IWI_PER_GAME_SETTINGS_PANEL || pwChild->Id() == Layout::LSN_IWI_GLOBAL_SETTINGS_PANEL ) {
			const CTab * ptTab = static_cast<const CTab *>(FindChild( Layout::LSN_IWI_TAB ));
			if ( ptTab ) {
				return ptTab->VirtualClientRect( pwChild );
			}
		}
		return ClientRect( pwChild );
	}

	/**
	 * Saves the current input configuration and closes the dialog.
	 */
	void CInputWindow::SaveAndClose() {
		for ( auto I = m_vPages.size(); I--; ) {
			m_vPages[I]->Save();
		}
		const CTab * ptTab = static_cast<const CTab *>(FindChild( Layout::LSN_IWI_TAB ));
		if ( ptTab && m_poOptions ) {
			m_poOptions->ioThisGameInputOptions.bUseGlobal = !ptTab->IsChecked( 1 );
		}
		::EndDialog( Wnd(), 0 );
	}

	/**
	 * Informs the control that a child tab control has just had a check toggled.
	 * 
	 * \param _pwTab A pointer to the tab control.
	 * \param _iTab The index of the tab that was just toggled.
	 **/
	void CInputWindow::TabToggled( CWidget * _pwTab, int /*_iTab*/ ) {
		if ( _pwTab ) {
			lsw::CTab * ptTab = reinterpret_cast<lsw::CTab *>(_pwTab);
			ptTab->SetCurSel( ptTab->IsChecked( 1 ) ? 1 : 0 );
			
			//::InvalidateRect( Wnd(), NULL, FALSE );
			//Paint();
			/*::RedrawWindow( Wnd(), NULL, NULL,
				RDW_INVALIDATE |
				RDW_ERASE | RDW_UPDATENOW | RDW_ALLCHILDREN );*/
		}
	}

	/**
	 * The WM_DEVICECHANGE handler.
	 * 
	 * \param _wDbtEvent The event that has occurred.  One of the DBT_* values from the Dbt.h header file.
	 * \param _lParam A pointer to a structure that contains event-specific data. Its format depends on the value of the wParam parameter. For more information, refer to the documentation for each event.
	 * \return Returns an LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CInputWindow::DeviceChange( WORD _wDbtEvent, LPARAM _lParam ) {
		switch ( _wDbtEvent ) {
			case DBT_DEVNODES_CHANGED : {
				for ( size_t I = 0; I < m_vChildren.size(); ++I ) {
					m_vChildren[I]->DeviceChange( _wDbtEvent, _lParam );
				}
				break;
			}
		}
		return LSW_H_CONTINUE;
	}

}	// namespace lsn

#endif	// #ifdef LSN_USE_WINDOWS