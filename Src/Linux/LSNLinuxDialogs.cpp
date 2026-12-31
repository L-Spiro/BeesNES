#ifdef __linux__

#include "../Portable/LSNPortablePatchLayout.h"
#include "../Portable/LSNPortablePatchModel.h"
#include "../Portable/LSNPortableStrings.h"
#include "../Portable/LSNPortableVideoLayout.h"
#include "../Portable/LSNPortableVideoRecordingLayout.h"
#include "../Portable/LSNPortableVideoRecordingModel.h"
#include "LSNLinuxDialogs.h"

#include <X11/Xatom.h>
#include <X11/keysym.h>

#include <algorithm>
#include <cstdlib>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <thread>

namespace lsn {

	std::vector<CLinuxDialog *> CLinuxDialog::s_vOpen;
	std::string CLinuxDialog::s_sClipboard;
	Window CLinuxDialog::s_wClipboard = 0;
	Display * CLinuxDialog::s_pdClipboard = nullptr;

	namespace {

		constexpr uint32_t									LSN_C_BUTTON = 0xE1E1E1;
		constexpr uint32_t									LSN_C_BUTTON_BORDER = 0xADADAD;
		constexpr uint32_t									LSN_C_PRESSED = 0xCCE4F7;
		constexpr uint32_t									LSN_C_PRESSED_BORDER = 0x005499;
		constexpr uint32_t									LSN_C_FOCUS = 0x0078D7;
		constexpr uint32_t									LSN_C_DISABLED_FACE = 0xF4F4F4;
		constexpr uint32_t									LSN_C_DISABLED_BORDER = 0xBFBFBF;
		constexpr uint32_t									LSN_C_SELECTION = 0x0078D7;
		constexpr uint32_t									LSN_C_GROUP = 0xDCDCDC;

		/**
		 * Determines whether a point is inside a control.
		 *
		 * \param _cControl The control.
		 * \param _iX The X coordinate of the point.
		 * \param _iY The Y coordinate of the point.
		 * \return Returns true if the point is inside the control.
		 */
		inline bool											In( const CLinuxDialog::LSN_CONTROL &_cControl, int _iX, int _iY ) {
			return _iX >= _cControl.iX && _iX < _cControl.iX + _cControl.iW && _iY >= _cControl.iY && _iY < _cControl.iY + _cControl.iH;
		}

		/**
		 * Converts Latin-1 text (as returned by XLookupString()) to UTF-8.
		 *
		 * \param _pcText The Latin-1 text.
		 * \param _iLen The number of bytes of text.
		 * \return Returns the UTF-8 text.
		 */
		std::string											Latin1ToUtf8( const char * _pcText, int _iLen ) {
			std::string sRet;
			for ( int I = 0; I < _iLen; ++I ) {
				const unsigned char ucThis = static_cast<unsigned char>(_pcText[I]);
				if ( ucThis < 0x80 ) { sRet += char( ucThis ); }
				else {
					sRet += char( 0xC0 | (ucThis >> 6) );
					sRet += char( 0x80 | (ucThis & 0x3F) );
				}
			}
			return sRet;
		}

		/**
		 * Gets the position of the UTF-8 character before a position.
		 *
		 * \param _sText The UTF-8 text.
		 * \param _sPos The position.
		 * \return Returns the byte position of the previous character.
		 */
		size_t												PrevChar( const std::string &_sText, size_t _sPos ) {
			if ( !_sPos ) { return 0; }
			--_sPos;
			while ( _sPos && (static_cast<unsigned char>(_sText[_sPos]) & 0xC0) == 0x80 ) { --_sPos; }
			return _sPos;
		}

		/**
		 * Gets the position of the UTF-8 character after a position.
		 *
		 * \param _sText The UTF-8 text.
		 * \param _sPos The position.
		 * \return Returns the byte position of the next character.
		 */
		size_t												NextChar( const std::string &_sText, size_t _sPos ) {
			if ( _sPos >= _sText.size() ) { return _sText.size(); }
			++_sPos;
			while ( _sPos < _sText.size() && (static_cast<unsigned char>(_sText[_sPos]) & 0xC0) == 0x80 ) { ++_sPos; }
			return _sPos;
		}

		/**
		 * Finds the start of the line that holds a position in multi-line text.
		 *
		 * \param _sText The text.
		 * \param _sPos The position.
		 * \return Returns the position of the first character of the line.
		 */
		size_t												LineStart( const std::string &_sText, size_t _sPos ) {
			const size_t sNl = _sPos ? _sText.rfind( '\n', _sPos - 1 ) : std::string::npos;
			return sNl == std::string::npos ? 0 : sNl + 1;
		}

		/**
		 * Finds the end of the line that holds a position in multi-line text.
		 *
		 * \param _sText The text.
		 * \param _sPos The position.
		 * \return Returns the position of the line break that ends the line, or the size of the text.
		 */
		size_t												LineEnd( const std::string &_sText, size_t _sPos ) {
			const size_t sNl = _sText.find( '\n', _sPos );
			return sNl == std::string::npos ? _sText.size() : sNl;
		}

		/**
		 * Gets the index of the line that holds a position in multi-line text.
		 *
		 * \param _sText The text.
		 * \param _sPos The position.
		 * \return Returns the 0-based line index.
		 */
		int													LineIndex( const std::string &_sText, size_t _sPos ) {
			return int( std::count( _sText.begin(), _sText.begin() + std::min( _sPos, _sText.size() ), '\n' ) );
		}

		/**
		 * Finds the position in a line of text closest to a horizontal offset.
		 *
		 * \param _fFont The font.
		 * \param _sText The text.
		 * \param _sStart The start of the line.
		 * \param _sEnd The end of the line.
		 * \param _iX The offset from the left of the line, in pixels.
		 * \return Returns the position in _sText.
		 */
		size_t												PosAtX( const CLinuxFont &_fFont, const std::string &_sText, size_t _sStart, size_t _sEnd, int _iX ) {
			size_t sRet = _sStart;
			int iBest = 0;
			size_t sPos = _sStart;
			while ( sPos < _sEnd ) {
				const size_t sNext = NextChar( _sText, sPos );
				const int iW = _fFont.TextWidth( _sText.substr( _sStart, sNext - _sStart ) );
				if ( iW - (iW - iBest) / 2 > _iX ) { break; }
				iBest = iW;
				sPos = sNext;
				sRet = sPos;
			}
			return sRet;
		}

		/**
		 * Converts UTF-8 text to Latin-1, replacing characters that Latin-1 lacks with '?'.
		 *
		 * \param _sText The UTF-8 text.
		 * \return Returns the Latin-1 text.
		 */
		std::string											Utf8ToLatin1( const std::string &_sText ) {
			std::string sRet;
			for ( size_t I = 0; I < _sText.size(); ) {
				const unsigned char ucThis = static_cast<unsigned char>(_sText[I]);
				const size_t sNext = NextChar( _sText, I );
				if ( ucThis < 0x80 ) { sRet += char( ucThis ); }
				else if ( (ucThis & 0xE0) == 0xC0 && sNext - I == 2 && ucThis <= 0xC3 ) {
					sRet += char( ((ucThis & 0x1F) << 6) | (static_cast<unsigned char>(_sText[I+1]) & 0x3F) );
				}
				else { sRet += '?'; }
				I = sNext;
			}
			return sRet;
		}

		/**
		 * Wraps text to a width at spaces and line breaks.
		 *
		 * \param _fFont The font with which the text is measured.
		 * \param _sText The UTF-8 text.
		 * \param _iWidth The width, in pixels.
		 * \return Returns the lines.
		 */
		std::vector<std::string>							Wrap( const CLinuxFont &_fFont, const std::string &_sText, int _iWidth ) {
			std::vector<std::string> vRet;
			size_t sStart = 0;
			while ( sStart <= _sText.size() ) {
				size_t sEnd = _sText.find( '\n', sStart );
				std::string sPara = _sText.substr( sStart, sEnd == std::string::npos ? std::string::npos : sEnd - sStart );
				std::string sLine;
				size_t sPos = 0;
				while ( sPos < sPara.size() ) {
					size_t sSpace = sPara.find( ' ', sPos );
					std::string sWord = sPara.substr( sPos, sSpace == std::string::npos ? std::string::npos : sSpace - sPos + 1 );
					if ( sLine.size() && _fFont.TextWidth( sLine + sWord ) > _iWidth ) {
						vRet.push_back( sLine );
						sLine.clear();
					}
					sLine += sWord;
					if ( sSpace == std::string::npos ) { break; }
					sPos = sSpace + 1;
				}
				vRet.push_back( sLine );
				if ( sEnd == std::string::npos ) { break; }
				sStart = sEnd + 1;
			}
			return vRet;
		}

	}

	CLinuxDialog::CLinuxDialog( Display * _pdDisplay, const CLinuxFont &_fFont ) :
		m_pdDisplay( _pdDisplay ),
		m_fFont( _fFont ) {
	}
	CLinuxDialog::~CLinuxDialog() {
		HideTip( false );
		auto aThis = std::find( s_vOpen.begin(), s_vOpen.end(), this );
		if ( aThis != s_vOpen.end() ) { s_vOpen.erase( aThis ); }
		if ( m_pBack ) { ::XFreePixmap( m_pdDisplay, m_pBack ); }
		if ( m_gcGc ) { ::XFreeGC( m_pdDisplay, m_gcGc ); }
		if ( m_wWindow ) {
			::XDestroyWindow( m_pdDisplay, m_wWindow );
			::XFlush( m_pdDisplay );
		}
	}

	/**
	 * Adds a control to the dialog.
	 *
	 * \param _tType The type of control.
	 * \param _iId The ID of the control (0 for controls that send no commands).
	 * \param _rRect The rectangle of the control.
	 * \param _sText The text of the control.
	 * \param _iPage The tab page on which the control is shown, or -1 for every page.
	 * \param _iTabs The ID of the tab control that owns _iPage.
	 * \return Returns the control, so that its other members can be set.
	 */
	CLinuxDialog::LSN_CONTROL & CLinuxDialog::Add( LSN_TYPE _tType, int _iId, const LSN_UI_RECT &_rRect, const std::string &_sText, int _iPage, int _iTabs ) {
		m_vControls.push_back( std::make_unique<LSN_CONTROL>() );
		LSN_CONTROL & cRet = (*m_vControls.back());
		cRet.tType = _tType;
		cRet.iId = _iId;
		cRet.iX = _rRect.iX;
		cRet.iY = _rRect.iY;
		cRet.iW = _rRect.iW;
		cRet.iH = _rRect.iH;
		cRet.sText = _sText;
		cRet.sCaret = _sText.size();
		cRet.iPage = _iPage;
		cRet.iTabs = _iTabs;
		m_bDirty = true;
		return cRet;
	}

	/**
	 * Finds a control by ID.
	 *
	 * \param _iId The ID of the control.
	 * \return Returns the control, or nullptr if no control has the ID.
	 */
	CLinuxDialog::LSN_CONTROL * CLinuxDialog::Find( int _iId ) {
		if ( !_iId ) { return nullptr; }
		for ( auto & upThis : m_vControls ) {
			if ( upThis->iId == _iId ) { return upThis.get(); }
		}
		return nullptr;
	}

	/**
	 * Creates the window of the dialog, centered over its parent.
	 *
	 * \param _wParent The parent window.
	 * \param _sTitle The UTF-8 title.
	 * \param _iW The width of the client area.
	 * \param _iH The height of the client area.
	 */
	void CLinuxDialog::Create( Window _wParent, const std::string &_sTitle, int _iW, int _iH, bool _bResizable ) {
		m_wParent = _wParent;
		m_iW = m_iBaseW = _iW;
		m_iH = m_iBaseH = _iH;
		m_bResizable = _bResizable;
		for ( auto & upThis : m_vControls ) {
			upThis->rBase = { upThis->iX, upThis->iY, upThis->iW, upThis->iH };
			upThis->vBaseColumns = upThis->vColumns;
		}
		int iParentX = 0, iParentY = 0;
		unsigned int uiParentW = 0, uiParentH = 0;
		{
			Window wRoot;
			int iX, iY;
			unsigned int uiBorder, uiDepth;
			::XGetGeometry( m_pdDisplay, _wParent, &wRoot, &iX, &iY, &uiParentW, &uiParentH, &uiBorder, &uiDepth );
			CLinuxGui::RootPos( m_pdDisplay, _wParent, iParentX, iParentY );
		}
		const int iScreen = DefaultScreen( m_pdDisplay );
		int iX = iParentX + (int( uiParentW ) - m_iW) / 2, iY = iParentY + (int( uiParentH ) - m_iH) / 2;
		iX = std::clamp( iX, 0, std::max( DisplayWidth( m_pdDisplay, iScreen ) - m_iW, 0 ) );
		iY = std::clamp( iY, 0, std::max( DisplayHeight( m_pdDisplay, iScreen ) - m_iH, 0 ) );

		XSetWindowAttributes swaAttr;
		swaAttr.background_pixmap = None;
		swaAttr.event_mask = ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | KeyPressMask | KeyReleaseMask | StructureNotifyMask | FocusChangeMask |
			LeaveWindowMask;
		m_wWindow = ::XCreateWindow( m_pdDisplay, RootWindow( m_pdDisplay, iScreen ), iX, iY, unsigned( m_iW ), unsigned( m_iH ), 0,
			CopyFromParent, InputOutput, CopyFromParent, CWBackPixmap | CWEventMask, &swaAttr );
		::Xutf8SetWMProperties( m_pdDisplay, m_wWindow, _sTitle.c_str(), _sTitle.c_str(), nullptr, 0, nullptr, nullptr, nullptr );
		::XSetTransientForHint( m_pdDisplay, m_wWindow, _wParent );
		XSizeHints * pshHints = ::XAllocSizeHints();
		if ( pshHints ) {
			pshHints->flags = PMinSize | PPosition | (m_bResizable ? 0 : PMaxSize);
			pshHints->min_width = pshHints->max_width = m_iW;
			pshHints->min_height = pshHints->max_height = m_iH;
			pshHints->x = iX;
			pshHints->y = iY;
			::XSetWMNormalHints( m_pdDisplay, m_wWindow, pshHints );
			::XFree( pshHints );
		}
		Atom aType = ::XInternAtom( m_pdDisplay, "_NET_WM_WINDOW_TYPE", False );
		Atom aDialog = ::XInternAtom( m_pdDisplay, "_NET_WM_WINDOW_TYPE_DIALOG", False );
		::XChangeProperty( m_pdDisplay, m_wWindow, aType, XA_ATOM, 32, PropModeReplace, reinterpret_cast<unsigned char *>(&aDialog), 1 );
		Atom aState = ::XInternAtom( m_pdDisplay, "_NET_WM_STATE", False );
		Atom aModal = ::XInternAtom( m_pdDisplay, "_NET_WM_STATE_MODAL", False );
		::XChangeProperty( m_pdDisplay, m_wWindow, aState, XA_ATOM, 32, PropModeReplace, reinterpret_cast<unsigned char *>(&aModal), 1 );
		m_aDelete = ::XInternAtom( m_pdDisplay, "WM_DELETE_WINDOW", False );
		::XSetWMProtocols( m_pdDisplay, m_wWindow, &m_aDelete, 1 );
		m_gcGc = ::XCreateGC( m_pdDisplay, m_wWindow, 0, nullptr );
		m_pBack = ::XCreatePixmap( m_pdDisplay, m_wWindow, unsigned( m_iW ), unsigned( m_iH ), unsigned( DefaultDepth( m_pdDisplay, iScreen ) ) );
		::XMapRaised( m_pdDisplay, m_wWindow );
		s_vOpen.push_back( this );
	}

	/**
	 * Runs the modal loop of the dialog until End() is called, keeping the application updated through fAppIdle and fOther.
	 *
	 * \return Returns the value passed to End().
	 */
	int CLinuxDialog::Run() {
		m_bDone = false;
		while ( !m_bDone ) {
			while ( !m_bDone && ::XPending( m_pdDisplay ) ) {
				XEvent eEvent;
				::XNextEvent( m_pdDisplay, &eEvent );
				if ( HandleClipboardEvent( eEvent ) ) { continue; }
				if ( eEvent.xany.window == m_wWindow ) { HandleEvent( eEvent ); }
				else if ( m_wTip && eEvent.xany.window == m_wTip ) {
					if ( eEvent.type == Expose && eEvent.xexpose.count == 0 ) { DrawTip(); }
				}
				else { Route( eEvent ); }
			}
			if ( m_bDone ) { break; }
			TipIdle();
			if ( fIdle ) { fIdle(); }
			if ( fAppIdle ) { fAppIdle(); }
			if ( fShouldEnd && fShouldEnd() ) {
				End( -1 );
				break;
			}
			if ( m_bDirty ) { Draw(); }
			for ( auto pdThis : s_vOpen ) {
				if ( pdThis != this && pdThis->m_bDirty && pdThis->m_wWindow ) { pdThis->Draw(); }
			}
			CLinuxGui::WaitForEvents( m_pdDisplay, 4 );
		}
		HideTip( false );
		m_iTipCtrl = -1;
		if ( m_wParent ) { ::XSetInputFocus( m_pdDisplay, m_wParent, RevertToParent, CurrentTime ); }
		::XUnmapWindow( m_pdDisplay, m_wWindow );
		::XFlush( m_pdDisplay );
		return m_iResult;
	}

	/**
	 * Gives the keyboard focus to a control.
	 *
	 * \param _iId The ID of the control.
	 * \param _bSelectAll True to select all of the text of an edit control.
	 */
	void CLinuxDialog::SetFocus( int _iId, bool _bSelectAll ) {
		if ( m_iFocus != _iId ) {
			if ( LSN_CONTROL * pcOld = Find( m_iFocus ) ) { pcOld->bSelectAll = false; }
		}
		m_iFocus = _iId;
		if ( LSN_CONTROL * pcThis = Find( _iId ) ) {
			pcThis->bSelectAll = _bSelectAll && pcThis->tType == LSN_T_EDIT;
			pcThis->sCaret = pcThis->sText.size();
		}
		m_bDirty = true;
	}

	/**
	 * Wraps text to a width at spaces and line breaks.
	 *
	 * \param _fFont The font with which the text is measured.
	 * \param _sText The UTF-8 text.
	 * \param _iWidth The width, in pixels.
	 * \return Returns the lines.
	 */
	std::vector<std::string> CLinuxDialog::WrapText( const CLinuxFont &_fFont, const std::string &_sText, int _iWidth ) {
		return Wrap( _fFont, _sText, _iWidth );
	}

	/**
	 * Sets the text of a control.
	 *
	 * \param _iId The ID of the control.
	 * \param _sText The UTF-8 text.
	 */
	void CLinuxDialog::SetText( int _iId, const std::string &_sText ) {
		LSN_CONTROL * pcThis = Find( _iId );
		if ( !pcThis || pcThis->sText == _sText ) { return; }
		pcThis->sText = _sText;
		pcThis->sCaret = std::min( pcThis->sCaret, pcThis->sText.size() );
		if ( pcThis->tType == LSN_T_EDIT ) {
			pcThis->sCaret = (pcThis->bMultiLine && pcThis->bReadOnly) ? 0 : pcThis->sText.size();
			if ( pcThis->bMultiLine ) {
				pcThis->iScroll = 0;
				ShowCaret( (*pcThis) );
			}
		}
		m_bDirty = true;
	}

	/**
	 * Enables or disables a control.
	 *
	 * \param _iId The ID of the control.
	 * \param _bEnabled True to enable the control.
	 */
	void CLinuxDialog::SetEnabled( int _iId, bool _bEnabled ) {
		LSN_CONTROL * pcThis = Find( _iId );
		if ( !pcThis || pcThis->bEnabled == _bEnabled ) { return; }
		pcThis->bEnabled = _bEnabled;
		m_bDirty = true;
	}

	/**
	 * Shows or hides a control.
	 *
	 * \param _iId The ID of the control.
	 * \param _bVisible True to show the control.
	 */
	void CLinuxDialog::SetVisible( int _iId, bool _bVisible ) {
		LSN_CONTROL * pcThis = Find( _iId );
		if ( !pcThis || pcThis->bVisible == _bVisible ) { return; }
		pcThis->bVisible = _bVisible;
		m_bDirty = true;
	}

	/**
	 * Checks or unchecks a check box, radio button, or checkable tab.
	 *
	 * \param _iId The ID of the control.
	 * \param _bChecked True to check the control.
	 */
	void CLinuxDialog::SetChecked( int _iId, bool _bChecked ) {
		LSN_CONTROL * pcThis = Find( _iId );
		if ( !pcThis || pcThis->bChecked == _bChecked ) { return; }
		pcThis->bChecked = _bChecked;
		m_bDirty = true;
	}

	/**
	 * Sets the items of a combo box, list, or tab control.
	 *
	 * \param _iId The ID of the control.
	 * \param _vItems The UTF-8 items.
	 * \param _iSel The index of the selected item, or -1.
	 */
	void CLinuxDialog::SetItems( int _iId, const std::vector<std::string> &_vItems, int _iSel ) {
		LSN_CONTROL * pcThis = Find( _iId );
		if ( !pcThis ) { return; }
		if ( pcThis->vItems != _vItems ) {
			pcThis->vItems = _vItems;
			m_bDirty = true;
		}
		if ( pcThis->iSel != _iSel ) {
			pcThis->iSel = _iSel;
			m_bDirty = true;
		}
		if ( pcThis->tType == LSN_T_LIST ) {
			const int iVisible = std::max( (pcThis->iH - 2 - (pcThis->vColumns.size() ? ListRowH() : 0)) / ListRowH(), 1 );
			pcThis->iScroll = std::clamp( pcThis->iScroll, 0, std::max( int( pcThis->vItems.size() ) - iVisible, 0 ) );
			if ( _iSel >= 0 ) {
				if ( _iSel < pcThis->iScroll ) { pcThis->iScroll = _iSel; }
				if ( _iSel >= pcThis->iScroll + iVisible ) { pcThis->iScroll = _iSel - iVisible + 1; }
			}
		}
	}

	/**
	 * Shows a modal message box.
	 *
	 * \param _pdDisplay The display.
	 * \param _wParent The parent window.
	 * \param _fFont The font.
	 * \param _sTitle The UTF-8 title.
	 * \param _sText The UTF-8 message.
	 * \param _vButtons The UTF-8 texts of the buttons.
	 * \param _fAppIdle Called while waiting, to keep the application updated.
	 * \param _fOther Called with events for other windows.
	 * \return Returns the index of the button pressed, or the last button if the box was closed.
	 */
	int CLinuxDialog::MessageBox( Display * _pdDisplay, Window _wParent, const CLinuxFont &_fFont, const std::string &_sTitle,
		const std::string &_sText, const std::vector<std::string> &_vButtons, const std::function<void ()> &_fAppIdle, const std::function<void ( XEvent & )> &_fOther ) {
		CLinuxDialog dDlg( _pdDisplay, _fFont );
		const int iM = CPortableInputLayouts::LSN_M;
		const int iTextW = 420;
		std::vector<std::string> vLines = Wrap( _fFont, _sText, iTextW );
		const int iLineH = _fFont.Height() + 2;
		int iY = iM * 2;
		for ( size_t I = 0; I < vLines.size(); ++I ) {
			dDlg.Add( LSN_T_LABEL, 0, { iM * 2, iY, iTextW, iLineH }, vLines[I] );
			iY += iLineH;
		}
		iY += iM * 2;
		const int iW = iTextW + iM * 4;
		int iX = iW - iM * 2;
		for ( size_t I = _vButtons.size(); I--; ) {
			const int iBtnW = std::max( 80, _fFont.TextWidth( _vButtons[I] ) + 24 );
			iX -= iBtnW;
			dDlg.Add( LSN_T_BUTTON, int( I + 1 ), { iX, iY, iBtnW, CPortableInputLayouts::LSN_CTRL }, _vButtons[I] );
			iX -= iM;
		}
		dDlg.iDefault = 1;
		dDlg.iCancel = int( _vButtons.size() );
		dDlg.fAppIdle = _fAppIdle;
		dDlg.fOther = _fOther;
		dDlg.fCommand = [&]( int _iId, LSN_EVENT ) { dDlg.End( _iId - 1 ); };
		dDlg.fClose = [&]() { dDlg.End( int( _vButtons.size() ) - 1 ); };
		dDlg.Create( _wParent, _sTitle, iW, iY + CPortableInputLayouts::LSN_CTRL + iM * 2 );
		dDlg.SetFocus( 1 );
		return dDlg.Run();
	}

	/**
	 * Determines whether a control is visible:  it is not hidden and its tab page is selected.
	 *
	 * \param _cControl The control.
	 * \return Returns true if the control is visible.
	 */
	bool CLinuxDialog::Visible( const LSN_CONTROL &_cControl ) {
		if ( !_cControl.bVisible ) { return false; }
		if ( _cControl.iPage >= 0 ) {
			LSN_CONTROL * pcTabs = Find( _cControl.iTabs );
			if ( pcTabs && (pcTabs->iSel != _cControl.iPage || !Visible( (*pcTabs) )) ) { return false; }
		}
		return true;
	}

	/**
	 * Finds the visible control under a point.
	 *
	 * \param _iX The X coordinate of the point.
	 * \param _iY The Y coordinate of the point.
	 * \return Returns the control, or nullptr if there is none.
	 */
	CLinuxDialog::LSN_CONTROL * CLinuxDialog::Hit( int _iX, int _iY ) {
		for ( auto I = m_vControls.size(); I--; ) {
			LSN_CONTROL & cThis = (*m_vControls[I]);
			if ( cThis.tType == LSN_T_LABEL || cThis.tType == LSN_T_GROUP || cThis.tType == LSN_T_SWATCHES || (cThis.tType == LSN_T_TRACK && !cThis.iId) ) { continue; }
			if ( !Visible( cThis ) ) { continue; }
			if ( cThis.tType == LSN_T_TABS ) {
				if ( _iY >= cThis.iY && _iY < TabsBottom( cThis ) && _iX >= cThis.iX && _iX < cThis.iX + cThis.iW ) { return &cThis; }
				continue;
			}
			if ( In( cThis, _iX, _iY ) ) { return &cThis; }
		}
		return nullptr;
	}

	/**
	 * Draws a filled rectangle with a border.
	 *
	 * \param _iX The left of the rectangle.
	 * \param _iY The top of the rectangle.
	 * \param _iW The width of the rectangle.
	 * \param _iH The height of the rectangle.
	 * \param _ui32Fill The fill color (0xRRGGBB).
	 * \param _ui32Border The border color (0xRRGGBB).
	 */
	void CLinuxDialog::Frame( int _iX, int _iY, int _iW, int _iH, uint32_t _ui32Fill, uint32_t _ui32Border ) {
		CLinuxGui::SetColor( m_pdDisplay, m_gcGc, _ui32Fill );
		::XFillRectangle( m_pdDisplay, m_pBack, m_gcGc, _iX, _iY, unsigned( std::max( _iW, 1 ) ), unsigned( std::max( _iH, 1 ) ) );
		CLinuxGui::SetColor( m_pdDisplay, m_gcGc, _ui32Border );
		::XDrawRectangle( m_pdDisplay, m_pBack, m_gcGc, _iX, _iY, unsigned( std::max( _iW - 1, 0 ) ), unsigned( std::max( _iH - 1, 0 ) ) );
	}

	/**
	 * Draws text in a rectangle, clipped to it.
	 *
	 * \param _iX The left of the rectangle.
	 * \param _iY The top of the rectangle.
	 * \param _iW The width of the rectangle.
	 * \param _iH The height of the rectangle.
	 * \param _sText The UTF-8 text.
	 * \param _ui32Color The color of the text (0xRRGGBB).
	 * \param _bCenter True to center the text horizontally.
	 */
	void CLinuxDialog::DrawText( int _iX, int _iY, int _iW, int _iH, const std::string &_sText, uint32_t _ui32Color, bool _bCenter ) {
		if ( _sText.empty() ) { return; }
		XRectangle rClip = { short( _iX ), short( _iY ), static_cast<unsigned short>( std::max( _iW, 0 ) ), static_cast<unsigned short>( std::max( _iH, 0 ) ) };
		::XSetClipRectangles( m_pdDisplay, m_gcGc, 0, 0, &rClip, 1, Unsorted );
		CLinuxGui::SetColor( m_pdDisplay, m_gcGc, _ui32Color );
		int iX = _iX;
		if ( _bCenter ) { iX = _iX + (_iW - m_fFont.TextWidth( _sText )) / 2; }
		m_fFont.Draw( m_pBack, m_gcGc, iX, _iY + (_iH - m_fFont.Height()) / 2 + m_fFont.Ascent(), _sText );
		::XSetClipMask( m_pdDisplay, m_gcGc, None );
	}

	/**
	 * Gets the rectangles of the tabs of a tab control (wrapping to more rows if needed).
	 *
	 * \param _cControl The tab control.
	 * \return Returns the rectangles of the tabs.
	 */
	std::vector<XRectangle> CLinuxDialog::TabRects( const LSN_CONTROL &_cControl ) {
		std::vector<XRectangle> vRet;
		const int iH = CPortableInputLayouts::LSN_TAB_H;
		int iX = _cControl.iX, iY = _cControl.iY;
		for ( size_t I = 0; I < _cControl.vItems.size(); ++I ) {
			int iW = m_fFont.TextWidth( _cControl.vItems[I] ) + 20;
			if ( int( I ) == _cControl.iCheckTab ) { iW += 20; }
			if ( iX + iW > _cControl.iX + _cControl.iW && iX > _cControl.iX ) {
				iX = _cControl.iX;
				iY += iH;
			}
			vRet.push_back( XRectangle{ short( iX ), short( iY ), static_cast<unsigned short>( iW ), static_cast<unsigned short>( iH ) } );
			iX += iW;
		}
		return vRet;
	}

	/**
	 * Gets the bottom of the tabs of a tab control (the top of its pages).
	 *
	 * \param _cControl The tab control.
	 * \return Returns the Y coordinate of the bottom of the tabs.
	 */
	int CLinuxDialog::TabsBottom( const LSN_CONTROL &_cControl ) {
		auto vRects = TabRects( _cControl );
		return vRects.size() ? vRects.back().y + vRects.back().height : _cControl.iY;
	}

	/**
	 * Draws the dialog into its back buffer and copies it to the window.
	 */
	void CLinuxDialog::Draw() {
		if ( !m_wWindow ) { return; }
		CLinuxGui::SetColor( m_pdDisplay, m_gcGc, CLinuxGui::LSN_C_FACE );
		::XFillRectangle( m_pdDisplay, m_pBack, m_gcGc, 0, 0, unsigned( m_iW ), unsigned( m_iH ) );
		for ( auto & upThis : m_vControls ) {
			if ( Visible( (*upThis) ) ) { DrawControl( (*upThis) ); }
		}
		::XCopyArea( m_pdDisplay, m_pBack, m_wWindow, m_gcGc, 0, 0, unsigned( m_iW ), unsigned( m_iH ), 0, 0 );
		::XFlush( m_pdDisplay );
		m_bDirty = false;
	}

	/**
	 * Draws one control.
	 *
	 * \param _cControl The control.
	 */
	void CLinuxDialog::DrawControl( const LSN_CONTROL &_cControl ) {
		const uint32_t ui32Text = _cControl.bEnabled ? CLinuxGui::LSN_C_TEXT : CLinuxGui::LSN_C_DISABLED;
		const bool bFocus = m_iFocus && m_iFocus == _cControl.iId;
		switch ( _cControl.tType ) {
			case LSN_T_LABEL : {
				const uint32_t ui32Label = (_cControl.i32Color >= 0 && _cControl.bEnabled) ? uint32_t( _cControl.i32Color ) : ui32Text;
				if ( !_cControl.bWrap ) {
					DrawText( _cControl.iX, _cControl.iY, _cControl.iW, _cControl.iH, _cControl.sText, ui32Label, _cControl.bCenter );
					break;
				}
				const int iLineH = m_fFont.Height();
				int iY = _cControl.iY;
				for ( const auto & sLine : Wrap( m_fFont, _cControl.sText, _cControl.iW ) ) {
					if ( iY + iLineH > _cControl.iY + _cControl.iH + iLineH / 2 ) { break; }
					DrawText( _cControl.iX, iY, _cControl.iW, iLineH, sLine, ui32Label, false );
					iY += iLineH;
				}
				break;
			}
			case LSN_T_SWATCHES : {
				Frame( _cControl.iX, _cControl.iY, _cControl.iW, _cControl.iH, CLinuxGui::LSN_C_LIGHT, LSN_C_BUTTON_BORDER );
				const size_t sTotal = _cControl.vRowColors.size();
				if ( !sTotal ) { break; }
				const int iCols = sTotal <= 64 ? 16 : 32;
				const int iRows = int( (sTotal + size_t( iCols ) - 1) / size_t( iCols ) );
				for ( size_t I = 0; I < sTotal; ++I ) {
					const int iCol = int( I % size_t( iCols ) ), iRow = int( I / size_t( iCols ) );
					const int iCx = _cControl.iX + 1 + iCol * (_cControl.iW - 2) / iCols;
					const int iCy = _cControl.iY + 1 + iRow * (_cControl.iH - 2) / iRows;
					const int iCellW = std::max( 1, _cControl.iX + 1 + (iCol + 1) * (_cControl.iW - 2) / iCols - iCx );
					const int iCellH = std::max( 1, _cControl.iY + 1 + (iRow + 1) * (_cControl.iH - 2) / iRows - iCy );
					const uint32_t ui32Color = _cControl.vRowColors[I];
					CLinuxGui::SetColor( m_pdDisplay, m_gcGc, ui32Color );
					::XFillRectangle( m_pdDisplay, m_pBack, m_gcGc, iCx, iCy, unsigned( iCellW ), unsigned( iCellH ) );
					if ( _cControl.bChecked && iCellH >= m_fFont.Height() ) {
						const uint32_t ui32Luma = ((ui32Color >> 16) & 0xFF) * 299 + ((ui32Color >> 8) & 0xFF) * 587 + (ui32Color & 0xFF) * 114;
						char szIdx[8];
						std::snprintf( szIdx, sizeof( szIdx ), "%02X", unsigned( I ) );
						DrawText( iCx, iCy, iCellW, iCellH, szIdx, ui32Luma > 128000 ? 0x000000 : 0xFFFFFF, true );
					}
				}
				break;
			}
			case LSN_T_GROUP : {
				const int iMid = _cControl.iY + m_fFont.Height() / 2;
				CLinuxGui::SetColor( m_pdDisplay, m_gcGc, LSN_C_GROUP );
				::XDrawRectangle( m_pdDisplay, m_pBack, m_gcGc, _cControl.iX, iMid, unsigned( _cControl.iW - 1 ), unsigned( _cControl.iH - 1 - (iMid - _cControl.iY) ) );
				const int iTextW = m_fFont.TextWidth( _cControl.sText );
				if ( iTextW ) {
					CLinuxGui::SetColor( m_pdDisplay, m_gcGc, CLinuxGui::LSN_C_FACE );
					::XFillRectangle( m_pdDisplay, m_pBack, m_gcGc, _cControl.iX + 6, _cControl.iY, unsigned( iTextW + 4 ), unsigned( m_fFont.Height() ) );
					DrawText( _cControl.iX + 8, _cControl.iY, iTextW + 2, m_fFont.Height(), _cControl.sText, ui32Text, false );
				}
				break;
			}
			case LSN_T_BUTTON : {
				const bool bDown = m_iPressed && m_iPressed == _cControl.iId;
				uint32_t ui32Fill = bDown ? LSN_C_PRESSED : LSN_C_BUTTON;
				uint32_t ui32Border = bDown ? LSN_C_PRESSED_BORDER : LSN_C_BUTTON_BORDER;
				if ( !_cControl.bEnabled ) {
					ui32Fill = LSN_C_DISABLED_FACE;
					ui32Border = LSN_C_DISABLED_BORDER;
				}
				if ( _cControl.bHot ) { ui32Fill = LSN_C_PRESSED; }
				Frame( _cControl.iX, _cControl.iY, _cControl.iW, _cControl.iH, ui32Fill, (bFocus || _cControl.bHot) ? LSN_C_FOCUS : ui32Border );
				if ( (bFocus || _cControl.bHot) && _cControl.bEnabled ) {
					CLinuxGui::SetColor( m_pdDisplay, m_gcGc, LSN_C_FOCUS );
					::XDrawRectangle( m_pdDisplay, m_pBack, m_gcGc, _cControl.iX + 1, _cControl.iY + 1, unsigned( _cControl.iW - 3 ), unsigned( _cControl.iH - 3 ) );
				}
				DrawText( _cControl.iX + 4, _cControl.iY, _cControl.iW - 8, _cControl.iH, _cControl.sText, ui32Text, true );
				break;
			}
			case LSN_T_CHECK : {}				LSN_FALLTHROUGH
			case LSN_T_RADIO : {
				const int iBox = 13;
				const int iBy = _cControl.iY + (_cControl.iH - iBox) / 2;
				if ( _cControl.tType == LSN_T_CHECK ) {
					Frame( _cControl.iX, iBy, iBox, iBox, _cControl.bEnabled ? CLinuxGui::LSN_C_LIGHT : LSN_C_DISABLED_FACE, bFocus ? LSN_C_FOCUS : (_cControl.bEnabled ? 0x333333 : LSN_C_DISABLED_BORDER) );
					if ( _cControl.bMixed ) {
						CLinuxGui::SetColor( m_pdDisplay, m_gcGc, _cControl.bEnabled ? 0x333333 : CLinuxGui::LSN_C_DISABLED );
						::XFillRectangle( m_pdDisplay, m_pBack, m_gcGc, _cControl.iX + 3, iBy + 5, unsigned( iBox - 6 ), 3 );
					}
					else if ( _cControl.bChecked ) {
						CLinuxGui::SetColor( m_pdDisplay, m_gcGc, _cControl.bEnabled ? 0x333333 : CLinuxGui::LSN_C_DISABLED );
						XPoint pPoints[] = { { short( _cControl.iX + 3 ), short( iBy + 6 ) }, { short( _cControl.iX + 5 ), short( iBy + 9 ) }, { short( _cControl.iX + 10 ), short( iBy + 3 ) } };
						::XSetLineAttributes( m_pdDisplay, m_gcGc, 2, LineSolid, CapRound, JoinRound );
						::XDrawLines( m_pdDisplay, m_pBack, m_gcGc, pPoints, 3, CoordModeOrigin );
						::XSetLineAttributes( m_pdDisplay, m_gcGc, 0, LineSolid, CapButt, JoinMiter );
					}
				}
				else {
					CLinuxGui::SetColor( m_pdDisplay, m_gcGc, _cControl.bEnabled ? CLinuxGui::LSN_C_LIGHT : LSN_C_DISABLED_FACE );
					::XFillArc( m_pdDisplay, m_pBack, m_gcGc, _cControl.iX, iBy, iBox, iBox, 0, 360 * 64 );
					CLinuxGui::SetColor( m_pdDisplay, m_gcGc, bFocus ? LSN_C_FOCUS : 0x333333 );
					::XDrawArc( m_pdDisplay, m_pBack, m_gcGc, _cControl.iX, iBy, iBox - 1, iBox - 1, 0, 360 * 64 );
					if ( _cControl.bChecked ) {
						CLinuxGui::SetColor( m_pdDisplay, m_gcGc, _cControl.bEnabled ? 0x333333 : CLinuxGui::LSN_C_DISABLED );
						::XFillArc( m_pdDisplay, m_pBack, m_gcGc, _cControl.iX + 3, iBy + 3, iBox - 6, iBox - 6, 0, 360 * 64 );
					}
				}
				DrawText( _cControl.iX + iBox + 6, _cControl.iY, _cControl.iW - iBox - 6, _cControl.iH, _cControl.sText, ui32Text, false );
				break;
			}
			case LSN_T_COMBO : {
				Frame( _cControl.iX, _cControl.iY, _cControl.iW, _cControl.iH, _cControl.bEnabled ? CLinuxGui::LSN_C_LIGHT : LSN_C_DISABLED_FACE,
					bFocus ? LSN_C_FOCUS : (_cControl.bEnabled ? LSN_C_BUTTON_BORDER : LSN_C_DISABLED_BORDER) );
				std::string sText = (_cControl.iSel >= 0 && size_t( _cControl.iSel ) < _cControl.vItems.size()) ? _cControl.vItems[size_t( _cControl.iSel )] : std::string();
				DrawText( _cControl.iX + 6, _cControl.iY, _cControl.iW - 26, _cControl.iH, sText, ui32Text, false );
				CLinuxGui::SetColor( m_pdDisplay, m_gcGc, ui32Text );
				const int iAx = _cControl.iX + _cControl.iW - 14, iAy = _cControl.iY + _cControl.iH / 2 - 2;
				XPoint pArrow[] = { { short( iAx - 4 ), short( iAy ) }, { short( iAx + 5 ), short( iAy ) }, { short( iAx ), short( iAy + 5 ) } };
				::XFillPolygon( m_pdDisplay, m_pBack, m_gcGc, pArrow, 3, Convex, CoordModeOrigin );
				break;
			}
			case LSN_T_EDIT : {
				Frame( _cControl.iX, _cControl.iY, _cControl.iW, _cControl.iH, _cControl.bEnabled ? CLinuxGui::LSN_C_LIGHT : LSN_C_DISABLED_FACE,
					bFocus ? LSN_C_FOCUS : (_cControl.bEnabled ? LSN_C_BUTTON_BORDER : LSN_C_DISABLED_BORDER) );
				if ( _cControl.bMultiLine ) {
					const int iInnerX = _cControl.iX + 4, iInnerW = _cControl.iW - 8, iLineH = m_fFont.Height();
					const size_t sCaretLine = LineStart( _cControl.sText, _cControl.sCaret );
					const int iCaretPx = m_fFont.TextWidth( _cControl.sText.substr( sCaretLine, _cControl.sCaret - sCaretLine ) );
					const int iShift = std::max( iCaretPx - iInnerW + 2, 0 );
					const int iCaretLine = LineIndex( _cControl.sText, _cControl.sCaret );
					const int iVisible = EditLines( _cControl );
					XRectangle rClip = { short( _cControl.iX + 2 ), short( _cControl.iY + 2 ), static_cast<unsigned short>( std::max( _cControl.iW - 4, 1 ) ),
						static_cast<unsigned short>( std::max( _cControl.iH - 4, 1 ) ) };
					::XSetClipRectangles( m_pdDisplay, m_gcGc, 0, 0, &rClip, 1, Unsorted );
					if ( _cControl.sText.empty() && _cControl.sCue.size() ) {
						CLinuxGui::SetColor( m_pdDisplay, m_gcGc, CLinuxGui::LSN_C_DISABLED );
						m_fFont.Draw( m_pBack, m_gcGc, iInnerX, _cControl.iY + 2 + m_fFont.Ascent(), _cControl.sCue );
					}
					int iLine = 0;
					size_t sPos = 0;
					while ( true ) {
						const size_t sEnd = LineEnd( _cControl.sText, sPos );
						if ( iLine >= _cControl.iScroll && iLine < _cControl.iScroll + iVisible ) {
							const int iY = _cControl.iY + 2 + (iLine - _cControl.iScroll) * iLineH;
							const std::string sLine = _cControl.sText.substr( sPos, sEnd - sPos );
							const bool bSel = bFocus && _cControl.bSelectAll && _cControl.sText.size();
							if ( bSel ) {
								CLinuxGui::SetColor( m_pdDisplay, m_gcGc, LSN_C_SELECTION );
								::XFillRectangle( m_pdDisplay, m_pBack, m_gcGc, iInnerX - iShift, iY, unsigned( std::max( m_fFont.TextWidth( sLine ), 4 ) ), unsigned( iLineH ) );
							}
							CLinuxGui::SetColor( m_pdDisplay, m_gcGc, bSel ? CLinuxGui::LSN_C_HIGHLIGHT_TEXT : ui32Text );
							m_fFont.Draw( m_pBack, m_gcGc, iInnerX - iShift, iY + m_fFont.Ascent(), sLine );
							if ( bFocus && !_cControl.bSelectAll && !_cControl.bReadOnly && iLine == iCaretLine ) {
								CLinuxGui::SetColor( m_pdDisplay, m_gcGc, CLinuxGui::LSN_C_TEXT );
								const int iCx = iInnerX + iCaretPx - iShift;
								::XDrawLine( m_pdDisplay, m_pBack, m_gcGc, iCx, iY + 1, iCx, iY + iLineH - 2 );
							}
						}
						if ( sEnd >= _cControl.sText.size() ) { break; }
						sPos = sEnd + 1;
						++iLine;
					}
					::XSetClipMask( m_pdDisplay, m_gcGc, None );
					break;
				}
				const int iInnerX = _cControl.iX + 4, iInnerW = _cControl.iW - 8;
				const int iCaretPx = m_fFont.TextWidth( _cControl.sText.substr( 0, _cControl.sCaret ) );
				const int iShift = std::max( iCaretPx - iInnerW + 2, 0 );
				if ( bFocus && _cControl.bSelectAll && _cControl.sText.size() ) {
					CLinuxGui::SetColor( m_pdDisplay, m_gcGc, LSN_C_SELECTION );
					::XFillRectangle( m_pdDisplay, m_pBack, m_gcGc, iInnerX - iShift, _cControl.iY + 3, unsigned( std::min( m_fFont.TextWidth( _cControl.sText ), iInnerW ) ), unsigned( _cControl.iH - 6 ) );
					DrawText( iInnerX - iShift, _cControl.iY, iInnerW + iShift, _cControl.iH, _cControl.sText, CLinuxGui::LSN_C_HIGHLIGHT_TEXT, false );
				}
				else {
					XRectangle rClip = { short( iInnerX ), short( _cControl.iY ), static_cast<unsigned short>( iInnerW ), static_cast<unsigned short>( _cControl.iH ) };
					::XSetClipRectangles( m_pdDisplay, m_gcGc, 0, 0, &rClip, 1, Unsorted );
					if ( _cControl.sText.empty() && _cControl.sCue.size() ) {
						// An empty edit shows its cue (an example of what to enter).
						CLinuxGui::SetColor( m_pdDisplay, m_gcGc, CLinuxGui::LSN_C_DISABLED );
						m_fFont.Draw( m_pBack, m_gcGc, iInnerX, _cControl.iY + (_cControl.iH - m_fFont.Height()) / 2 + m_fFont.Ascent(), _cControl.sCue );
					}
					else {
						CLinuxGui::SetColor( m_pdDisplay, m_gcGc, ui32Text );
						m_fFont.Draw( m_pBack, m_gcGc, iInnerX - iShift, _cControl.iY + (_cControl.iH - m_fFont.Height()) / 2 + m_fFont.Ascent(), _cControl.sText );
					}
					::XSetClipMask( m_pdDisplay, m_gcGc, None );
				}
				if ( bFocus && !_cControl.bSelectAll && !_cControl.bReadOnly ) {
					CLinuxGui::SetColor( m_pdDisplay, m_gcGc, CLinuxGui::LSN_C_TEXT );
					const int iCx = iInnerX + iCaretPx - iShift;
					::XDrawLine( m_pdDisplay, m_pBack, m_gcGc, iCx, _cControl.iY + 4, iCx, _cControl.iY + _cControl.iH - 5 );
				}
				break;
			}
			case LSN_T_LIST : {
				Frame( _cControl.iX, _cControl.iY, _cControl.iW, _cControl.iH, CLinuxGui::LSN_C_LIGHT, bFocus ? LSN_C_FOCUS : LSN_C_BUTTON_BORDER );
				const int iRowH = ListRowH();
				int iY = _cControl.iY + 1;
				auto aRow = [&]( const std::string &_sRow, int _iY, uint32_t _ui32Color ) {
					if ( _cControl.vColumns.empty() ) {
						DrawText( _cControl.iX + 4, _iY, _cControl.iW - 8, iRowH, _sRow, _ui32Color, false );
						return;
					}
					size_t sStart = 0;
					int iX = _cControl.iX + 4;
					for ( size_t C = 0; C < _cControl.vColumns.size(); ++C ) {
						size_t sTab = _sRow.find( '\t', sStart );
						std::string sCell = _sRow.substr( sStart, sTab == std::string::npos ? std::string::npos : sTab - sStart );
						DrawText( iX, _iY, _cControl.vColumns[C] - 6, iRowH, sCell, _ui32Color, false );
						iX += _cControl.vColumns[C];
						if ( sTab == std::string::npos ) { break; }
						sStart = sTab + 1;
					}
				};
				if ( _cControl.vColumns.size() ) {
					Frame( _cControl.iX + 1, iY, _cControl.iW - 2, iRowH, CLinuxGui::LSN_C_FACE, LSN_C_GROUP );
					aRow( _cControl.sText, iY, CLinuxGui::LSN_C_TEXT );
					iY += iRowH;
				}
				const int iBottom = _cControl.iY + _cControl.iH - 1;
				for ( int I = _cControl.iScroll; I < int( _cControl.vItems.size() ) && iY + iRowH <= iBottom; ++I ) {
					uint32_t ui32Color = ui32Text;
					if ( size_t( I ) < _cControl.vRowColors.size() && (_cControl.vRowColors[size_t( I )] & 0xFF) ) {
						const uint32_t ui32Rgba = _cControl.vRowColors[size_t( I )];
						const uint32_t ui32A = ui32Rgba & 0xFF;
						auto aBlend = [&]( uint32_t _ui32Shift ) { return ((((ui32Rgba >> _ui32Shift) & 0xFF) * ui32A + 0xFF * (0xFF - ui32A)) / 0xFF) << (_ui32Shift - 8); };
						CLinuxGui::SetColor( m_pdDisplay, m_gcGc, aBlend( 24 ) | aBlend( 16 ) | aBlend( 8 ) );
						::XFillRectangle( m_pdDisplay, m_pBack, m_gcGc, _cControl.iX + 1, iY, unsigned( _cControl.iW - 2 ), unsigned( iRowH ) );
					}
					const bool bSelected = _cControl.bMulti ? (size_t( I ) < _cControl.vMarked.size() && _cControl.vMarked[size_t( I )]) : (I == _cControl.iSel);
					if ( bSelected ) {
						CLinuxGui::SetColor( m_pdDisplay, m_gcGc, LSN_C_SELECTION );
						::XFillRectangle( m_pdDisplay, m_pBack, m_gcGc, _cControl.iX + 1, iY, unsigned( _cControl.iW - 2 ), unsigned( iRowH ) );
						ui32Color = CLinuxGui::LSN_C_HIGHLIGHT_TEXT;
					}
					aRow( _cControl.vItems[size_t( I )], iY, ui32Color );
					iY += iRowH;
				}
				break;
			}
			case LSN_T_TABS : {
				auto vRects = TabRects( _cControl );
				const int iBottom = TabsBottom( _cControl );
				CLinuxGui::SetColor( m_pdDisplay, m_gcGc, LSN_C_BUTTON_BORDER );
				::XDrawRectangle( m_pdDisplay, m_pBack, m_gcGc, _cControl.iX, iBottom - 1, unsigned( _cControl.iW - 1 ), unsigned( _cControl.iY + _cControl.iH - iBottom ) );
				for ( size_t I = 0; I < vRects.size(); ++I ) {
					const XRectangle & rThis = vRects[I];
					const bool bSel = int( I ) == _cControl.iSel;
					Frame( rThis.x, rThis.y + (bSel ? 0 : 2), rThis.width, rThis.height - (bSel ? 0 : 2), bSel ? CLinuxGui::LSN_C_FACE : 0xE8E8E8, LSN_C_BUTTON_BORDER );
					if ( bSel ) {
						CLinuxGui::SetColor( m_pdDisplay, m_gcGc, CLinuxGui::LSN_C_FACE );
						::XDrawLine( m_pdDisplay, m_pBack, m_gcGc, rThis.x + 1, rThis.y + rThis.height - 1, rThis.x + rThis.width - 2, rThis.y + rThis.height - 1 );
					}
					int iTx = rThis.x + 10;
					if ( int( I ) == _cControl.iCheckTab ) {
						const int iBox = 13, iBy = rThis.y + (rThis.height - iBox) / 2 + 1;
						Frame( iTx, iBy, iBox, iBox, CLinuxGui::LSN_C_LIGHT, 0x333333 );
						if ( _cControl.bTabChecked ) {
							CLinuxGui::SetColor( m_pdDisplay, m_gcGc, 0x333333 );
							XPoint pPoints[] = { { short( iTx + 3 ), short( iBy + 6 ) }, { short( iTx + 5 ), short( iBy + 9 ) }, { short( iTx + 10 ), short( iBy + 3 ) } };
							::XSetLineAttributes( m_pdDisplay, m_gcGc, 2, LineSolid, CapRound, JoinRound );
							::XDrawLines( m_pdDisplay, m_pBack, m_gcGc, pPoints, 3, CoordModeOrigin );
							::XSetLineAttributes( m_pdDisplay, m_gcGc, 0, LineSolid, CapButt, JoinMiter );
						}
						iTx += 20;
					}
					DrawText( iTx, rThis.y + 1, rThis.x + rThis.width - iTx, rThis.height, _cControl.vItems[I], CLinuxGui::LSN_C_TEXT, false );
				}
				break;
			}
			case LSN_T_TRACK : {
				const int iMid = _cControl.iY + _cControl.iH / 2;
				Frame( _cControl.iX + 4, iMid - 2, _cControl.iW - 8, 4, LSN_C_DISABLED_FACE, LSN_C_DISABLED_BORDER );
				const int iMax = std::max( _cControl.iMax, 1 );
				const int iThumb = _cControl.iX + 4 + int( int64_t( _cControl.iW - 16 ) * std::clamp( _cControl.iSel, 0, iMax ) / iMax );
				Frame( iThumb, _cControl.iY + 2, 8, _cControl.iH - 4, _cControl.bEnabled ? LSN_C_BUTTON : LSN_C_DISABLED_FACE, LSN_C_DISABLED_BORDER );
				break;
			}
		}
	}

	/**
	 * Handles an X event for the dialog window.
	 *
	 * \param _eEvent The event.
	 */
	void CLinuxDialog::HandleEvent( XEvent &_eEvent ) {
		switch ( _eEvent.type ) {
			case Expose : {
				if ( _eEvent.xexpose.count == 0 ) { m_bDirty = true; }
				break;
			}
			case MapNotify : {
				::XSetInputFocus( m_pdDisplay, m_wWindow, RevertToParent, CurrentTime );
				break;
			}
			case ConfigureNotify : {
				if ( m_bResizable && (_eEvent.xconfigure.width != m_iW || _eEvent.xconfigure.height != m_iH) ) {
					Resize( _eEvent.xconfigure.width, _eEvent.xconfigure.height );
				}
				break;
			}
			case ClientMessage : {
				if ( Atom( _eEvent.xclient.data.l[0] ) == m_aDelete ) {
					if ( fClose ) { fClose(); }
					else { End( 0 ); }
				}
				break;
			}
			case ButtonPress : {
				HideTip( true );
				Press( _eEvent.xbutton );
				break;
			}
			case LeaveNotify : {
				HideTip( false );
				m_iTipCtrl = -1;
				break;
			}
			case ButtonRelease : {
				m_iDragTrack = 0;
				Release( _eEvent.xbutton );
				break;
			}
			case MotionNotify : {
				if ( m_iDragTrack ) {
					if ( LSN_CONTROL * pcTrack = Find( m_iDragTrack ) ) { TrackTo( (*pcTrack), _eEvent.xmotion.x ); }
				}
				TipMotion( _eEvent.xmotion.x, _eEvent.xmotion.y, _eEvent.xmotion.x_root, _eEvent.xmotion.y_root );
				break;
			}
			case KeyPress : {
				HideTip( true );
				OnKeyPress( _eEvent.xkey );
				break;
			}
			default : {}
		}
	}

	/**
	 * Handles a mouse-button press.
	 *
	 * \param _beEvent The event.
	 */
	void CLinuxDialog::Press( const XButtonEvent &_beEvent ) {
		LSN_CONTROL * pcHit = Hit( _beEvent.x, _beEvent.y );
		if ( _beEvent.button == Button4 || _beEvent.button == Button5 ) {
			if ( pcHit && pcHit->tType == LSN_T_LIST ) {
				pcHit->iScroll = std::max( pcHit->iScroll + (_beEvent.button == Button4 ? -3 : 3), 0 );
				const int iVisible = std::max( (pcHit->iH - 2 - (pcHit->vColumns.size() ? ListRowH() : 0)) / ListRowH(), 1 );
				pcHit->iScroll = std::min( pcHit->iScroll, std::max( int( pcHit->vItems.size() ) - iVisible, 0 ) );
				m_bDirty = true;
			}
			else if ( pcHit && pcHit->tType == LSN_T_EDIT && pcHit->bMultiLine ) {
				const int iLines = LineIndex( pcHit->sText, pcHit->sText.size() ) + 1;
				pcHit->iScroll = std::clamp( pcHit->iScroll + (_beEvent.button == Button4 ? -3 : 3), 0, std::max( iLines - EditLines( (*pcHit) ), 0 ) );
				m_bDirty = true;
			}
			return;
		}
		if ( _beEvent.button == Button3 ) {
			if ( pcHit && pcHit->bEnabled && fContext ) { fContext( pcHit->iId, _beEvent.x, _beEvent.y ); }
			return;
		}
		if ( _beEvent.button != Button1 ) { return; }
		if ( fMouseDown ) { fMouseDown( (pcHit && pcHit->bEnabled) ? pcHit->iId : 0 ); }
		pcHit = Hit( _beEvent.x, _beEvent.y );
		if ( !pcHit || !pcHit->bEnabled ) { return; }
		const int iId = pcHit->iId;
		switch ( pcHit->tType ) {
			case LSN_T_BUTTON : {
				m_iPressed = iId;
				SetFocus( iId );
				break;
			}
			case LSN_T_CHECK : {
				SetFocus( iId );
				pcHit->bChecked = pcHit->bMixed || !pcHit->bChecked;
				pcHit->bMixed = false;
				Notify( iId, LSN_E_CHANGE );
				break;
			}
			case LSN_T_RADIO : {
				SetFocus( iId );
				if ( !pcHit->bChecked ) {
					for ( auto & upThis : m_vControls ) {
						if ( upThis->tType == LSN_T_RADIO && upThis->iGroup == pcHit->iGroup ) { upThis->bChecked = false; }
					}
					pcHit->bChecked = true;
					Notify( iId, LSN_E_CHANGE );
				}
				break;
			}
			case LSN_T_COMBO : {
				SetFocus( iId );
				OpenCombo( (*pcHit) );
				break;
			}
			case LSN_T_TRACK : {
				m_iDragTrack = iId;
				TrackTo( (*pcHit), _beEvent.x );
				break;
			}
			case LSN_T_EDIT : {
				if ( pcHit->bMultiLine ) {
					SetFocus( iId );
					const int iLines = LineIndex( pcHit->sText, pcHit->sText.size() ) + 1;
					const int iLine = std::clamp( pcHit->iScroll + (_beEvent.y - pcHit->iY - 2) / m_fFont.Height(), 0, iLines - 1 );
					size_t sStart = 0;
					for ( int I = 0; I < iLine; ++I ) { sStart = LineEnd( pcHit->sText, sStart ) + 1; }
					pcHit->sCaret = PosAtX( m_fFont, pcHit->sText, sStart, LineEnd( pcHit->sText, sStart ), _beEvent.x - (pcHit->iX + 4) );
					ShowCaret( (*pcHit) );
					m_bDirty = true;
					break;
				}
				SetFocus( iId );
				int iBest = 0;
				const int iRel = _beEvent.x - (pcHit->iX + 4);
				size_t sPos = 0;
				pcHit->sCaret = 0;
				while ( sPos < pcHit->sText.size() ) {
					size_t sNext = NextChar( pcHit->sText, sPos );
					const int iW = m_fFont.TextWidth( pcHit->sText.substr( 0, sNext ) );
					if ( iW - (iW - iBest) / 2 > iRel ) { break; }
					iBest = iW;
					sPos = sNext;
					pcHit->sCaret = sPos;
				}
				break;
			}
			case LSN_T_LIST : {
				SetFocus( iId );
				int iRowY = _beEvent.y - pcHit->iY - 1 - (pcHit->vColumns.size() ? ListRowH() : 0);
				if ( iRowY < 0 ) { break; }
				const int iRow = pcHit->iScroll + iRowY / ListRowH();
				pcHit->iClickX = _beEvent.x - pcHit->iX;
				const bool bDouble = pcHit->bDoubleClick && m_iLastClickId == iId && m_iLastClickRow == iRow && _beEvent.time - m_tLastClick < 400 &&
					iRow < int( pcHit->vItems.size() );
				m_iLastClickId = iId;
				m_iLastClickRow = bDouble ? -1 : iRow;
				m_tLastClick = _beEvent.time;
				if ( bDouble ) {
					Notify( iId, LSN_E_CLICK );
					break;
				}
				if ( pcHit->bMulti ) {
					if ( iRow >= int( pcHit->vItems.size() ) ) { break; }
					pcHit->vMarked.resize( pcHit->vItems.size() );
					if ( (_beEvent.state & ShiftMask) && pcHit->iAnchor >= 0 ) {
						if ( !(_beEvent.state & ControlMask) ) { std::fill( pcHit->vMarked.begin(), pcHit->vMarked.end(), uint8_t( 0 ) ); }
						for ( int I = std::min( iRow, pcHit->iAnchor ); I <= std::max( iRow, pcHit->iAnchor ) && I < int( pcHit->vMarked.size() ); ++I ) { pcHit->vMarked[size_t( I )] = 1; }
					}
					else if ( _beEvent.state & ControlMask ) {
						pcHit->vMarked[size_t( iRow )] = !pcHit->vMarked[size_t( iRow )];
						pcHit->iAnchor = iRow;
					}
					else {
						std::fill( pcHit->vMarked.begin(), pcHit->vMarked.end(), uint8_t( 0 ) );
						pcHit->vMarked[size_t( iRow )] = 1;
						pcHit->iAnchor = iRow;
					}
					pcHit->iSel = iRow;
					Notify( iId, LSN_E_CHANGE );
					break;
				}
				if ( iRow < int( pcHit->vItems.size() ) && iRow != pcHit->iSel ) {
					pcHit->iSel = iRow;
					Notify( iId, LSN_E_CHANGE );
				}
				break;
			}
			case LSN_T_TABS : {
				auto vRects = TabRects( (*pcHit) );
				for ( size_t I = 0; I < vRects.size(); ++I ) {
					const XRectangle & rThis = vRects[I];
					if ( _beEvent.x < rThis.x || _beEvent.x >= rThis.x + rThis.width || _beEvent.y < rThis.y || _beEvent.y >= rThis.y + rThis.height ) { continue; }
					if ( int( I ) == pcHit->iCheckTab && _beEvent.x >= rThis.x + 6 && _beEvent.x < rThis.x + 28 ) {
						pcHit->bTabChecked = !pcHit->bTabChecked;
						m_bDirty = true;
						Notify( iId, LSN_E_CHECK );
					}
					else if ( int( I ) != pcHit->iSel ) {
						pcHit->iSel = int( I );
						m_iFocus = 0;
						m_bDirty = true;
						Notify( iId, LSN_E_CHANGE );
					}
					break;
				}
				break;
			}
			default : {}
		}
		m_bDirty = true;
	}

	/**
	 * Moves the thumb of a slider to a point and notifies the change.
	 *
	 * \param _cControl The slider.
	 * \param _iX The X coordinate of the point.
	 */
	void CLinuxDialog::TrackTo( LSN_CONTROL &_cControl, int _iX ) {
		const int iSpan = std::max( _cControl.iW - 16, 1 );
		const int iPos = int( std::clamp<int64_t>( (int64_t( _iX - _cControl.iX - 8 ) * _cControl.iMax + iSpan / 2) / iSpan, 0, _cControl.iMax ) );
		if ( iPos != _cControl.iSel ) {
			_cControl.iSel = iPos;
			m_bDirty = true;
			Notify( _cControl.iId, LSN_E_CHANGE );
		}
	}

	/**
	 * Handles a mouse-button release, clicking the pressed control if the pointer is still over it.
	 *
	 * \param _beEvent The event.
	 */
	void CLinuxDialog::Release( const XButtonEvent &_beEvent ) {
		if ( _beEvent.button != Button1 || !m_iPressed ) { return; }
		const int iId = m_iPressed;
		m_iPressed = 0;
		m_bDirty = true;
		LSN_CONTROL * pcThis = Find( iId );
		if ( pcThis && pcThis->bEnabled && Visible( (*pcThis) ) && In( (*pcThis), _beEvent.x, _beEvent.y ) ) { Notify( iId, LSN_E_CLICK ); }
	}

	/**
	 * Handles a key press:  focus navigation, the default and cancel buttons, and keys for the focused control.
	 *
	 * \param _keEvent The event.
	 */
	void CLinuxDialog::OnKeyPress( XKeyEvent &_keEvent ) {
		if ( fKey && fKey( _keEvent ) ) {
			m_bDirty = true;
			return;
		}
		const KeySym ksKey = ::XLookupKeysym( &_keEvent, 0 );
		LSN_CONTROL * pcFocus = Find( m_iFocus );
		if ( pcFocus && (!pcFocus->bEnabled || !Visible( (*pcFocus) )) ) { pcFocus = nullptr; }
		if ( ksKey == XK_Escape ) {
			if ( iCancel ) { Notify( iCancel, LSN_E_CLICK ); }
			else if ( fClose ) { fClose(); }
			return;
		}
		if ( ksKey == XK_Tab || ksKey == XK_ISO_Left_Tab ) {
			std::vector<LSN_CONTROL *> vFocusable;
			for ( auto & upThis : m_vControls ) {
				if ( !upThis->iId || !upThis->bEnabled || !Visible( (*upThis) ) ) { continue; }
				if ( upThis->tType == LSN_T_LABEL || upThis->tType == LSN_T_GROUP || upThis->tType == LSN_T_TRACK || upThis->tType == LSN_T_TABS ) { continue; }
				vFocusable.push_back( upThis.get() );
			}
			if ( vFocusable.empty() ) { return; }
			const bool bBack = ksKey == XK_ISO_Left_Tab || (_keEvent.state & ShiftMask);
			size_t sIdx = 0;
			for ( size_t I = 0; I < vFocusable.size(); ++I ) {
				if ( vFocusable[I] == pcFocus ) {
					sIdx = bBack ? (I + vFocusable.size() - 1) % vFocusable.size() : (I + 1) % vFocusable.size();
					break;
				}
			}
			SetFocus( vFocusable[sIdx]->iId, vFocusable[sIdx]->tType == LSN_T_EDIT );
			return;
		}
		if ( pcFocus && pcFocus->tType == LSN_T_EDIT ) {
			EditKey( (*pcFocus), _keEvent );
			return;
		}
		if ( ksKey == XK_Return || ksKey == XK_KP_Enter ) {
			if ( pcFocus && pcFocus->tType == LSN_T_BUTTON ) { Notify( pcFocus->iId, LSN_E_CLICK ); }
			else if ( iDefault ) { Notify( iDefault, LSN_E_CLICK ); }
			return;
		}
		if ( !pcFocus ) { return; }
		if ( ksKey == XK_space ) {
			switch ( pcFocus->tType ) {
				case LSN_T_BUTTON : { Notify( pcFocus->iId, LSN_E_CLICK ); break; }
				case LSN_T_CHECK : {
					pcFocus->bChecked = pcFocus->bMixed || !pcFocus->bChecked;
					pcFocus->bMixed = false;
					m_bDirty = true;
					Notify( pcFocus->iId, LSN_E_CHANGE );
					break;
				}
				case LSN_T_COMBO : { OpenCombo( (*pcFocus) ); break; }
				default : {}
			}
			return;
		}
		if ( ksKey == XK_Up || ksKey == XK_Down ) {
			if ( pcFocus->tType == LSN_T_LIST || pcFocus->tType == LSN_T_COMBO ) {
				int iNew = std::clamp( pcFocus->iSel + (ksKey == XK_Up ? -1 : 1), 0, int( pcFocus->vItems.size() ) - 1 );
				if ( iNew != pcFocus->iSel && iNew >= 0 ) {
					if ( pcFocus->tType == LSN_T_LIST && pcFocus->bMulti ) {
						pcFocus->vMarked.assign( pcFocus->vItems.size(), 0 );
						pcFocus->vMarked[size_t( iNew )] = 1;
						pcFocus->iAnchor = iNew;
					}
					SetItems( pcFocus->iId, pcFocus->vItems, iNew );
					Notify( pcFocus->iId, LSN_E_CHANGE );
				}
			}
		}
	}

	/**
	 * Handles a key press in an edit control.
	 *
	 * \param _cControl The edit control.
	 * \param _keEvent The event.
	 */
	void CLinuxDialog::EditKey( LSN_CONTROL &_cControl, XKeyEvent &_keEvent ) {
		char szBuffer[32] = {};
		KeySym ksKey = 0;
		const int iLen = ::XLookupString( &_keEvent, szBuffer, sizeof( szBuffer ) - 1, &ksKey, nullptr );
		const std::string sOld = _cControl.sText;
		const bool bCtrl = (_keEvent.state & ControlMask) != 0;
		auto aDeleteSelection = [&]() {
			if ( _cControl.bSelectAll ) {
				_cControl.sText.clear();
				_cControl.sCaret = 0;
				_cControl.bSelectAll = false;
				return true;
			}
			return false;
		};
		auto aInsert = [&]( std::string _sIns ) {
			_sIns.erase( std::remove( _sIns.begin(), _sIns.end(), '\r' ), _sIns.end() );
			for ( auto & cThis : _sIns ) {
				if ( cThis == '\t' || (cThis == '\n' && !_cControl.bMultiLine) ) { cThis = ' '; }
			}
			if ( _sIns.empty() ) { return; }
			aDeleteSelection();
			if ( _cControl.sText.size() + _sIns.size() > _cControl.sMaxLen ) {
				_sIns.resize( _cControl.sMaxLen > _cControl.sText.size() ? _cControl.sMaxLen - _cControl.sText.size() : 0 );
				while ( _sIns.size() && (static_cast<unsigned char>(_sIns.back()) & 0xC0) == 0x80 ) { _sIns.pop_back(); }
				if ( _sIns.size() && (static_cast<unsigned char>(_sIns.back()) & 0xC0) == 0xC0 ) { _sIns.pop_back(); }
			}
			_cControl.sText.insert( _cControl.sCaret, _sIns );
			_cControl.sCaret += _sIns.size();
		};
		auto aVertical = [&]( int _iLines ) {
			_cControl.bSelectAll = false;
			const size_t sStart = LineStart( _cControl.sText, _cControl.sCaret );
			const int iX = m_fFont.TextWidth( _cControl.sText.substr( sStart, _cControl.sCaret - sStart ) );
			size_t sTarget = sStart;
			for ( int I = 0; I < std::abs( _iLines ); ++I ) {
				if ( _iLines < 0 ) {
					if ( !sTarget ) { break; }
					sTarget = LineStart( _cControl.sText, sTarget - 1 );
				}
				else {
					const size_t sEnd = LineEnd( _cControl.sText, sTarget );
					if ( sEnd >= _cControl.sText.size() ) { break; }
					sTarget = sEnd + 1;
				}
			}
			_cControl.sCaret = PosAtX( m_fFont, _cControl.sText, sTarget, LineEnd( _cControl.sText, sTarget ), iX );
		};
		if ( bCtrl && (ksKey == XK_a || ksKey == XK_A) ) {
			_cControl.bSelectAll = true;
			m_bDirty = true;
			return;
		}
		if ( bCtrl && (ksKey == XK_c || ksKey == XK_C || ksKey == XK_Insert) ) {
			if ( _cControl.bSelectAll && _cControl.sText.size() ) { CopyText( _cControl.sText ); }
			return;
		}
		if ( bCtrl && (ksKey == XK_x || ksKey == XK_X) ) {
			if ( _cControl.bSelectAll && _cControl.sText.size() ) {
				CopyText( _cControl.sText );
				if ( !_cControl.bReadOnly ) { aDeleteSelection(); }
			}
		}
		else if ( (bCtrl && (ksKey == XK_v || ksKey == XK_V)) || ((_keEvent.state & ShiftMask) && ksKey == XK_Insert) ) {
			if ( !_cControl.bReadOnly ) { aInsert( PasteText() ); }
		}
		else {
			switch ( ksKey ) {
				case XK_Return : {}				LSN_FALLTHROUGH
				case XK_KP_Enter : {
					if ( _cControl.bMultiLine ) {
						if ( !_cControl.bReadOnly ) { aInsert( "\n" ); }
						break;
					}
					if ( iDefault ) { Notify( iDefault, LSN_E_CLICK ); }
					return;
				}
				case XK_Left : {
					_cControl.bSelectAll = false;
					_cControl.sCaret = PrevChar( _cControl.sText, _cControl.sCaret );
					break;
				}
				case XK_Right : {
					_cControl.bSelectAll = false;
					_cControl.sCaret = NextChar( _cControl.sText, _cControl.sCaret );
					break;
				}
				case XK_Up : {
					if ( !_cControl.bMultiLine ) { return; }
					aVertical( -1 );
					break;
				}
				case XK_Down : {
					if ( !_cControl.bMultiLine ) { return; }
					aVertical( 1 );
					break;
				}
				case XK_Page_Up : {
					if ( !_cControl.bMultiLine ) { return; }
					aVertical( -EditLines( _cControl ) );
					break;
				}
				case XK_Page_Down : {
					if ( !_cControl.bMultiLine ) { return; }
					aVertical( EditLines( _cControl ) );
					break;
				}
				case XK_Home : {
					_cControl.bSelectAll = false;
					_cControl.sCaret = (_cControl.bMultiLine && !bCtrl) ? LineStart( _cControl.sText, _cControl.sCaret ) : 0;
					break;
				}
				case XK_End : {
					_cControl.bSelectAll = false;
					_cControl.sCaret = (_cControl.bMultiLine && !bCtrl) ? LineEnd( _cControl.sText, _cControl.sCaret ) : _cControl.sText.size();
					break;
				}
				case XK_BackSpace : {
					if ( _cControl.bReadOnly ) { return; }
					if ( !aDeleteSelection() && _cControl.sCaret ) {
						size_t sPrev = PrevChar( _cControl.sText, _cControl.sCaret );
						_cControl.sText.erase( sPrev, _cControl.sCaret - sPrev );
						_cControl.sCaret = sPrev;
					}
					break;
				}
				case XK_Delete : {
					if ( _cControl.bReadOnly ) { return; }
					if ( !aDeleteSelection() && _cControl.sCaret < _cControl.sText.size() ) {
						size_t sNext = NextChar( _cControl.sText, _cControl.sCaret );
						_cControl.sText.erase( _cControl.sCaret, sNext - _cControl.sCaret );
					}
					break;
				}
				default : {
					if ( _cControl.bReadOnly || bCtrl ) { return; }
					if ( iLen <= 0 || static_cast<unsigned char>(szBuffer[0]) < 0x20 || szBuffer[0] == 0x7F ) { return; }
					aInsert( Latin1ToUtf8( szBuffer, iLen ) );
				}
			}
		}
		if ( _cControl.bMultiLine ) { ShowCaret( _cControl ); }
		m_bDirty = true;
		if ( sOld != _cControl.sText ) { Notify( _cControl.iId, LSN_E_CHANGE ); }
	}

	/**
	 * Moves and sizes the controls of a resizable dialog for a new size of the dialog.
	 *
	 * \param _iW The new width.
	 * \param _iH The new height.
	 */
	void CLinuxDialog::Resize( int _iW, int _iH ) {
		m_iW = std::max( _iW, 1 );
		m_iH = std::max( _iH, 1 );
		const float fDx = float( std::max( m_iW - m_iBaseW, 0 ) );
		const float fDy = float( std::max( m_iH - m_iBaseH, 0 ) );
		for ( auto & upThis : m_vControls ) {
			LSN_CONTROL & cThis = (*upThis);
			const int iLeft = cThis.rBase.iX + int( fDx * cThis.fMoveL );
			const int iRight = cThis.rBase.iX + cThis.rBase.iW + int( fDx * cThis.fMoveR );
			const int iTop = cThis.rBase.iY + int( fDy * cThis.fMoveT );
			const int iBottom = cThis.rBase.iY + cThis.rBase.iH + int( fDy * cThis.fMoveB );
			cThis.iX = iLeft;
			cThis.iY = iTop;
			cThis.iW = std::max( iRight - iLeft, 1 );
			cThis.iH = std::max( iBottom - iTop, 1 );
			if ( cThis.vBaseColumns.size() && cThis.vColumns.size() == cThis.vBaseColumns.size() ) {
				cThis.vColumns = cThis.vBaseColumns;
				cThis.vColumns[0] += cThis.iW - cThis.rBase.iW;
			}
			if ( cThis.tType == LSN_T_EDIT && cThis.bMultiLine ) { ShowCaret( cThis ); }
		}
		if ( m_pBack ) { ::XFreePixmap( m_pdDisplay, m_pBack ); }
		m_pBack = ::XCreatePixmap( m_pdDisplay, m_wWindow, unsigned( m_iW ), unsigned( m_iH ), unsigned( DefaultDepth( m_pdDisplay, DefaultScreen( m_pdDisplay ) ) ) );
		m_bDirty = true;
	}

	/**
	 * Scrolls a multi-line edit so that its caret is visible.
	 *
	 * \param _cControl The edit control.
	 */
	void CLinuxDialog::ShowCaret( LSN_CONTROL &_cControl ) {
		if ( !_cControl.bMultiLine ) { return; }
		const int iLine = LineIndex( _cControl.sText, _cControl.sCaret );
		const int iVisible = EditLines( _cControl );
		if ( iLine < _cControl.iScroll ) { _cControl.iScroll = iLine; }
		else if ( iLine >= _cControl.iScroll + iVisible ) { _cControl.iScroll = iLine - iVisible + 1; }
		const int iLines = LineIndex( _cControl.sText, _cControl.sText.size() ) + 1;
		_cControl.iScroll = std::clamp( _cControl.iScroll, 0, std::max( iLines - iVisible, 0 ) );
	}

	/**
	 * Puts text on the clipboard (CLIPBOARD).
	 *
	 * \param _sText The UTF-8 text.
	 */
	void CLinuxDialog::CopyText( const std::string &_sText ) {
		if ( !s_wClipboard ) {
			s_pdClipboard = m_pdDisplay;
			s_wClipboard = ::XCreateSimpleWindow( m_pdDisplay, DefaultRootWindow( m_pdDisplay ), 0, 0, 1, 1, 0, 0, 0 );
		}
		s_sClipboard = _sText;
		::XSetSelectionOwner( m_pdDisplay, ::XInternAtom( m_pdDisplay, "CLIPBOARD", False ), s_wClipboard, CurrentTime );
		::XFlush( m_pdDisplay );
	}

	/**
	 * Gets the text on the clipboard (CLIPBOARD), waiting briefly for its owner to send it.
	 *
	 * \return Returns the UTF-8 text, or an empty string if there is none.
	 */
	std::string CLinuxDialog::PasteText() {
		const Atom aClipboard = ::XInternAtom( m_pdDisplay, "CLIPBOARD", False );
		const Window wOwner = ::XGetSelectionOwner( m_pdDisplay, aClipboard );
		if ( wOwner == None ) { return std::string(); }
		if ( s_wClipboard && wOwner == s_wClipboard ) { return s_sClipboard; }
		const Atom aProp = ::XInternAtom( m_pdDisplay, "LSN_PASTE", False );
		const Atom aIncr = ::XInternAtom( m_pdDisplay, "INCR", False );
		auto aFetch = [&]( Atom _aTarget, std::string &_sOut ) -> bool {
			::XConvertSelection( m_pdDisplay, aClipboard, _aTarget, aProp, m_wWindow, CurrentTime );
			::XFlush( m_pdDisplay );
			for ( int I = 0; I < 200; ++I ) {
				XEvent eEvent;
				if ( ::XCheckTypedWindowEvent( m_pdDisplay, m_wWindow, SelectionNotify, &eEvent ) ) {
					if ( eEvent.xselection.property == None ) { return false; }
					Atom aType = None;
					int iFormat = 0;
					unsigned long ulItems = 0, ulAfter = 0;
					unsigned char * pucData = nullptr;
					bool bRet = false;
					if ( ::XGetWindowProperty( m_pdDisplay, m_wWindow, aProp, 0, 0x400000, True, AnyPropertyType, &aType, &iFormat, &ulItems, &ulAfter,
						&pucData ) == Success && pucData ) {
						if ( iFormat == 8 && aType != aIncr ) {
							_sOut.assign( reinterpret_cast<const char *>(pucData), ulItems );
							bRet = true;
						}
						::XFree( pucData );
					}
					return bRet;
				}
				std::this_thread::sleep_for( std::chrono::milliseconds( 5 ) );
			}
			return false;
		};
		std::string sRet;
		if ( aFetch( ::XInternAtom( m_pdDisplay, "UTF8_STRING", False ), sRet ) ) { return sRet; }
		if ( aFetch( XA_STRING, sRet ) ) { return Latin1ToUtf8( sRet.data(), int( sRet.size() ) ); }
		return std::string();
	}

	/**
	 * Handles the X events that serve the clipboard (requests for the text copied from an edit).  Every event loop of the application
	 *	passes its events here first.
	 *
	 * \param _eEvent The event.
	 * \return Returns true if the event was a clipboard event (and was handled).
	 */
	bool CLinuxDialog::HandleClipboardEvent( XEvent &_eEvent ) {
		if ( !s_wClipboard || _eEvent.xany.window != s_wClipboard ) { return false; }
		Display * pdDisplay = s_pdClipboard;
		switch ( _eEvent.type ) {
			case SelectionClear : {
				s_sClipboard.clear();
				return true;
			}
			case SelectionRequest : {
				const XSelectionRequestEvent & sreRequest = _eEvent.xselectionrequest;
				const Atom aUtf8 = ::XInternAtom( pdDisplay, "UTF8_STRING", False );
				const Atom aTargets = ::XInternAtom( pdDisplay, "TARGETS", False );
				const Atom aText = ::XInternAtom( pdDisplay, "TEXT", False );
				const Atom aProp = sreRequest.property != None ? sreRequest.property : sreRequest.target;
				XEvent eReply = {};
				eReply.xselection.type = SelectionNotify;
				eReply.xselection.display = pdDisplay;
				eReply.xselection.requestor = sreRequest.requestor;
				eReply.xselection.selection = sreRequest.selection;
				eReply.xselection.target = sreRequest.target;
				eReply.xselection.time = sreRequest.time;
				eReply.xselection.property = None;
				if ( sreRequest.target == aTargets ) {
					const Atom aList[] = { aTargets, aUtf8, XA_STRING, aText };
					::XChangeProperty( pdDisplay, sreRequest.requestor, aProp, XA_ATOM, 32, PropModeReplace, reinterpret_cast<const unsigned char *>(aList),
						int( std::size( aList ) ) );
					eReply.xselection.property = aProp;
				}
				else if ( sreRequest.target == aUtf8 || sreRequest.target == aText ) {
					::XChangeProperty( pdDisplay, sreRequest.requestor, aProp, aUtf8, 8, PropModeReplace,
						reinterpret_cast<const unsigned char *>(s_sClipboard.data()), int( s_sClipboard.size() ) );
					eReply.xselection.property = aProp;
				}
				else if ( sreRequest.target == XA_STRING ) {
					const std::string sLatin1 = Utf8ToLatin1( s_sClipboard );
					::XChangeProperty( pdDisplay, sreRequest.requestor, aProp, XA_STRING, 8, PropModeReplace,
						reinterpret_cast<const unsigned char *>(sLatin1.data()), int( sLatin1.size() ) );
					eReply.xselection.property = aProp;
				}
				::XSendEvent( pdDisplay, sreRequest.requestor, False, NoEventMask, &eReply );
				::XFlush( pdDisplay );
				return true;
			}
			default : { return true; }
		}
	}

	/**
	 * Shows a pop-up menu and waits for a choice.
	 *
	 * \param _vItems The items of the menu.
	 * \param _iX The X position of the menu, relative to the dialog.
	 * \param _iY The Y position of the menu, relative to the dialog.
	 * \return Returns the ID of the chosen item, or 0 if the menu was dismissed.
	 */
	uint32_t CLinuxDialog::Popup( const std::vector<LSN_MENU_ITEM> &_vItems, int _iX, int _iY ) {
		if ( _vItems.empty() ) { return 0; }
		int iRootX = 0, iRootY = 0;
		CLinuxGui::RootPos( m_pdDisplay, m_wWindow, iRootX, iRootY );
		Draw();
		int iSwitch = -1;
		const uint32_t ui32Sel = CLinuxMenus::Track( m_pdDisplay, m_fFont, _vItems, iRootX + _iX, iRootY + _iY,
			[this]() {
				if ( fIdle ) { fIdle(); }
				if ( fAppIdle ) { fAppIdle(); }
				if ( m_bDirty ) { Draw(); }
			},
			[this]( XEvent &_eEvent ) {
				if ( _eEvent.xany.window == m_wWindow ) {
					if ( _eEvent.type == Expose ) { m_bDirty = true; }
					return;
				}
				Route( _eEvent );
			}, nullptr, iSwitch );
		m_bDirty = true;
		return ui32Sel;
	}

	/**
	 * Tracks the pointer for tooltips.
	 *
	 * \param _iX The horizontal position of the pointer in the dialog.
	 * \param _iY The vertical position of the pointer in the dialog.
	 * \param _iRootX The horizontal position of the pointer on the root window.
	 * \param _iRootY The vertical position of the pointer on the root window.
	 */
	void CLinuxDialog::TipMotion( int _iX, int _iY, int _iRootX, int _iRootY ) {
		int iFound = -1;
		for ( size_t I = m_vControls.size(); I--; ) {
			const LSN_CONTROL & cThis = (*m_vControls[I]);
			if ( cThis.sTip.empty() || cThis.tType == LSN_T_GROUP || !Visible( cThis ) ) { continue; }
			if ( _iX >= cThis.iX && _iY >= cThis.iY && _iX < cThis.iX + cThis.iW && _iY < cThis.iY + cThis.iH ) {
				iFound = int( I );
				break;
			}
		}
		if ( iFound != m_iTipCtrl ) {
			HideTip( false );
			m_bTipBlocked = false;
			m_iTipCtrl = iFound;
			m_tpHover = std::chrono::steady_clock::now();
		}
		else if ( !m_wTip ) {
			m_tpHover = std::chrono::steady_clock::now();
		}
		m_iTipRootX = _iRootX;
		m_iTipRootY = _iRootY;
	}

	/**
	 * Shows the tooltip of m_iTipCtrl once the pointer has rested over it long enough.
	 */
	void CLinuxDialog::TipIdle() {
		if ( m_wTip || m_bTipBlocked || m_iTipCtrl < 0 || size_t( m_iTipCtrl ) >= m_vControls.size() ) { return; }
		if ( std::chrono::steady_clock::now() - m_tpHover < std::chrono::milliseconds( 600 ) ) { return; }
		const LSN_CONTROL & cThis = (*m_vControls[size_t( m_iTipCtrl )]);
		if ( cThis.sTip.empty() || !Visible( cThis ) ) { return; }
		m_vTipLines = Wrap( m_fFont, cThis.sTip, 420 );
		int iTextW = 0;
		for ( const auto & sLine : m_vTipLines ) { iTextW = std::max( iTextW, m_fFont.TextWidth( sLine ) ); }
		const int iW = iTextW + 12;
		const int iH = int( m_vTipLines.size() ) * m_fFont.Height() + 8;
		const int iScreen = DefaultScreen( m_pdDisplay );
		int iX = m_iTipRootX + 12, iY = m_iTipRootY + 20;
		if ( iX + iW > DisplayWidth( m_pdDisplay, iScreen ) ) { iX = std::max( DisplayWidth( m_pdDisplay, iScreen ) - iW, 0 ); }
		if ( iY + iH > DisplayHeight( m_pdDisplay, iScreen ) ) { iY = std::max( m_iTipRootY - iH - 4, 0 ); }
		XSetWindowAttributes swaAttr;
		swaAttr.override_redirect = True;
		swaAttr.save_under = True;
		swaAttr.background_pixel = CLinuxGui::Pixel( DefaultVisual( m_pdDisplay, iScreen ), 0xFFFFE1 );
		swaAttr.border_pixel = CLinuxGui::Pixel( DefaultVisual( m_pdDisplay, iScreen ), 0x767676 );
		swaAttr.event_mask = ExposureMask;
		m_wTip = ::XCreateWindow( m_pdDisplay, RootWindow( m_pdDisplay, iScreen ), iX, iY, unsigned( iW ), unsigned( iH ), 1,
			CopyFromParent, InputOutput, CopyFromParent, CWOverrideRedirect | CWSaveUnder | CWBackPixel | CWBorderPixel | CWEventMask, &swaAttr );
		::XMapRaised( m_pdDisplay, m_wTip );
		DrawTip();
	}

	/**
	 * Hides the tooltip.
	 *
	 * \param _bBlock If true, the tooltip is not shown again until the pointer moves to another control.
	 */
	void CLinuxDialog::HideTip( bool _bBlock ) {
		if ( _bBlock ) { m_bTipBlocked = true; }
		if ( m_wTip ) {
			::XDestroyWindow( m_pdDisplay, m_wTip );
			::XFlush( m_pdDisplay );
			m_wTip = 0;
		}
	}

	/**
	 * Draws the tooltip window.
	 */
	void CLinuxDialog::DrawTip() {
		if ( !m_wTip || !m_gcGc ) { return; }
		CLinuxGui::SetColor( m_pdDisplay, m_gcGc, CLinuxGui::LSN_C_TEXT );
		int iY = 4 + m_fFont.Ascent();
		for ( const auto & sLine : m_vTipLines ) {
			m_fFont.Draw( m_wTip, m_gcGc, 6, iY, sLine );
			iY += m_fFont.Height();
		}
		::XFlush( m_pdDisplay );
	}

	/**
	 * Shows a scrolling drop-down list for a combo box with many items and waits for a choice.
	 *
	 * \param _cControl The combo box.
	 * \return Returns the index of the chosen item, or -1 if the list was dismissed.
	 */
	int CLinuxDialog::ListPopup( const LSN_CONTROL &_cControl ) {
		const std::vector<std::string> vItems = _cControl.vItems;
		if ( vItems.empty() ) { return -1; }
		const int iRowH = m_fFont.Height() + 4;
		const int iBarW = 14;
		const int iVisible = std::min( int( vItems.size() ), 20 );
		int iTextW = 0;
		for ( const auto & sThis : vItems ) { iTextW = std::max( iTextW, m_fFont.TextWidth( sThis ) ); }
		const int iScreen = DefaultScreen( m_pdDisplay );
		const int iScrW = DisplayWidth( m_pdDisplay, iScreen ), iScrH = DisplayHeight( m_pdDisplay, iScreen );
		const int iW = std::min( std::max( _cControl.iW, iTextW + 16 + iBarW ), iScrW );
		const int iH = iVisible * iRowH + 2;
		int iRootX = 0, iRootY = 0;
		CLinuxGui::RootPos( m_pdDisplay, m_wWindow, iRootX, iRootY );
		int iX = std::clamp( iRootX + _cControl.iX, 0, std::max( iScrW - iW, 0 ) );
		int iY = iRootY + _cControl.iY + _cControl.iH;
		if ( iY + iH > iScrH ) { iY = std::max( iRootY + _cControl.iY - iH, 0 ); }
		const int iMaxScroll = std::max( int( vItems.size() ) - iVisible, 0 );
		int iHot = std::clamp( _cControl.iSel, 0, int( vItems.size() ) - 1 );
		int iScroll = std::clamp( iHot - iVisible / 2, 0, iMaxScroll );
		bool bDragBar = false;

		XSetWindowAttributes swaAttr;
		swaAttr.override_redirect = True;
		swaAttr.save_under = True;
		swaAttr.background_pixel = CLinuxGui::Pixel( DefaultVisual( m_pdDisplay, iScreen ), CLinuxGui::LSN_C_LIGHT );
		swaAttr.event_mask = ExposureMask;
		Window wList = ::XCreateWindow( m_pdDisplay, RootWindow( m_pdDisplay, iScreen ), iX, iY, unsigned( iW ), unsigned( iH ), 0,
			CopyFromParent, InputOutput, CopyFromParent, CWOverrideRedirect | CWSaveUnder | CWBackPixel | CWEventMask, &swaAttr );
		::XMapRaised( m_pdDisplay, wList );
		Pixmap pBack = ::XCreatePixmap( m_pdDisplay, wList, unsigned( iW ), unsigned( iH ), unsigned( DefaultDepth( m_pdDisplay, iScreen ) ) );
		::XSync( m_pdDisplay, False );
		for ( int I = 0; I < 50; ++I ) {
			if ( ::XGrabPointer( m_pdDisplay, wList, False, ButtonPressMask | ButtonReleaseMask | PointerMotionMask,
				GrabModeAsync, GrabModeAsync, None, None, CurrentTime ) == GrabSuccess ) { break; }
			CLinuxGui::WaitForEvents( m_pdDisplay, 2 );
		}
		::XGrabKeyboard( m_pdDisplay, wList, False, GrabModeAsync, GrabModeAsync, CurrentTime );

		auto aDraw = [&]() {
			CLinuxGui::SetColor( m_pdDisplay, m_gcGc, CLinuxGui::LSN_C_LIGHT );
			::XFillRectangle( m_pdDisplay, pBack, m_gcGc, 0, 0, unsigned( iW ), unsigned( iH ) );
			for ( int I = 0; I < iVisible && iScroll + I < int( vItems.size() ); ++I ) {
				const int iRow = iScroll + I;
				const int iRy = 1 + I * iRowH;
				uint32_t ui32Color = CLinuxGui::LSN_C_TEXT;
				if ( iRow == iHot ) {
					CLinuxGui::SetColor( m_pdDisplay, m_gcGc, LSN_C_SELECTION );
					::XFillRectangle( m_pdDisplay, pBack, m_gcGc, 1, iRy, unsigned( iW - iBarW - 2 ), unsigned( iRowH ) );
					ui32Color = CLinuxGui::LSN_C_HIGHLIGHT_TEXT;
				}
				CLinuxGui::SetColor( m_pdDisplay, m_gcGc, ui32Color );
				m_fFont.Draw( pBack, m_gcGc, 6, iRy + (iRowH - m_fFont.Height()) / 2 + m_fFont.Ascent(), vItems[size_t( iRow )] );
			}
			CLinuxGui::SetColor( m_pdDisplay, m_gcGc, CLinuxGui::LSN_C_FACE );
			::XFillRectangle( m_pdDisplay, pBack, m_gcGc, iW - iBarW - 1, 1, unsigned( iBarW ), unsigned( iH - 2 ) );
			const int iTrackH = iH - 2;
			const int iThumbH = std::max( iTrackH * iVisible / int( vItems.size() ), 16 );
			const int iThumbY = 1 + (iMaxScroll ? (iTrackH - iThumbH) * iScroll / iMaxScroll : 0);
			CLinuxGui::SetColor( m_pdDisplay, m_gcGc, LSN_C_BUTTON_BORDER );
			::XFillRectangle( m_pdDisplay, pBack, m_gcGc, iW - iBarW + 2, iThumbY + 1, unsigned( iBarW - 5 ), unsigned( std::max( iThumbH - 2, 1 ) ) );
			CLinuxGui::SetColor( m_pdDisplay, m_gcGc, LSN_C_BUTTON_BORDER );
			::XDrawRectangle( m_pdDisplay, pBack, m_gcGc, 0, 0, unsigned( iW - 1 ), unsigned( iH - 1 ) );
			::XCopyArea( m_pdDisplay, pBack, wList, m_gcGc, 0, 0, unsigned( iW ), unsigned( iH ), 0, 0 );
			::XFlush( m_pdDisplay );
		};
		auto aEnsureVisible = [&]() {
			if ( iHot < iScroll ) { iScroll = iHot; }
			if ( iHot >= iScroll + iVisible ) { iScroll = iHot - iVisible + 1; }
			iScroll = std::clamp( iScroll, 0, iMaxScroll );
		};
		auto aBarTo = [&]( int _iY ) {
			if ( !iMaxScroll ) { return; }
			iScroll = std::clamp( (_iY - 1) * (iMaxScroll + 1) / std::max( iH - 2, 1 ), 0, iMaxScroll );
		};
		auto aRowAt = [&]( int _iY ) {
			const int iRow = iScroll + (_iY - 1) / iRowH;
			return (_iY >= 1 && iRow < int( vItems.size() )) ? iRow : -1;
		};

		int iRet = -1;
		bool bDone = false;
		aDraw();
		while ( !bDone ) {
			while ( !bDone && ::XPending( m_pdDisplay ) ) {
				XEvent eEvent;
				::XNextEvent( m_pdDisplay, &eEvent );
				if ( HandleClipboardEvent( eEvent ) ) { continue; }
				if ( eEvent.xany.window != wList ) {
					if ( eEvent.xany.window == m_wWindow ) {
						if ( eEvent.type == Expose ) { m_bDirty = true; }
					}
					else { Route( eEvent ); }
					continue;
				}
				switch ( eEvent.type ) {
					case Expose : {
						aDraw();
						break;
					}
					case MotionNotify : {
						const int iMx = eEvent.xmotion.x, iMy = eEvent.xmotion.y;
						if ( bDragBar ) {
							aBarTo( iMy );
							aDraw();
							break;
						}
						if ( iMx >= 0 && iMx < iW - iBarW && iMy >= 0 && iMy < iH ) {
							const int iRow = aRowAt( iMy );
							if ( iRow >= 0 && iRow != iHot ) {
								iHot = iRow;
								aDraw();
							}
						}
						break;
					}
					case ButtonPress : {
						const int iMx = eEvent.xbutton.x, iMy = eEvent.xbutton.y;
						if ( eEvent.xbutton.button == Button4 || eEvent.xbutton.button == Button5 ) {
							iScroll = std::clamp( iScroll + (eEvent.xbutton.button == Button4 ? -3 : 3), 0, iMaxScroll );
							aDraw();
							break;
						}
						if ( iMx < 0 || iMy < 0 || iMx >= iW || iMy >= iH ) {
							bDone = true;
							break;
						}
						if ( iMx >= iW - iBarW && eEvent.xbutton.button == Button1 ) {
							bDragBar = true;
							aBarTo( iMy );
							aDraw();
						}
						break;
					}
					case ButtonRelease : {
						if ( eEvent.xbutton.button > Button3 ) { break; }
						if ( bDragBar ) {
							bDragBar = false;
							break;
						}
						const int iMx = eEvent.xbutton.x, iMy = eEvent.xbutton.y;
						if ( iMx >= 0 && iMx < iW - iBarW && iMy >= 0 && iMy < iH ) {
							const int iRow = aRowAt( iMy );
							if ( iRow >= 0 ) {
								iRet = iRow;
								bDone = true;
							}
						}
						break;
					}
					case KeyPress : {
						const KeySym ksKey = ::XLookupKeysym( &eEvent.xkey, 0 );
						switch ( ksKey ) {
							case XK_Escape : { bDone = true; break; }
							case XK_Return : {}			LSN_FALLTHROUGH
							case XK_KP_Enter : {
								iRet = iHot;
								bDone = true;
								break;
							}
							case XK_Up : { iHot = std::max( iHot - 1, 0 ); break; }
							case XK_Down : { iHot = std::min( iHot + 1, int( vItems.size() ) - 1 ); break; }
							case XK_Prior : { iHot = std::max( iHot - iVisible, 0 ); break; }
							case XK_Next : { iHot = std::min( iHot + iVisible, int( vItems.size() ) - 1 ); break; }
							case XK_Home : { iHot = 0; break; }
							case XK_End : { iHot = int( vItems.size() ) - 1; break; }
							default : {}
						}
						aEnsureVisible();
						if ( !bDone ) { aDraw(); }
						break;
					}
					default : {}
				}
			}
			if ( bDone ) { break; }
			if ( fIdle ) { fIdle(); }
			if ( fAppIdle ) { fAppIdle(); }
			if ( m_bDirty ) { Draw(); }
			CLinuxGui::WaitForEvents( m_pdDisplay, 4 );
		}
		::XUngrabPointer( m_pdDisplay, CurrentTime );
		::XUngrabKeyboard( m_pdDisplay, CurrentTime );
		::XFreePixmap( m_pdDisplay, pBack );
		::XDestroyWindow( m_pdDisplay, wList );
		::XFlush( m_pdDisplay );
		return iRet;
	}

	/**
	 * Opens the drop-down list of a combo box and selects the chosen item.
	 *
	 * \param _cControl The combo box.
	 */
	void CLinuxDialog::OpenCombo( LSN_CONTROL &_cControl ) {
		if ( _cControl.vItems.empty() ) { return; }
		if ( _cControl.vItems.size() > 20 ) {
			const int iId = _cControl.iId;
			const int iChoice = ListPopup( _cControl );
			LSN_CONTROL * pcThis = Find( iId );
			if ( iChoice >= 0 && pcThis && iChoice != pcThis->iSel ) {
				pcThis->iSel = iChoice;
				Notify( iId, LSN_E_CHANGE );
			}
			m_bDirty = true;
			return;
		}
		std::vector<LSN_MENU_ITEM> vItems;
		for ( size_t I = 0; I < _cControl.vItems.size(); ++I ) {
			LSN_MENU_ITEM miItem;
			miItem.sText = _cControl.vItems[I];
			miItem.ui32Id = uint32_t( I + 1 );
			miItem.bChecked = int( I ) == _cControl.iSel;
			vItems.push_back( miItem );
		}
		int iRootX = 0, iRootY = 0;
		CLinuxGui::RootPos( m_pdDisplay, m_wWindow, iRootX, iRootY );
		Draw();
		int iSwitch = -1;
		const int iId = _cControl.iId;
		const uint32_t ui32Sel = CLinuxMenus::Track( m_pdDisplay, m_fFont, vItems, iRootX + _cControl.iX, iRootY + _cControl.iY + _cControl.iH,
			[this]() {
				if ( fIdle ) { fIdle(); }
				if ( fAppIdle ) { fAppIdle(); }
				if ( m_bDirty ) { Draw(); }
			},
			[this]( XEvent &_eEvent ) {
				if ( _eEvent.xany.window == m_wWindow ) {
					if ( _eEvent.type == Expose ) { m_bDirty = true; }
					return;
				}
				Route( _eEvent );
			}, nullptr, iSwitch );
		LSN_CONTROL * pcThis = Find( iId );
		if ( ui32Sel && pcThis && int( ui32Sel - 1 ) != pcThis->iSel ) {
			pcThis->iSel = int( ui32Sel - 1 );
			m_bDirty = true;
			Notify( iId, LSN_E_CHANGE );
		}
		m_bDirty = true;
	}

	/**
	 * Sends a command for a control to fCommand and marks the dialog for redrawing.
	 *
	 * \param _iId The ID of the control.
	 * \param _eEvent The kind of command.
	 */
	void CLinuxDialog::Notify( int _iId, LSN_EVENT _eEvent ) {
		m_bDirty = true;
		if ( fCommand && _iId ) { fCommand( _iId, _eEvent ); }
	}

	/**
	 * Redraws an open dialog whose window the event belongs to (for event loops other than the dialog's own, such as menus opened while
	 *	a modeless dialog is open).
	 *
	 * \param _eEvent The event.
	 * \return Returns true if the event belongs to an open dialog.
	 */
	bool CLinuxDialog::HandleOpenDialogEvent( XEvent &_eEvent ) {
		for ( auto pdThis : s_vOpen ) {
			if ( pdThis->m_wWindow == _eEvent.xany.window ) {
				if ( _eEvent.type == Expose ) {
					pdThis->m_bDirty = true;
					pdThis->Draw();
				}
				return true;
			}
		}
		return false;
	}

	/**
	 * Sends an event to the open dialog that owns its window, or to fOther.
	 *
	 * \param _eEvent The event.
	 */
	void CLinuxDialog::Route( XEvent &_eEvent ) {
		for ( auto pdThis : s_vOpen ) {
			if ( pdThis->m_wWindow == _eEvent.xany.window ) {
				if ( _eEvent.type == Expose ) {
					pdThis->m_bDirty = true;
					pdThis->Draw();
				}
				return;
			}
		}
		switch ( _eEvent.type ) {
			case KeyPress : {}			LSN_FALLTHROUGH
			case ButtonPress : {}		LSN_FALLTHROUGH
			case ButtonRelease : {}		LSN_FALLTHROUGH
			case MotionNotify : {
				if ( !bPassInput ) { return; }
				break;
			}
			default : {}
		}
		if ( fOther ) { fOther( _eEvent ); }
	}

	namespace {

		/** The IDs of the controls shared by the dialogs. */
		enum LSN_IDS : int {
			LSN_ID_OK											= 1,	/**< The OK button. */
			LSN_ID_CANCEL,												/**< The Cancel button. */
			LSN_ID_TABS,												/**< The tabs of the pages. */
			LSN_ID_PAGE_BASE									= 100,	/**< The base ID of the controls of the first page. */
			LSN_ID_PAGE_STRIDE									= 100,	/**< The distance between the IDs of one page and the next. */
		};

		/** The IDs of the controls of an Input page (added to the page's base ID). */
		enum LSN_INPUT_PAGE_IDS : int {
			LSN_IP_GENERAL,																		/**< The General group box. */
			LSN_IP_CONSOLE_LABEL,																/**< The console label. */
			LSN_IP_CONSOLE,																		/**< The console combo box. */
			LSN_IP_SETTINGS,																	/**< The Settings group box. */
			LSN_IP_PLAYER_LABEL,																/**< The first player label. */
			LSN_IP_PLAYER										= LSN_IP_PLAYER_LABEL + 4,		/**< The first player combo box. */
			LSN_IP_PLAYER_BUTTON								= LSN_IP_PLAYER + 4,			/**< The first player Configure button. */
			LSN_IP_FOUR_SCORE									= LSN_IP_PLAYER_BUTTON + 4,		/**< The Four Score check box. */
			LSN_IP_EXP_LABEL,																	/**< The expansion-port label. */
			LSN_IP_EXP,																			/**< The expansion-port combo box. */
			LSN_IP_EXP_BUTTON,																	/**< The expansion-port Configure button. */
		};

		/** The IDs of the controls of a controller-setup page (added to the page's base ID). */
		enum LSN_STD_PAGE_IDS : int {
			LSN_SP_BUTTON										= 1,					/**< The first button that listens for input. */
			LSN_SP_TURBO										= LSN_SP_BUTTON + 8,	/**< The first turbo button that listens for input. */
			LSN_SP_COMBO										= LSN_SP_TURBO + 8,		/**< The first turbo-pattern combo box. */
			LSN_SP_DEVICES										= LSN_SP_COMBO + 8,		/**< The list of connected devices. */
			LSN_SP_SET_NORMAL,															/**< The Set Normal button. */
			LSN_SP_SET_TURBO,															/**< The Set Turbo button. */
			LSN_SP_CLEAR_ALL,															/**< The Clear All button. */
			LSN_SP_PRESET,																/**< The preset combo box. */
			LSN_SP_TURBO_CONFIGURE,														/**< The turbo Configure button. */
			LSN_SP_TURBO_SPEED,															/**< The turbo-speed field. */
		};

		/** The IDs of the controls of the Turbo Configuration window. */
		enum LSN_TURBO_IDS : int {
			LSN_TC_LIST											= 10,	/**< The list of patterns. */
			LSN_TC_NEW,													/**< The New button. */
			LSN_TC_DUPLICATE,											/**< The Duplicate button. */
			LSN_TC_DELETE,												/**< The Delete button. */
			LSN_TC_NAME,												/**< The Name field. */
			LSN_TC_STATES,												/**< The States field. */
			LSN_TC_LENGTH,												/**< The Length field. */
			LSN_TC_ALL_OFF,												/**< The All Off button. */
			LSN_TC_ALL_ON,												/**< The All On button. */
			LSN_TC_ALTERNATE,											/**< The Alternate button. */
			LSN_TC_LOOP,												/**< The Loop radio button. */
			LSN_TC_RESTART,												/**< The Restart radio button. */
			LSN_TC_ONCE,												/**< The Once radio button. */
			LSN_TC_HOLD,												/**< The Hold radio button. */
			LSN_TC_FPS,													/**< The FPS field. */
			LSN_TC_GLOBAL,												/**< The Global check box. */
			LSN_TC_INFO,												/**< The information text. */
			LSN_TC_SAVE,												/**< The Save button. */
			LSN_TC_CLOSE,												/**< The Close button. */
			LSN_TC_CHECK										= 100,	/**< The first step check box. */
		};

		/**
		 * Moves a rectangle.
		 *
		 * \param _rRect The rectangle.
		 * \param _iX The amount to add to its X.
		 * \param _iY The amount to add to its Y.
		 * \return Returns the moved rectangle.
		 */
		LSN_UI_RECT											Offset( const LSN_UI_RECT &_rRect, int _iX, int _iY ) {
			return { _rRect.iX + _iX, _rRect.iY + _iY, _rRect.iW, _rRect.iH };
		}

		/**
		 * Gets the texts of choices.
		 *
		 * \param _vChoices The choices.
		 * \return Returns the UTF-8 texts.
		 */
		std::vector<std::string>							Texts( const std::vector<LSN_UI_CHOICE> &_vChoices ) {
			std::vector<std::string> vRet;
			for ( const auto & cThis : _vChoices ) { vRet.push_back( cThis.sText ); }
			return vRet;
		}

		/**
		 * Gets the height of a row of tabs once wrapped to a width.
		 *
		 * \param _fFont The font.
		 * \param _vTabs The UTF-8 texts of the tabs.
		 * \param _iW The width available.
		 * \param _iCheckTab The index of the tab with a check box, or -1.
		 * \return Returns the height, in pixels.
		 */
		int													TabsHeight( const CLinuxFont &_fFont, const std::vector<std::string> &_vTabs, int _iW, int _iCheckTab ) {
			int iX = 0, iRows = 1;
			for ( size_t I = 0; I < _vTabs.size(); ++I ) {
				int iTabW = _fFont.TextWidth( _vTabs[I] ) + 20 + (int( I ) == _iCheckTab ? 20 : 0);
				if ( iX + iTabW > _iW && iX ) {
					iX = 0;
					++iRows;
				}
				iX += iTabW;
			}
			return iRows * CPortableInputLayouts::LSN_TAB_H;
		}

	}

	/**
	 * Shows the Input dialog.
	 *
	 * \param _cContext The application context.
	 * \param _ioGlobal The global input options.
	 * \param _ioGame The input options of the loaded ROM.
	 * \return Returns true if OK was pressed.
	 */
	bool CLinuxInputDialogs::ShowInput( const LSN_CONTEXT &_cContext, LSN_INPUT_OPTIONS &_ioGlobal, LSN_INPUT_OPTIONS &_ioGame ) {
		CLinuxDialog dDlg( _cContext.pdDisplay, (*_cContext.pfFont) );
		CInputPageModel ipmPages[2];
		ipmPages[0].Init( &_ioGlobal );
		ipmPages[1].Init( &_ioGame );
		const auto ipLayout = CPortableInputLayouts::InputPage();
		const int iM = CPortableInputLayouts::LSN_M;
		const std::vector<std::string> vTabs = { CPortableStrings::m_pcGlobalSettings, CPortableStrings::m_pcPerGameSettings };
		const int iTabsH = TabsHeight( (*_cContext.pfFont), vTabs, ipLayout.iW, 1 );
		const int iPageX = iM, iPageY = iM + iTabsH;
		auto & cTabs = dDlg.Add( CLinuxDialog::LSN_T_TABS, LSN_ID_TABS, { iM, iM, ipLayout.iW, iTabsH + ipLayout.iH } );
		cTabs.vItems = vTabs;
		cTabs.iCheckTab = 1;
		cTabs.bTabChecked = !_ioGame.bUseGlobal;
		cTabs.iSel = cTabs.bTabChecked ? 1 : 0;
		for ( int P = 0; P < 2; ++P ) {
			const int iBase = LSN_ID_PAGE_BASE + P * LSN_ID_PAGE_STRIDE;
			dDlg.Add( CLinuxDialog::LSN_T_GROUP, 0, Offset( ipLayout.rGeneralGroup, iPageX, iPageY ), CPortableStrings::m_pcGeneral, P, LSN_ID_TABS );
			dDlg.Add( CLinuxDialog::LSN_T_LABEL, iBase + LSN_IP_CONSOLE_LABEL, Offset( ipLayout.rConsoleLabel, iPageX, iPageY ), CPortableStrings::m_pcConsoleType, P, LSN_ID_TABS );
			dDlg.Add( CLinuxDialog::LSN_T_COMBO, iBase + LSN_IP_CONSOLE, Offset( ipLayout.rConsoleCombo, iPageX, iPageY ), "", P, LSN_ID_TABS );
			dDlg.Add( CLinuxDialog::LSN_T_GROUP, 0, Offset( ipLayout.rSettingsGroup, iPageX, iPageY ), CPortableStrings::m_pcSettings, P, LSN_ID_TABS );
			for ( int I = 0; I < 4; ++I ) {
				dDlg.Add( CLinuxDialog::LSN_T_LABEL, iBase + LSN_IP_PLAYER_LABEL + I, Offset( ipLayout.rPlayerLabel[I], iPageX, iPageY ), CPortableStrings::m_pcPlayers[I], P, LSN_ID_TABS );
				dDlg.Add( CLinuxDialog::LSN_T_COMBO, iBase + LSN_IP_PLAYER + I, Offset( ipLayout.rPlayerCombo[I], iPageX, iPageY ), "", P, LSN_ID_TABS );
				dDlg.Add( CLinuxDialog::LSN_T_BUTTON, iBase + LSN_IP_PLAYER_BUTTON + I, Offset( ipLayout.rPlayerButton[I], iPageX, iPageY ), CPortableStrings::m_pcConfigure, P, LSN_ID_TABS );
			}
			dDlg.Add( CLinuxDialog::LSN_T_CHECK, iBase + LSN_IP_FOUR_SCORE, Offset( ipLayout.rFourScore, iPageX, iPageY ), CPortableStrings::m_pcUseFourScore, P, LSN_ID_TABS );
			dDlg.Add( CLinuxDialog::LSN_T_LABEL, iBase + LSN_IP_EXP_LABEL, Offset( ipLayout.rExpansionLabel, iPageX, iPageY ), CPortableStrings::m_pcExpansionPort, P, LSN_ID_TABS );
			dDlg.Add( CLinuxDialog::LSN_T_COMBO, iBase + LSN_IP_EXP, Offset( ipLayout.rExpansionCombo, iPageX, iPageY ), "", P, LSN_ID_TABS );
			dDlg.Add( CLinuxDialog::LSN_T_BUTTON, iBase + LSN_IP_EXP_BUTTON, Offset( ipLayout.rExpansionButton, iPageX, iPageY ), CPortableStrings::m_pcConfigure, P, LSN_ID_TABS );
		}
		const int iW = ipLayout.iW + iM * 2;
		const int iButtonsY = iM + iTabsH + ipLayout.iH + iM;
		const int iBtnW = CPortableInputLayouts::LSN_BUTTON_W;
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_ID_OK, { iW - iM - iBtnW * 2 - iM, iButtonsY, iBtnW, CPortableInputLayouts::LSN_CTRL }, CPortableStrings::m_pcOk );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_ID_CANCEL, { iW - iM - iBtnW, iButtonsY, iBtnW, CPortableInputLayouts::LSN_CTRL }, CPortableStrings::m_pcCancel );
		dDlg.iDefault = LSN_ID_OK;
		dDlg.iCancel = LSN_ID_CANCEL;

		auto aRefresh = [&]() {
			for ( int P = 0; P < 2; ++P ) {
				const int iBase = LSN_ID_PAGE_BASE + P * LSN_ID_PAGE_STRIDE;
				CInputPageModel & ipmThis = ipmPages[P];
				auto vConsoles = ipmThis.ConsoleChoices();
				dDlg.SetItems( iBase + LSN_IP_CONSOLE, Texts( vConsoles ), CInputPageModel::IndexOf( vConsoles, ipmThis.Options().ui8ConsoleType ) );
				for ( int I = 0; I < 4; ++I ) {
					auto vChoices = ipmThis.PlayerChoices( size_t( I ) );
					dDlg.SetItems( iBase + LSN_IP_PLAYER + I, Texts( vChoices ), CInputPageModel::IndexOf( vChoices, ipmThis.Options().ui8Player[I] ) );
					dDlg.SetEnabled( iBase + LSN_IP_PLAYER_BUTTON + I, ipmThis.ConfigureEnabled( size_t( I ) ) );
					if ( I >= 2 ) {
						dDlg.SetVisible( iBase + LSN_IP_PLAYER_LABEL + I, ipmThis.ShowPlayers34() );
						dDlg.SetVisible( iBase + LSN_IP_PLAYER + I, ipmThis.ShowPlayers34() );
						dDlg.SetVisible( iBase + LSN_IP_PLAYER_BUTTON + I, ipmThis.ShowPlayers34() );
					}
				}
				dDlg.SetVisible( iBase + LSN_IP_FOUR_SCORE, ipmThis.ShowFourScore() );
				dDlg.SetChecked( iBase + LSN_IP_FOUR_SCORE, ipmThis.Options().bUseFourScore );
				auto vExp = ipmThis.ExpansionChoices();
				dDlg.SetItems( iBase + LSN_IP_EXP, Texts( vExp ), CInputPageModel::IndexOf( vExp, ipmThis.Options().ui8Expansion ) );
				dDlg.SetVisible( iBase + LSN_IP_EXP_LABEL, ipmThis.ShowExpansion() );
				dDlg.SetVisible( iBase + LSN_IP_EXP, ipmThis.ShowExpansion() );
				dDlg.SetVisible( iBase + LSN_IP_EXP_BUTTON, ipmThis.ShowExpansion() );
				dDlg.SetEnabled( iBase + LSN_IP_EXP_BUTTON, ipmThis.ExpansionConfigureEnabled() );
			}
		};
		bool bOk = false;
		dDlg.fAppIdle = _cContext.fAppIdle;
		dDlg.fOther = _cContext.fOther;
		dDlg.fClose = [&]() { dDlg.End( 0 ); };
		dDlg.fCommand = [&]( int _iId, CLinuxDialog::LSN_EVENT _eEvent ) {
			if ( _iId == LSN_ID_OK ) {
				for ( auto & ipmThis : ipmPages ) { ipmThis.Save(); }
				if ( auto * pcTabs = dDlg.Find( LSN_ID_TABS ) ) { _ioGame.bUseGlobal = !pcTabs->bTabChecked; }
				bOk = true;
				dDlg.End( 1 );
				return;
			}
			if ( _iId == LSN_ID_CANCEL ) {
				dDlg.End( 0 );
				return;
			}
			if ( _iId == LSN_ID_TABS ) {
				if ( _eEvent == CLinuxDialog::LSN_E_CHECK ) {
					if ( auto * pcTabs = dDlg.Find( LSN_ID_TABS ) ) { pcTabs->iSel = pcTabs->bTabChecked ? 1 : 0; }
				}
				return;
			}
			if ( _iId < LSN_ID_PAGE_BASE ) { return; }
			const int iPage = (_iId - LSN_ID_PAGE_BASE) / LSN_ID_PAGE_STRIDE;
			const int iCtrl = (_iId - LSN_ID_PAGE_BASE) % LSN_ID_PAGE_STRIDE;
			if ( iPage < 0 || iPage > 1 ) { return; }
			CInputPageModel & ipmThis = ipmPages[iPage];
			auto * pcCtrl = dDlg.Find( _iId );
			if ( iCtrl == LSN_IP_CONSOLE && pcCtrl && pcCtrl->iSel >= 0 ) {
				ipmThis.SetConsole( uint8_t( ipmThis.ConsoleChoices()[size_t( pcCtrl->iSel )].i64Value ) );
			}
			else if ( iCtrl >= LSN_IP_PLAYER && iCtrl < LSN_IP_PLAYER + 4 && pcCtrl && pcCtrl->iSel >= 0 ) {
				const size_t sPlayer = size_t( iCtrl - LSN_IP_PLAYER );
				auto vChoices = ipmThis.PlayerChoices( sPlayer );
				if ( size_t( pcCtrl->iSel ) < vChoices.size() ) { ipmThis.SetPlayer( sPlayer, uint8_t( vChoices[size_t( pcCtrl->iSel )].i64Value ) ); }
			}
			else if ( iCtrl >= LSN_IP_PLAYER_BUTTON && iCtrl < LSN_IP_PLAYER_BUTTON + 4 ) {
				ShowControllerSetup( _cContext, dDlg.Wnd(), ipmThis.Options(), size_t( iCtrl - LSN_IP_PLAYER_BUTTON ) );
			}
			else if ( iCtrl == LSN_IP_FOUR_SCORE && pcCtrl ) {
				ipmThis.SetFourScore( pcCtrl->bChecked );
			}
			else if ( iCtrl == LSN_IP_EXP && pcCtrl && pcCtrl->iSel >= 0 ) {
				auto vExp = ipmThis.ExpansionChoices();
				if ( size_t( pcCtrl->iSel ) < vExp.size() ) { ipmThis.SetExpansion( uint8_t( vExp[size_t( pcCtrl->iSel )].i64Value ) ); }
			}
			aRefresh();
		};
		aRefresh();
		dDlg.Create( _cContext.wParent, CPortableStrings::m_pcInputDialog, iW, iButtonsY + CPortableInputLayouts::LSN_CTRL + iM );
		dDlg.Run();
		return bOk;
	}

	/**
	 * Shows the controller setup dialog of a player.
	 *
	 * \param _cContext The application context.
	 * \param _wParent The parent window.
	 * \param _ioOptions The input options to edit.
	 * \param _sPlayer The player index (0-3).
	 * \return Returns true if OK was pressed.
	 */
	bool CLinuxInputDialogs::ShowControllerSetup( const LSN_CONTEXT &_cContext, Window _wParent, LSN_INPUT_OPTIONS &_ioOptions, size_t _sPlayer ) {
		CLinuxDialog dDlg( _cContext.pdDisplay, (*_cContext.pfFont) );
		CControllerSetupModel csmModel;
		CControllerManager * pcmManager = _cContext.pcmManager;
		csmModel.Init( &_ioOptions, _sPlayer, [pcmManager]() { return pcmManager ? pcmManager->Controllers() : std::vector<CUsbControllerBase *>(); } );
		const auto spLayout = CPortableInputLayouts::StdPage();
		const int iM = CPortableInputLayouts::LSN_M;
		std::vector<std::string> vTabs;
		for ( auto pcThis : CPortableStrings::m_pcConfigTabs ) { vTabs.push_back( pcThis ); }
		const int iTabsH = TabsHeight( (*_cContext.pfFont), vTabs, spLayout.iW, -1 );
		const int iPageX = iM, iPageY = iM + iTabsH;
		auto & cTabs = dDlg.Add( CLinuxDialog::LSN_T_TABS, LSN_ID_TABS, { iM, iM, spLayout.iW, iTabsH + spLayout.iH } );
		cTabs.vItems = vTabs;
		cTabs.iSel = 0;
		const auto vPresets = CStdControllerModel::PresetChoices();
		for ( int P = 0; P < 8; ++P ) {
			const int iBase = LSN_ID_PAGE_BASE + P * LSN_ID_PAGE_STRIDE;
			auto aAdd = [&]( CLinuxDialog::LSN_TYPE _tType, int _iId, const LSN_UI_RECT &_rRect, const std::string &_sText ) -> CLinuxDialog::LSN_CONTROL & {
				return dDlg.Add( _tType, _iId ? iBase + _iId : 0, Offset( _rRect, iPageX, iPageY ), _sText, P, LSN_ID_TABS );
			};
			aAdd( CLinuxDialog::LSN_T_GROUP, 0, spLayout.rDpadGroup, CPortableStrings::m_pcDirectionalPad );
			aAdd( CLinuxDialog::LSN_T_GROUP, 0, spLayout.rSsGroup, CPortableStrings::m_pcSelectStart );
			aAdd( CLinuxDialog::LSN_T_GROUP, 0, spLayout.rButtonsGroup, CPortableStrings::m_pcButtons );
			for ( int B = 0; B < 8; ++B ) {
				const auto & bgThis = spLayout.bgButtons[B];
				aAdd( CLinuxDialog::LSN_T_GROUP, 0, bgThis.rGroup, CPortableStrings::m_pcButtonNames[B] );
				aAdd( CLinuxDialog::LSN_T_LABEL, 0, bgThis.rButtonLabel, CPortableStrings::m_pcButtonLabel );
				aAdd( CLinuxDialog::LSN_T_BUTTON, LSN_SP_BUTTON + B, bgThis.rButton, "" );
				aAdd( CLinuxDialog::LSN_T_LABEL, 0, bgThis.rTurboLabel, CPortableStrings::m_pcTurboLabel );
				aAdd( CLinuxDialog::LSN_T_BUTTON, LSN_SP_TURBO + B, bgThis.rTurbo, "" );
				aAdd( CLinuxDialog::LSN_T_COMBO, LSN_SP_COMBO + B, bgThis.rCombo, "" );
				auto & cDead = aAdd( CLinuxDialog::LSN_T_LABEL, 0, bgThis.rDeadLabel, CPortableStrings::m_pcDeadLabel );
				cDead.bEnabled = false;
				auto & cTrack = aAdd( CLinuxDialog::LSN_T_TRACK, 0, bgThis.rDead, "" );
				cTrack.bEnabled = false;
				cTrack.iSel = 20;
			}
			aAdd( CLinuxDialog::LSN_T_GROUP, 0, spLayout.rDevicesGroup, CPortableStrings::m_pcInputDevices );
			auto & cList = aAdd( CLinuxDialog::LSN_T_LIST, LSN_SP_DEVICES, spLayout.rDevicesList, std::string( CPortableStrings::m_pcDeviceName ) + "\t" + CPortableStrings::m_pcDeviceType + "\t" + CPortableStrings::m_pcStatus );
			cList.vColumns = { spLayout.rDevicesList.iW - 170, 120, 50 };
			aAdd( CLinuxDialog::LSN_T_GROUP, 0, spLayout.rQuickGroup, CPortableStrings::m_pcQuickSet );
			aAdd( CLinuxDialog::LSN_T_BUTTON, LSN_SP_SET_NORMAL, spLayout.rSetNormal, CPortableStrings::m_pcSetNormalButtons );
			aAdd( CLinuxDialog::LSN_T_BUTTON, LSN_SP_SET_TURBO, spLayout.rSetTurbo, CPortableStrings::m_pcSetTurboButtons );
			aAdd( CLinuxDialog::LSN_T_BUTTON, LSN_SP_CLEAR_ALL, spLayout.rClearAll, CPortableStrings::m_pcClearAll );
			aAdd( CLinuxDialog::LSN_T_GROUP, 0, spLayout.rPresetGroup, CPortableStrings::m_pcPresets );
			auto & cPreset = aAdd( CLinuxDialog::LSN_T_COMBO, LSN_SP_PRESET, spLayout.rPresetCombo, "" );
			cPreset.vItems = Texts( vPresets );
			aAdd( CLinuxDialog::LSN_T_GROUP, 0, spLayout.rTurboGroup, CPortableStrings::m_pcTurboGroup );
			aAdd( CLinuxDialog::LSN_T_BUTTON, LSN_SP_TURBO_CONFIGURE, spLayout.rTurboConfigure, CPortableStrings::m_pcTurboConfigure );
			aAdd( CLinuxDialog::LSN_T_LABEL, 0, spLayout.rTurboSpeedLabel, CPortableStrings::m_pcTurboSpeed );
			auto & cSpeed = aAdd( CLinuxDialog::LSN_T_EDIT, LSN_SP_TURBO_SPEED, spLayout.rTurboSpeed, csmModel.sSpeed );
			cSpeed.sMaxLen = 2;
			const std::vector<std::string> vHint = Wrap( (*_cContext.pfFont), CPortableStrings::m_pcTurboSpeedHint, spLayout.rTurboHint.iW );
			const int iHintLineH = spLayout.rTurboHint.iH / 2;
			for ( size_t I = 0; I < vHint.size() && I < 2; ++I ) {
				LSN_UI_RECT rLine = spLayout.rTurboHint;
				rLine.iY += int( I ) * iHintLineH;
				rLine.iH = iHintLineH;
				aAdd( CLinuxDialog::LSN_T_LABEL, 0, rLine, vHint[I] );
			}
		}
		const int iW = spLayout.iW + iM * 2;
		const int iButtonsY = iM + iTabsH + spLayout.iH + iM;
		const int iBtnW = CPortableInputLayouts::LSN_BUTTON_W;
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_ID_OK, { iW - iM - iBtnW * 2 - iM, iButtonsY, iBtnW, CPortableInputLayouts::LSN_CTRL }, CPortableStrings::m_pcOk );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_ID_CANCEL, { iW - iM - iBtnW, iButtonsY, iBtnW, CPortableInputLayouts::LSN_CTRL }, CPortableStrings::m_pcCancel );
		dDlg.iCancel = LSN_ID_CANCEL;

		auto aPage = [&]() {
			auto * pcTabs = dDlg.Find( LSN_ID_TABS );
			return pcTabs ? std::clamp( pcTabs->iSel, 0, 7 ) : 0;
		};
		auto aRefreshDevices = [&]() {
			std::vector<std::string> vRows;
			vRows.push_back( std::string( CPortableStrings::m_pcKeyboard ) + "\t" + CPortableStrings::m_pcKeyboard + "\t" + CPortableStrings::m_pcConnected );
			if ( pcmManager ) {
				for ( const auto & aThis : pcmManager->Devices() ) {
					std::string sName( aThis.first.begin(), aThis.first.end() );
					vRows.push_back( sName + "\t" + CPortableStrings::m_pcUsbController + "\t" + (aThis.second ? CPortableStrings::m_pcConnected : CPortableStrings::m_pcDisconnected) );
				}
			}
			for ( int P = 0; P < 8; ++P ) {
				auto * pcList = dDlg.Find( LSN_ID_PAGE_BASE + P * LSN_ID_PAGE_STRIDE + LSN_SP_DEVICES );
				dDlg.SetItems( LSN_ID_PAGE_BASE + P * LSN_ID_PAGE_STRIDE + LSN_SP_DEVICES, vRows, pcList ? pcList->iSel : -1 );
			}
		};
		auto aRefresh = [&]() {
			for ( int P = 0; P < 8; ++P ) {
				const int iBase = LSN_ID_PAGE_BASE + P * LSN_ID_PAGE_STRIDE;
				CStdControllerModel & scmThis = csmModel.Page( size_t( P ) );
				for ( int B = 0; B < 8; ++B ) {
					dDlg.SetText( iBase + LSN_SP_BUTTON + B, scmThis.ButtonText( size_t( B ) ) );
					dDlg.SetText( iBase + LSN_SP_TURBO + B, scmThis.ButtonText( size_t( B + 8 ) ) );
					if ( auto * pcButton = dDlg.Find( iBase + LSN_SP_BUTTON + B ) ) { pcButton->bHot = scmThis.IsListening() && scmThis.ListeningIndex() == size_t( B ); }
					if ( auto * pcButton = dDlg.Find( iBase + LSN_SP_TURBO + B ) ) { pcButton->bHot = scmThis.IsListening() && scmThis.ListeningIndex() == size_t( B + 8 ); }
					int iSel = 0;
					auto vChoices = _cContext.ptpPatterns ? scmThis.TurboChoices( size_t( B ), (*_cContext.ptpPatterns), iSel ) : std::vector<LSN_UI_CHOICE>{ { CPortableStrings::m_pcTurboStandard, -1 } };
					dDlg.SetItems( iBase + LSN_SP_COMBO + B, Texts( vChoices ), iSel );
					dDlg.SetEnabled( iBase + LSN_SP_COMBO + B, scmThis.TurboEnabled( size_t( B ) ) );
				}
				const int32_t i32Preset = scmThis.MatchingPreset();
				dDlg.SetItems( iBase + LSN_SP_PRESET, Texts( vPresets ), i32Preset >= 0 ? i32Preset : int( vPresets.size() - 1 ) );
				dDlg.SetText( iBase + LSN_SP_TURBO_SPEED, csmModel.sSpeed );
			}
			dDlg.Dirty();
		};
		uint64_t ui64Gen = pcmManager ? pcmManager->Generation() : 0;
		dDlg.fAppIdle = _cContext.fAppIdle;
		dDlg.fOther = _cContext.fOther;
		dDlg.fIdle = [&]() {
			if ( csmModel.Page( size_t( aPage() ) ).PollCapture() ) { aRefresh(); }
			if ( pcmManager && pcmManager->Generation() != ui64Gen ) {
				ui64Gen = pcmManager->Generation();
				aRefreshDevices();
			}
		};
		dDlg.fKey = [&]( XKeyEvent &_keEvent ) {
			CStdControllerModel & scmThis = csmModel.Page( size_t( aPage() ) );
			if ( !scmThis.IsListening() ) { return false; }
			scmThis.KeyPressed( _keEvent.keycode );
			aRefresh();
			return true;
		};
		dDlg.fMouseDown = [&]( int _iId ) {
			CStdControllerModel & scmThis = csmModel.Page( size_t( aPage() ) );
			if ( !scmThis.IsListening() ) { return; }
			const int iBase = LSN_ID_PAGE_BASE + aPage() * LSN_ID_PAGE_STRIDE;
			const size_t sIdx = scmThis.ListeningIndex();
			const int iListening = iBase + (sIdx < 8 ? LSN_SP_BUTTON + int( sIdx ) : LSN_SP_TURBO + int( sIdx - 8 ));
			if ( _iId != iListening ) {
				scmThis.Cancel();
				aRefresh();
			}
		};
		dDlg.fClose = [&]() {
			csmModel.StopControllers();
			dDlg.End( 0 );
		};
		bool bOk = false;
		dDlg.fCommand = [&]( int _iId, CLinuxDialog::LSN_EVENT ) {
			if ( _iId == LSN_ID_OK ) {
				csmModel.StopControllers();
				csmModel.Save();
				bOk = true;
				dDlg.End( 1 );
				return;
			}
			if ( _iId == LSN_ID_CANCEL ) {
				csmModel.StopControllers();
				dDlg.End( 0 );
				return;
			}
			if ( _iId == LSN_ID_TABS ) {
				csmModel.StopControllers();
				aRefresh();
				return;
			}
			if ( _iId < LSN_ID_PAGE_BASE ) { return; }
			const int iPage = (_iId - LSN_ID_PAGE_BASE) / LSN_ID_PAGE_STRIDE;
			const int iCtrl = (_iId - LSN_ID_PAGE_BASE) % LSN_ID_PAGE_STRIDE;
			if ( iPage < 0 || iPage > 7 ) { return; }
			CStdControllerModel & scmThis = csmModel.Page( size_t( iPage ) );
			auto * pcCtrl = dDlg.Find( _iId );
			if ( iCtrl >= LSN_SP_BUTTON && iCtrl < LSN_SP_TURBO + 8 ) {
				scmThis.ButtonClicked( size_t( iCtrl - LSN_SP_BUTTON ) );
			}
			else if ( iCtrl >= LSN_SP_COMBO && iCtrl < LSN_SP_COMBO + 8 && pcCtrl && _cContext.ptpPatterns ) {
				int iSel = 0;
				auto vChoices = scmThis.TurboChoices( size_t( iCtrl - LSN_SP_COMBO ), (*_cContext.ptpPatterns), iSel );
				if ( pcCtrl->iSel >= 0 && size_t( pcCtrl->iSel ) < vChoices.size() ) {
					scmThis.SetTurboChoice( size_t( iCtrl - LSN_SP_COMBO ), vChoices[size_t( pcCtrl->iSel )].i64Value, (*_cContext.ptpPatterns) );
				}
			}
			else if ( iCtrl == LSN_SP_SET_NORMAL ) { scmThis.QuickSet( false ); }
			else if ( iCtrl == LSN_SP_SET_TURBO ) { scmThis.QuickSet( true ); }
			else if ( iCtrl == LSN_SP_CLEAR_ALL ) { scmThis.ClearAll(); }
			else if ( iCtrl == LSN_SP_PRESET && pcCtrl && pcCtrl->iSel >= 0 && size_t( pcCtrl->iSel ) < vPresets.size() ) {
				scmThis.ApplyPreset( int32_t( vPresets[size_t( pcCtrl->iSel )].i64Value ) );
			}
			else if ( iCtrl == LSN_SP_TURBO_CONFIGURE ) {
				scmThis.Cancel();
				ShowTurboConfig( _cContext, dDlg.Wnd(), scmThis.FirstTurboPattern() );
			}
			else if ( iCtrl == LSN_SP_TURBO_SPEED && pcCtrl ) {
				csmModel.sSpeed = pcCtrl->sText;
			}
			aRefresh();
		};
		aRefresh();
		aRefreshDevices();
		dDlg.Create( _wParent, CPortableStrings::m_pcInputDialog, iW, iButtonsY + CPortableInputLayouts::LSN_CTRL + iM );
		dDlg.Run();
		csmModel.StopControllers();
		return bOk;
	}

	/**
	 * Shows the Turbo Patterns dialog.
	 *
	 * \param _cContext The application context.
	 * \param _wParent The parent window.
	 * \param _u16Select The name of the pattern to show first.
	 */
	void CLinuxInputDialogs::ShowTurboConfig( const LSN_CONTEXT &_cContext, Window _wParent, const std::u16string &_u16Select ) {
		if ( !_cContext.ptpPatterns ) { return; }
		CLinuxDialog dDlg( _cContext.pdDisplay, (*_cContext.pfFont) );
		CTurboConfigModel tcmModel;
		auto aBox = [&]( const std::string &_sText, const std::vector<std::string> &_vButtons ) {
			return CLinuxDialog::MessageBox( _cContext.pdDisplay, dDlg.Wnd(), (*_cContext.pfFont), CPortableStrings::m_pcTcTitle, _sText, _vButtons, _cContext.fAppIdle, _cContext.fOther );
		};
		tcmModel.fError = [&]( const std::string &_sText ) {
			CLinuxDialog::MessageBox( _cContext.pdDisplay, dDlg.Wnd(), (*_cContext.pfFont), CPortableStrings::m_pcError, _sText, { CPortableStrings::m_pcOk }, _cContext.fAppIdle, _cContext.fOther );
		};
		tcmModel.fAskYesNo = [&]( const std::string &_sText ) {
			return aBox( _sText, { CPortableStrings::m_pcYes, CPortableStrings::m_pcNo } ) == 0;
		};
		tcmModel.fAskYesNoCancel = [&]( const std::string &_sText ) {
			switch ( aBox( _sText, { CPortableStrings::m_pcYes, CPortableStrings::m_pcNo, CPortableStrings::m_pcCancel } ) ) {
				case 0 : { return CTurboConfigModel::LSN_A_YES; }
				case 1 : { return CTurboConfigModel::LSN_A_NO; }
				default : { return CTurboConfigModel::LSN_A_CANCEL; }
			}
		};
		tcmModel.Init( _cContext.ptpPatterns, _u16Select );

		const auto twLayout = CPortableInputLayouts::TurboWindow();
		dDlg.Add( CLinuxDialog::LSN_T_GROUP, 0, twLayout.rPresetsGroup, CPortableStrings::m_pcTcPresets );
		dDlg.Add( CLinuxDialog::LSN_T_LIST, LSN_TC_LIST, twLayout.rList );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_TC_NEW, twLayout.rNew, CPortableStrings::m_pcTcNew );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_TC_DUPLICATE, twLayout.rDuplicate, CPortableStrings::m_pcTcDuplicate );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_TC_DELETE, twLayout.rDelete, CPortableStrings::m_pcTcDelete );
		dDlg.Add( CLinuxDialog::LSN_T_GROUP, 0, twLayout.rPatternGroup, CPortableStrings::m_pcTcPattern );
		dDlg.Add( CLinuxDialog::LSN_T_LABEL, 0, twLayout.rNameLabel, CPortableStrings::m_pcTcName );
		dDlg.Add( CLinuxDialog::LSN_T_EDIT, LSN_TC_NAME, twLayout.rName ).sMaxLen = LSN_TURBO_NAME_MAX * 4;
		dDlg.Add( CLinuxDialog::LSN_T_LABEL, 0, twLayout.rStatesLabel, CPortableStrings::m_pcTcStates );
		dDlg.Add( CLinuxDialog::LSN_T_EDIT, LSN_TC_STATES, twLayout.rStates ).sMaxLen = 128;
		dDlg.Add( CLinuxDialog::LSN_T_LABEL, 0, twLayout.rLengthLabel, CPortableStrings::m_pcTcLength );
		dDlg.Add( CLinuxDialog::LSN_T_EDIT, LSN_TC_LENGTH, twLayout.rLength ).sMaxLen = 2;
		for ( int I = 0; I < 64; ++I ) {
			auto & cIndex = dDlg.Add( CLinuxDialog::LSN_T_LABEL, LSN_TC_CHECK + 64 + I, twLayout.rIndex[I], std::to_string( I ) );
			cIndex.bCenter = true;
			dDlg.Add( CLinuxDialog::LSN_T_CHECK, LSN_TC_CHECK + I, twLayout.rCheck[I] );
		}
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_TC_ALL_OFF, twLayout.rAllOff, CPortableStrings::m_pcTcAllOff );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_TC_ALL_ON, twLayout.rAllOn, CPortableStrings::m_pcTcAllOn );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_TC_ALTERNATE, twLayout.rAlternate, CPortableStrings::m_pcTcAlternate );
		dDlg.Add( CLinuxDialog::LSN_T_GROUP, 0, twLayout.rPlaybackGroup, CPortableStrings::m_pcTcPlayback );
		dDlg.Add( CLinuxDialog::LSN_T_RADIO, LSN_TC_LOOP, twLayout.rLoop, CPortableStrings::m_pcTcLoop ).iGroup = 1;
		dDlg.Add( CLinuxDialog::LSN_T_CHECK, LSN_TC_RESTART, twLayout.rRestart, CPortableStrings::m_pcTcRestart );
		dDlg.Add( CLinuxDialog::LSN_T_RADIO, LSN_TC_ONCE, twLayout.rOnce, CPortableStrings::m_pcTcOnce ).iGroup = 1;
		dDlg.Add( CLinuxDialog::LSN_T_CHECK, LSN_TC_HOLD, twLayout.rHold, CPortableStrings::m_pcTcHold );
		dDlg.Add( CLinuxDialog::LSN_T_LABEL, 0, twLayout.rFpsLabel, CPortableStrings::m_pcTcFps );
		dDlg.Add( CLinuxDialog::LSN_T_EDIT, LSN_TC_FPS, twLayout.rFps ).sMaxLen = 3;
		dDlg.Add( CLinuxDialog::LSN_T_CHECK, LSN_TC_GLOBAL, twLayout.rGlobal, CPortableStrings::m_pcTcGlobal );
		dDlg.Add( CLinuxDialog::LSN_T_LABEL, LSN_TC_INFO, twLayout.rInfo );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_TC_SAVE, twLayout.rSave, CPortableStrings::m_pcTcSave );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_TC_CLOSE, twLayout.rClose, CPortableStrings::m_pcTcClose );
		dDlg.iCancel = LSN_TC_CLOSE;

		auto aSync = [&]() {
			dDlg.SetItems( LSN_TC_LIST, tcmModel.ListItems(), tcmModel.ListSelection() );
			dDlg.SetText( LSN_TC_NAME, PortableUtf8( tcmModel.sName ) );
			dDlg.SetText( LSN_TC_STATES, PortableUtf8( tcmModel.sStates ) );
			dDlg.SetText( LSN_TC_LENGTH, PortableUtf8( tcmModel.sLength ) );
			dDlg.SetText( LSN_TC_FPS, PortableUtf8( tcmModel.sFps ) );
			for ( int I = 0; I < 64; ++I ) {
				dDlg.SetChecked( LSN_TC_CHECK + I, tcmModel.CheckState( size_t( I ) ) );
				dDlg.SetEnabled( LSN_TC_CHECK + I, tcmModel.CheckEnabled( size_t( I ) ) );
				dDlg.SetEnabled( LSN_TC_CHECK + 64 + I, tcmModel.CheckEnabled( size_t( I ) ) );
			}
			dDlg.SetChecked( LSN_TC_LOOP, tcmModel.bLoop );
			dDlg.SetChecked( LSN_TC_ONCE, !tcmModel.bLoop );
			dDlg.SetChecked( LSN_TC_RESTART, tcmModel.bRestart );
			dDlg.SetChecked( LSN_TC_HOLD, tcmModel.bHold );
			dDlg.SetChecked( LSN_TC_GLOBAL, tcmModel.bGlobal );
			dDlg.SetEnabled( LSN_TC_RESTART, tcmModel.RestartEnabled() );
			dDlg.SetEnabled( LSN_TC_HOLD, tcmModel.HoldEnabled() );
			dDlg.SetEnabled( LSN_TC_DELETE, tcmModel.DeleteEnabled() );
			dDlg.SetText( LSN_TC_INFO, tcmModel.InfoText() );
			if ( tcmModel.iFocus != CTurboConfigModel::LSN_F_NONE ) {
				static const int iFields[] = { LSN_TC_NAME, LSN_TC_STATES, LSN_TC_LENGTH, LSN_TC_FPS };
				dDlg.SetFocus( iFields[tcmModel.iFocus&3], true );
				tcmModel.iFocus = CTurboConfigModel::LSN_F_NONE;
			}
		};
		auto aRead = [&]( int _iId ) {
			auto * pcCtrl = dDlg.Find( _iId );
			return pcCtrl ? PortableU16( pcCtrl->sText ) : std::u16string();
		};
		auto aChecked = [&]( int _iId ) {
			auto * pcCtrl = dDlg.Find( _iId );
			return pcCtrl ? pcCtrl->bChecked : false;
		};
		auto aClose = [&]() {
			if ( tcmModel.ResolveUnsaved() ) { dDlg.End( 0 ); }
			else { aSync(); }
		};
		dDlg.fAppIdle = _cContext.fAppIdle;
		dDlg.fOther = _cContext.fOther;
		dDlg.fClose = aClose;
		dDlg.fCommand = [&]( int _iId, CLinuxDialog::LSN_EVENT ) {
			if ( _iId >= LSN_TC_CHECK && _iId < LSN_TC_CHECK + 64 ) {
				tcmModel.CheckClicked( size_t( _iId - LSN_TC_CHECK ), aChecked( _iId ) );
				aSync();
				return;
			}
			switch ( _iId ) {
				case LSN_TC_LIST : {
					auto * pcList = dDlg.Find( LSN_TC_LIST );
					if ( pcList ) { tcmModel.SelectPreset( pcList->iSel ); }
					break;
				}
				case LSN_TC_NEW : { tcmModel.New(); break; }
				case LSN_TC_DUPLICATE : { tcmModel.Duplicate(); break; }
				case LSN_TC_DELETE : { tcmModel.Delete(); break; }
				case LSN_TC_NAME : { tcmModel.sName = aRead( _iId ); break; }
				case LSN_TC_STATES : {
					tcmModel.sStates = aRead( _iId );
					tcmModel.StatesEdited();
					break;
				}
				case LSN_TC_LENGTH : {
					tcmModel.sLength = aRead( _iId );
					tcmModel.LengthEdited();
					break;
				}
				case LSN_TC_FPS : { tcmModel.sFps = aRead( _iId ); break; }
				case LSN_TC_LOOP : {}		LSN_FALLTHROUGH
				case LSN_TC_ONCE : { tcmModel.bLoop = aChecked( LSN_TC_LOOP ); break; }
				case LSN_TC_RESTART : { tcmModel.bRestart = aChecked( _iId ); break; }
				case LSN_TC_HOLD : { tcmModel.bHold = aChecked( _iId ); break; }
				case LSN_TC_GLOBAL : { tcmModel.bGlobal = aChecked( _iId ); break; }
				case LSN_TC_ALL_OFF : { tcmModel.SetAll( 0ULL ); break; }
				case LSN_TC_ALL_ON : { tcmModel.SetAll( ~0ULL ); break; }
				case LSN_TC_ALTERNATE : { tcmModel.SetAll( 0x5555555555555555ULL ); break; }
				case LSN_TC_SAVE : { tcmModel.Save(); break; }
				case LSN_TC_CLOSE : {
					aClose();
					return;
				}
				default : {}
			}
			aSync();
		};
		aSync();
		dDlg.Create( _wParent, CPortableStrings::m_pcTcTitle, twLayout.iW, twLayout.iH );
		dDlg.Run();
	}


	namespace {

		/** The IDs of the controls of the Audio Options dialog (added to the page's base ID). */
		enum LSN_AUDIO_IDS : int {
			LSN_AI_DEVICE										= 1,	/**< The output-device combo box. */
			LSN_AI_ENABLED,												/**< The Enabled check box. */
			LSN_AI_FORMAT,												/**< The output-format combo box. */
			LSN_AI_DITHER,												/**< The Dither check box. */
			LSN_AI_PRESET,												/**< The preset combo box. */
			LSN_AI_INVERT,												/**< The Invert check box. */
			LSN_AI_SIGNAL_INTERFERENCE,									/**< The Signal Interference check box. */
			LSN_AI_RP2A03,												/**< The RP2A03 check box. */
			LSN_AI_TRACK										= 10,	/**< The first track bar. */
			LSN_AI_TRACK_EDIT									= 20,	/**< The first field beside a track bar. */
			LSN_AI_FILTER										= 30,	/**< The first filter field. */
			LSN_AI_FILTER_CHECK									= 35,	/**< The first filter check box. */
			LSN_AI_LABEL										= 40,	/**< The first label. */
			LSN_AI_GROUP										= 70,	/**< The first group box. */

			LSN_AR_PATH											= 1,	/**< The path field of a stream. */
			LSN_AR_BROWSE,												/**< The Browse button of a stream. */
			LSN_AR_HZ,													/**< The sample-rate field of a stream. */
			LSN_AR_ENABLED,												/**< The Enabled check box of a stream. */
			LSN_AR_FORMAT,												/**< The format combo box of a stream. */
			LSN_AR_BITS,												/**< The bits combo box of a stream. */
			LSN_AR_DITHER,												/**< The Dither check box of a stream. */
			LSN_AR_START,												/**< The start-condition combo box of a stream. */
			LSN_AR_END,													/**< The end-condition combo box of a stream. */
			LSN_AR_START_PARM,											/**< The start-condition parameter field of a stream. */
			LSN_AR_END_PARM,											/**< The end-condition parameter field of a stream. */
			LSN_AR_PATH_LABEL,											/**< The path label of a stream. */
			LSN_AR_HZ_LABEL,											/**< The sample-rate label of a stream. */
			LSN_AR_FORMAT_LABEL,										/**< The format label of a stream. */
			LSN_AR_BITS_LABEL,											/**< The bits label of a stream. */
			LSN_AR_START_LABEL,											/**< The start-condition label of a stream. */
			LSN_AR_END_LABEL,											/**< The end-condition label of a stream. */
			LSN_AR_STRIDE										= 20,	/**< The distance between the IDs of one stream and the next. */
			LSN_AR_META_FORMAT									= 60,	/**< The metadata-format combo box. */
			LSN_AR_META_ENABLED,										/**< The metadata Enabled check box. */
			LSN_AR_META_ALL,											/**< The All button of the metadata. */
			LSN_AR_META_NONE,											/**< The None button of the metadata. */
			LSN_AR_META											= 70,	/**< The first metadata check box. */
		};

	}

	/**
	 * Shows the Audio dialog.
	 *
	 * \param _cContext The application context.
	 * \param _oOptions The options to edit.
	 * \param _dApuHz The APU clock rate, the sample rate of the raw stream.
	 * \return Returns true if OK was pressed.
	 */
	bool CLinuxInputDialogs::ShowAudio( const LSN_CONTEXT &_cContext, LSN_OPTIONS &_oOptions, double _dApuHz ) {
		CLinuxDialog dDlg( _cContext.pdDisplay, (*_cContext.pfFont) );
		CAudioPageModel apmPages[2];
		apmPages[0].Init( &_oOptions.aoGlobalAudioOptions );
		apmPages[1].Init( &_oOptions.aoThisGameAudioOptions );
		CAudioRecordingModel armRecording;
		armRecording.Init( &_oOptions, _dApuHz );
		const auto gpLayout = CPortableAudioLayouts::GeneralPage();
		const auto rpLayout = CPortableAudioLayouts::RecordingPage();
		const int iM = CPortableInputLayouts::LSN_M;
		const std::vector<std::string> vTabs = { CPortableStrings::m_pcAoGlobal, CPortableStrings::m_pcAoPerGame, CPortableStrings::m_pcAoStreamToFile };
		const int iTabsH = TabsHeight( (*_cContext.pfFont), vTabs, gpLayout.iW, 1 );
		const int iPageX = iM, iPageY = iM + iTabsH;
		auto & cTabs = dDlg.Add( CLinuxDialog::LSN_T_TABS, LSN_ID_TABS, { iM, iM, gpLayout.iW, iTabsH + gpLayout.iH } );
		cTabs.vItems = vTabs;
		cTabs.iCheckTab = 1;
		cTabs.bTabChecked = !_oOptions.aoThisGameAudioOptions.bUseGlobal;
		cTabs.iSel = _oOptions.ui16AudioOptionsTab < 3 ? int( _oOptions.ui16AudioOptionsTab ) : (cTabs.bTabChecked ? 1 : 0);
		const char * pcTrackLabels[CAudioPageModel::LSN_TR_TOTAL] = {
			CPortableStrings::m_pcAoVolume, CPortableStrings::m_pcAoBgVol, CPortableStrings::m_pcAoVolume, CPortableStrings::m_pcAoP1Volume,
			CPortableStrings::m_pcAoP2Volume, CPortableStrings::m_pcAoTriVolume, CPortableStrings::m_pcAoNoiseVolume, CPortableStrings::m_pcAoDmcVolume,
			CPortableStrings::m_pcAoSignalInterferenceVolume,
		};
		const char * pcFilterLabels[CAudioPageModel::LSN_FE_TOTAL] = {
			CPortableStrings::m_pcAoLpf, CPortableStrings::m_pcAoHpf1, CPortableStrings::m_pcAoHpf2, CPortableStrings::m_pcAoHpf3,
		};
		for ( int P = 0; P < 2; ++P ) {
			const int iBase = LSN_ID_PAGE_BASE + P * LSN_ID_PAGE_STRIDE;
			auto aAdd = [&]( CLinuxDialog::LSN_TYPE _tType, int _iId, const LSN_UI_RECT &_rRect, const std::string &_sText ) -> CLinuxDialog::LSN_CONTROL & {
				return dDlg.Add( _tType, iBase + _iId, Offset( _rRect, iPageX, iPageY ), _sText, P, LSN_ID_TABS );
			};
			aAdd( CLinuxDialog::LSN_T_GROUP, LSN_AI_GROUP, gpLayout.rGeneralGroup, CPortableStrings::m_pcAoGeneral );
			aAdd( CLinuxDialog::LSN_T_LABEL, LSN_AI_LABEL, gpLayout.rDeviceLabel, CPortableStrings::m_pcAoDevice );
			aAdd( CLinuxDialog::LSN_T_COMBO, LSN_AI_DEVICE, gpLayout.rDevice, "" );
			aAdd( CLinuxDialog::LSN_T_CHECK, LSN_AI_ENABLED, gpLayout.rEnabled, CPortableStrings::m_pcAoEnabled );
			aAdd( CLinuxDialog::LSN_T_LABEL, LSN_AI_LABEL + 1, gpLayout.rFormatLabel, CPortableStrings::m_pcAoFormat );
			aAdd( CLinuxDialog::LSN_T_COMBO, LSN_AI_FORMAT, gpLayout.rFormat, "" );
			aAdd( CLinuxDialog::LSN_T_CHECK, LSN_AI_DITHER, gpLayout.rDither, CPortableStrings::m_pcAoDither );
			aAdd( CLinuxDialog::LSN_T_GROUP, LSN_AI_GROUP + 1, gpLayout.rCharGroup, CPortableStrings::m_pcAoCharacteristics );
			aAdd( CLinuxDialog::LSN_T_LABEL, LSN_AI_LABEL + 2, gpLayout.rPresetLabel, CPortableStrings::m_pcAoPreset );
			aAdd( CLinuxDialog::LSN_T_COMBO, LSN_AI_PRESET, gpLayout.rPreset, "" );
			for ( int I = 0; I < CAudioPageModel::LSN_FE_TOTAL; ++I ) {
				aAdd( CLinuxDialog::LSN_T_LABEL, LSN_AI_LABEL + 3 + I, gpLayout.rFilterLabel[I], pcFilterLabels[I] );
				aAdd( CLinuxDialog::LSN_T_EDIT, LSN_AI_FILTER + I, gpLayout.rFilter[I], "" );
				aAdd( CLinuxDialog::LSN_T_CHECK, LSN_AI_FILTER_CHECK + I, gpLayout.rFilterCheck[I], CPortableStrings::m_pcAoEnabled );
			}
			for ( int I = 0; I < CAudioPageModel::LSN_TR_TOTAL; ++I ) {
				aAdd( CLinuxDialog::LSN_T_LABEL, LSN_AI_LABEL + 10 + I, gpLayout.rTrackLabel[I], pcTrackLabels[I] );
				aAdd( CLinuxDialog::LSN_T_TRACK, LSN_AI_TRACK + I, gpLayout.rTrack[I], "" ).iMax = CAudioPageModel::TrackMax( CAudioPageModel::LSN_TRACKS( I ) );
				aAdd( CLinuxDialog::LSN_T_EDIT, LSN_AI_TRACK_EDIT + I, gpLayout.rTrackEdit[I], "" );
			}
			aAdd( CLinuxDialog::LSN_T_CHECK, LSN_AI_INVERT, gpLayout.rInvert, CPortableStrings::m_pcAoInvert );
			aAdd( CLinuxDialog::LSN_T_CHECK, LSN_AI_SIGNAL_INTERFERENCE, gpLayout.rSignalInterference, CPortableStrings::m_pcAoSignalInterference );
			aAdd( CLinuxDialog::LSN_T_CHECK, LSN_AI_RP2A03, gpLayout.rRp2A03, CPortableStrings::m_pcAoRp2A03 );
		}
		const int iRecBase = LSN_ID_PAGE_BASE + 2 * LSN_ID_PAGE_STRIDE;
		auto aRec = [&]( CLinuxDialog::LSN_TYPE _tType, int _iId, const LSN_UI_RECT &_rRect, const std::string &_sText ) -> CLinuxDialog::LSN_CONTROL & {
			return dDlg.Add( _tType, _iId ? iRecBase + _iId : 0, Offset( _rRect, iPageX, iPageY ), _sText, 2, LSN_ID_TABS );
		};
		for ( int S = 0; S < CAudioRecordingModel::LSN_S_TOTAL; ++S ) {
			const auto & srThis = rpLayout.srStreams[S];
			const int iS = S * LSN_AR_STRIDE;
			aRec( CLinuxDialog::LSN_T_GROUP, 0, srThis.rGroup, S == 0 ? CPortableStrings::m_pcAoRaw : CPortableStrings::m_pcAoCaptureOutput );
			aRec( CLinuxDialog::LSN_T_LABEL, iS + LSN_AR_PATH_LABEL, srThis.rPathLabel, CPortableStrings::m_pcAoPath );
			aRec( CLinuxDialog::LSN_T_EDIT, iS + LSN_AR_PATH, srThis.rPath, "" ).sMaxLen = 4096;
			aRec( CLinuxDialog::LSN_T_BUTTON, iS + LSN_AR_BROWSE, srThis.rBrowse, CPortableStrings::m_pcAoBrowse );
			aRec( CLinuxDialog::LSN_T_LABEL, iS + LSN_AR_HZ_LABEL, srThis.rHzLabel, CPortableStrings::m_pcAoHz );
			aRec( CLinuxDialog::LSN_T_EDIT, iS + LSN_AR_HZ, srThis.rHz, armRecording.HzText( CAudioRecordingModel::LSN_STREAMS( S ) ) ).bEnabled = false;
			aRec( CLinuxDialog::LSN_T_CHECK, iS + LSN_AR_ENABLED, srThis.rEnabled, CPortableStrings::m_pcAoEnabled );
			aRec( CLinuxDialog::LSN_T_LABEL, iS + LSN_AR_FORMAT_LABEL, srThis.rFormatLabel, CPortableStrings::m_pcAoFormat );
			aRec( CLinuxDialog::LSN_T_COMBO, iS + LSN_AR_FORMAT, srThis.rFormat, "" );
			aRec( CLinuxDialog::LSN_T_LABEL, iS + LSN_AR_BITS_LABEL, srThis.rBitsLabel, CPortableStrings::m_pcAoBits );
			aRec( CLinuxDialog::LSN_T_COMBO, iS + LSN_AR_BITS, srThis.rBits, "" );
			aRec( CLinuxDialog::LSN_T_CHECK, iS + LSN_AR_DITHER, srThis.rDither, CPortableStrings::m_pcAoDither );
			aRec( CLinuxDialog::LSN_T_LABEL, iS + LSN_AR_START_LABEL, srThis.rStartLabel, CPortableStrings::m_pcAoStartCondition );
			aRec( CLinuxDialog::LSN_T_COMBO, iS + LSN_AR_START, srThis.rStart, "" );
			aRec( CLinuxDialog::LSN_T_LABEL, iS + LSN_AR_END_LABEL, srThis.rEndLabel, CPortableStrings::m_pcAoEndCondition );
			aRec( CLinuxDialog::LSN_T_COMBO, iS + LSN_AR_END, srThis.rEnd, "" );
			aRec( CLinuxDialog::LSN_T_EDIT, iS + LSN_AR_START_PARM, srThis.rStartParm, "" );
			aRec( CLinuxDialog::LSN_T_EDIT, iS + LSN_AR_END_PARM, srThis.rEndParm, "" );
			if ( S == CAudioRecordingModel::LSN_S_RAW ) {
				aRec( CLinuxDialog::LSN_T_GROUP, 0, rpLayout.rMetaGroup, CPortableStrings::m_pcAoMetadata );
				aRec( CLinuxDialog::LSN_T_COMBO, LSN_AR_META_FORMAT, rpLayout.rMetaFormat, "" );
				aRec( CLinuxDialog::LSN_T_CHECK, LSN_AR_META_ENABLED, rpLayout.rMetaEnabled, CPortableStrings::m_pcAoEnabled );
				aRec( CLinuxDialog::LSN_T_CHECK, LSN_AR_META_ALL, rpLayout.rMetaAll, CPortableStrings::m_pcAoMetaAll );
				aRec( CLinuxDialog::LSN_T_CHECK, LSN_AR_META_NONE, rpLayout.rMetaNone, CPortableStrings::m_pcAoMetaNone );
				const char * pcMeta[CAudioRecordingModel::LSN_M_TOTAL] = {
					CPortableStrings::m_pcAoMetaPulse1, CPortableStrings::m_pcAoMetaPulse2, CPortableStrings::m_pcAoMetaTriangle, CPortableStrings::m_pcAoMetaNoise,
					CPortableStrings::m_pcAoMetaDmc, CPortableStrings::m_pcAoMetaStatus, CPortableStrings::m_pcAoMetaFrame, CPortableStrings::m_pcAoCaptureAll,
				};
				for ( int I = 0; I < CAudioRecordingModel::LSN_M_TOTAL; ++I ) {
					aRec( CLinuxDialog::LSN_T_CHECK, LSN_AR_META + I, rpLayout.rMeta[I], pcMeta[I] );
				}
			}
		}
		const int iW = gpLayout.iW + iM * 2;
		const int iButtonsY = iM + iTabsH + gpLayout.iH + iM;
		const int iBtnW = CPortableInputLayouts::LSN_BUTTON_W;
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_ID_OK, { iW - iM - iBtnW * 2 - iM, iButtonsY, iBtnW, CPortableInputLayouts::LSN_CTRL }, CPortableStrings::m_pcOk );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_ID_CANCEL, { iW - iM - iBtnW, iButtonsY, iBtnW, CPortableInputLayouts::LSN_CTRL }, CPortableStrings::m_pcCancel );
		dDlg.iDefault = LSN_ID_OK;
		dDlg.iCancel = LSN_ID_CANCEL;

		const auto vPresets = CAudioPageModel::PresetChoices();
		auto aRefresh = [&]() {
			const auto * pcTabs = dDlg.Find( LSN_ID_TABS );
			for ( int P = 0; P < 2; ++P ) {
				const int iBase = LSN_ID_PAGE_BASE + P * LSN_ID_PAGE_STRIDE;
				CAudioPageModel & apmThis = apmPages[P];
				const bool bPage = P == 0 || (pcTabs && pcTabs->bTabChecked);
				for ( int I = LSN_AI_DEVICE; I < LSN_AI_GROUP + 2; ++I ) { dDlg.SetEnabled( iBase + I, bPage ); }
				dDlg.SetItems( iBase + LSN_AI_DEVICE, Texts( apmThis.DeviceChoices() ), apmThis.DeviceIndex() );
				dDlg.SetItems( iBase + LSN_AI_FORMAT, Texts( apmThis.FormatChoices() ), apmThis.FormatIndex() );
				dDlg.SetItems( iBase + LSN_AI_PRESET, Texts( vPresets ), apmThis.PresetIndex() );
				dDlg.SetChecked( iBase + LSN_AI_ENABLED, apmThis.Checked( CAudioPageModel::LSN_CH_ENABLED ) );
				dDlg.SetChecked( iBase + LSN_AI_DITHER, apmThis.Checked( CAudioPageModel::LSN_CH_DITHER ) );
				dDlg.SetEnabled( iBase + LSN_AI_DITHER, bPage && apmThis.DitherEnabled() );
				dDlg.SetChecked( iBase + LSN_AI_INVERT, apmThis.Checked( CAudioPageModel::LSN_CH_INVERT ) );
				dDlg.SetChecked( iBase + LSN_AI_SIGNAL_INTERFERENCE, apmThis.Checked( CAudioPageModel::LSN_CH_SIGNAL_INTERFERENCE ) );
				dDlg.SetChecked( iBase + LSN_AI_RP2A03, apmThis.Checked( CAudioPageModel::LSN_CH_RP2A02 ) );
				for ( int I = 0; I < CAudioPageModel::LSN_FE_TOTAL; ++I ) {
					dDlg.SetText( iBase + LSN_AI_FILTER + I, apmThis.FilterText( CAudioPageModel::LSN_FILTERS( I ) ) );
					dDlg.SetChecked( iBase + LSN_AI_FILTER_CHECK + I, apmThis.Checked( CAudioPageModel::LSN_CHECKS( CAudioPageModel::LSN_CH_LPF + I ) ) );
				}
				for ( int I = 0; I < CAudioPageModel::LSN_TR_TOTAL; ++I ) {
					if ( auto * pcTrack = dDlg.Find( iBase + LSN_AI_TRACK + I ) ) { pcTrack->iSel = apmThis.Track( CAudioPageModel::LSN_TRACKS( I ) ); }
					dDlg.SetText( iBase + LSN_AI_TRACK_EDIT + I, apmThis.TrackText( CAudioPageModel::LSN_TRACKS( I ) ) );
				}
			}
			for ( int S = 0; S < CAudioRecordingModel::LSN_S_TOTAL; ++S ) {
				const auto sStream = CAudioRecordingModel::LSN_STREAMS( S );
				const auto & sThis = armRecording.Stream( sStream );
				const int iS = iRecBase + S * LSN_AR_STRIDE;
				const bool bOn = armRecording.Enabled( sStream );
				dDlg.SetText( iS + LSN_AR_PATH, sThis.sPath );
				dDlg.SetChecked( iS + LSN_AR_ENABLED, sThis.bEnabled );
				dDlg.SetItems( iS + LSN_AR_FORMAT, Texts( CAudioRecordingModel::FormatChoices() ), CInputPageModel::IndexOf( CAudioRecordingModel::FormatChoices(), sThis.i64Format ) );
				dDlg.SetItems( iS + LSN_AR_BITS, Texts( CAudioRecordingModel::BitsChoices() ), CInputPageModel::IndexOf( CAudioRecordingModel::BitsChoices(), sThis.i64Bits ) );
				dDlg.SetChecked( iS + LSN_AR_DITHER, sThis.bDither );
				dDlg.SetItems( iS + LSN_AR_START, Texts( CAudioRecordingModel::StartChoices() ), CInputPageModel::IndexOf( CAudioRecordingModel::StartChoices(), sThis.i64Start ) );
				dDlg.SetItems( iS + LSN_AR_END, Texts( CAudioRecordingModel::EndChoices() ), CInputPageModel::IndexOf( CAudioRecordingModel::EndChoices(), sThis.i64End ) );
				dDlg.SetText( iS + LSN_AR_START_PARM, sThis.sStart );
				dDlg.SetText( iS + LSN_AR_END_PARM, sThis.sEnd );
				const int iOnIds[] = { LSN_AR_PATH, LSN_AR_BROWSE, LSN_AR_FORMAT, LSN_AR_START, LSN_AR_END, LSN_AR_PATH_LABEL, LSN_AR_HZ_LABEL, LSN_AR_FORMAT_LABEL, LSN_AR_START_LABEL, LSN_AR_END_LABEL };
				for ( auto iThis : iOnIds ) { dDlg.SetEnabled( iS + iThis, bOn ); }
				dDlg.SetEnabled( iS + LSN_AR_BITS, armRecording.BitsEnabled( sStream ) );
				dDlg.SetEnabled( iS + LSN_AR_BITS_LABEL, armRecording.BitsEnabled( sStream ) );
				dDlg.SetEnabled( iS + LSN_AR_DITHER, armRecording.DitherEnabled( sStream ) );
				dDlg.SetEnabled( iS + LSN_AR_START_PARM, armRecording.StartParmEnabled( sStream ) );
				dDlg.SetEnabled( iS + LSN_AR_END_PARM, armRecording.EndParmEnabled( sStream ) );
				if ( S == CAudioRecordingModel::LSN_S_RAW ) {
					dDlg.SetItems( iRecBase + LSN_AR_META_FORMAT, Texts( CAudioRecordingModel::MetaFormatChoices() ), 0 );
					dDlg.SetChecked( iRecBase + LSN_AR_META_ENABLED, sThis.bMeta );
					dDlg.SetEnabled( iRecBase + LSN_AR_META_ENABLED, bOn );
					const bool bMeta = armRecording.MetaEnabled( sStream );
					dDlg.SetEnabled( iRecBase + LSN_AR_META_FORMAT, bMeta );
					dDlg.SetEnabled( iRecBase + LSN_AR_META_ALL, bMeta );
					dDlg.SetEnabled( iRecBase + LSN_AR_META_NONE, bMeta );
					dDlg.SetChecked( iRecBase + LSN_AR_META_ALL, false );
					dDlg.SetChecked( iRecBase + LSN_AR_META_NONE, false );
					for ( int I = 0; I < CAudioRecordingModel::LSN_M_TOTAL; ++I ) {
						dDlg.SetChecked( iRecBase + LSN_AR_META + I, sThis.bMetaFlags[I] );
						dDlg.SetEnabled( iRecBase + LSN_AR_META + I, bMeta );
					}
				}
			}
		};
		bool bOk = false;
		dDlg.fAppIdle = _cContext.fAppIdle;
		dDlg.fOther = _cContext.fOther;
		dDlg.fClose = [&]() { dDlg.End( 0 ); };
		dDlg.fCommand = [&]( int _iId, CLinuxDialog::LSN_EVENT _eEvent ) {
			if ( _iId == LSN_ID_OK ) {
				CAudioRecordingModel::LSN_STREAMS sBad = CAudioRecordingModel::LSN_S_RAW;
				std::string sError;
				const auto vRes = armRecording.Verify( sBad, sError );
				if ( vRes != CAudioRecordingModel::LSN_V_OK ) {
					if ( auto * pcTabs = dDlg.Find( LSN_ID_TABS ) ) { pcTabs->iSel = 2; }
					dDlg.Dirty();
					CLinuxDialog::MessageBox( _cContext.pdDisplay, dDlg.Wnd(), (*_cContext.pfFont), CPortableStrings::m_pcError, sError, { CPortableStrings::m_pcOk }, _cContext.fAppIdle, _cContext.fOther );
					const int iFocus = vRes == CAudioRecordingModel::LSN_V_PATH ? LSN_AR_PATH : (vRes == CAudioRecordingModel::LSN_V_START ? LSN_AR_START_PARM : LSN_AR_END_PARM);
					dDlg.SetFocus( iRecBase + sBad * LSN_AR_STRIDE + iFocus, true );
					return;
				}
				for ( auto & apmThis : apmPages ) { apmThis.Save(); }
				armRecording.Save();
				if ( auto * pcTabs = dDlg.Find( LSN_ID_TABS ) ) {
					_oOptions.aoThisGameAudioOptions.bUseGlobal = !pcTabs->bTabChecked;
					_oOptions.ui16AudioOptionsTab = uint32_t( std::max( pcTabs->iSel, 0 ) );
				}
				bOk = true;
				dDlg.End( 1 );
				return;
			}
			if ( _iId == LSN_ID_CANCEL ) {
				dDlg.End( 0 );
				return;
			}
			if ( _iId == LSN_ID_TABS ) {
				if ( _eEvent == CLinuxDialog::LSN_E_CHECK ) {
					if ( auto * pcTabs = dDlg.Find( LSN_ID_TABS ) ) { pcTabs->iSel = pcTabs->bTabChecked ? 1 : 0; }
					aRefresh();
				}
				return;
			}
			auto * pcCtrl = dDlg.Find( _iId );
			if ( !pcCtrl ) { return; }
			if ( _iId >= iRecBase ) {
				const int iLocal = _iId - iRecBase;
				if ( iLocal >= LSN_AR_META_FORMAT ) {
					auto & sRaw = armRecording.Stream( CAudioRecordingModel::LSN_S_RAW );
					if ( iLocal == LSN_AR_META_ENABLED ) { sRaw.bMeta = pcCtrl->bChecked; }
					else if ( iLocal == LSN_AR_META_ALL ) { armRecording.SetAllMeta( CAudioRecordingModel::LSN_S_RAW, true ); }
					else if ( iLocal == LSN_AR_META_NONE ) { armRecording.SetAllMeta( CAudioRecordingModel::LSN_S_RAW, false ); }
					else if ( iLocal >= LSN_AR_META && iLocal < LSN_AR_META + CAudioRecordingModel::LSN_M_TOTAL ) { sRaw.bMetaFlags[iLocal-LSN_AR_META] = pcCtrl->bChecked; }
					aRefresh();
					return;
				}
				const auto sStream = CAudioRecordingModel::LSN_STREAMS( iLocal / LSN_AR_STRIDE );
				auto & sThis = armRecording.Stream( sStream );
				const int iCtrl = iLocal % LSN_AR_STRIDE;
				switch ( iCtrl ) {
					case LSN_AR_PATH : { sThis.sPath = pcCtrl->sText; break; }
					case LSN_AR_START_PARM : { sThis.sStart = pcCtrl->sText; break; }
					case LSN_AR_END_PARM : { sThis.sEnd = pcCtrl->sText; break; }
					case LSN_AR_ENABLED : { sThis.bEnabled = pcCtrl->bChecked; break; }
					case LSN_AR_DITHER : { sThis.bDither = pcCtrl->bChecked; break; }
					case LSN_AR_FORMAT : {
						if ( pcCtrl->iSel >= 0 ) { sThis.i64Format = CAudioRecordingModel::FormatChoices()[size_t( pcCtrl->iSel )].i64Value; }
						break;
					}
					case LSN_AR_BITS : {
						if ( pcCtrl->iSel >= 0 ) { sThis.i64Bits = CAudioRecordingModel::BitsChoices()[size_t( pcCtrl->iSel )].i64Value; }
						break;
					}
					case LSN_AR_START : {
						if ( pcCtrl->iSel >= 0 ) { sThis.i64Start = CAudioRecordingModel::StartChoices()[size_t( pcCtrl->iSel )].i64Value; }
						break;
					}
					case LSN_AR_END : {
						if ( pcCtrl->iSel >= 0 ) { sThis.i64End = CAudioRecordingModel::EndChoices()[size_t( pcCtrl->iSel )].i64Value; }
						break;
					}
					case LSN_AR_BROWSE : {
						if ( _cContext.fSaveWav ) {
							std::string sPath = _cContext.fSaveWav( armRecording.BrowseFolder( sStream ) );
							if ( sPath.size() ) { armRecording.SetBrowsedPath( sStream, sPath ); }
						}
						break;
					}
					default : {}
				}
				aRefresh();
				return;
			}
			if ( _iId < LSN_ID_PAGE_BASE ) { return; }
			const int iPage = (_iId - LSN_ID_PAGE_BASE) / LSN_ID_PAGE_STRIDE;
			const int iCtrl = (_iId - LSN_ID_PAGE_BASE) % LSN_ID_PAGE_STRIDE;
			if ( iPage < 0 || iPage > 1 ) { return; }
			CAudioPageModel & apmThis = apmPages[iPage];
			if ( iCtrl == LSN_AI_DEVICE ) { apmThis.SetDevice( pcCtrl->iSel ); }
			else if ( iCtrl == LSN_AI_FORMAT ) { apmThis.SetFormat( pcCtrl->iSel ); }
			else if ( iCtrl == LSN_AI_PRESET ) { apmThis.SetPreset( pcCtrl->iSel ); }
			else if ( iCtrl == LSN_AI_ENABLED ) { apmThis.SetChecked( CAudioPageModel::LSN_CH_ENABLED, pcCtrl->bChecked ); }
			else if ( iCtrl == LSN_AI_DITHER ) { apmThis.SetChecked( CAudioPageModel::LSN_CH_DITHER, pcCtrl->bChecked ); }
			else if ( iCtrl == LSN_AI_INVERT ) { apmThis.SetChecked( CAudioPageModel::LSN_CH_INVERT, pcCtrl->bChecked ); }
			else if ( iCtrl == LSN_AI_SIGNAL_INTERFERENCE ) { apmThis.SetChecked( CAudioPageModel::LSN_CH_SIGNAL_INTERFERENCE, pcCtrl->bChecked ); }
			else if ( iCtrl == LSN_AI_RP2A03 ) { apmThis.SetChecked( CAudioPageModel::LSN_CH_RP2A02, pcCtrl->bChecked ); }
			else if ( iCtrl >= LSN_AI_TRACK && iCtrl < LSN_AI_TRACK + CAudioPageModel::LSN_TR_TOTAL ) {
				apmThis.SetTrack( CAudioPageModel::LSN_TRACKS( iCtrl - LSN_AI_TRACK ), pcCtrl->iSel );
			}
			else if ( iCtrl >= LSN_AI_TRACK_EDIT && iCtrl < LSN_AI_TRACK_EDIT + CAudioPageModel::LSN_TR_TOTAL ) {
				apmThis.SetTrackText( CAudioPageModel::LSN_TRACKS( iCtrl - LSN_AI_TRACK_EDIT ), pcCtrl->sText );
			}
			else if ( iCtrl >= LSN_AI_FILTER && iCtrl < LSN_AI_FILTER + CAudioPageModel::LSN_FE_TOTAL ) {
				apmThis.SetFilterText( CAudioPageModel::LSN_FILTERS( iCtrl - LSN_AI_FILTER ), pcCtrl->sText );
			}
			else if ( iCtrl >= LSN_AI_FILTER_CHECK && iCtrl < LSN_AI_FILTER_CHECK + CAudioPageModel::LSN_FE_TOTAL ) {
				apmThis.SetChecked( CAudioPageModel::LSN_CHECKS( CAudioPageModel::LSN_CH_LPF + iCtrl - LSN_AI_FILTER_CHECK ), pcCtrl->bChecked );
			}
			aRefresh();
		};
		aRefresh();
		dDlg.Create( _cContext.wParent, CPortableStrings::m_pcAudioOptions, iW, iButtonsY + CPortableInputLayouts::LSN_CTRL + iM );
		dDlg.Run();
		return bOk;
	}


	namespace {

		/** The IDs of the controls and context-menu items of the Patch dialog. */
		enum LSN_PATCH_IDS : int {
			LSN_PI_ROM											= 1,	/**< The ROM path field. */
			LSN_PI_ROM_BROWSE,											/**< The ROM Browse button. */
			LSN_PI_TREE,												/**< The tree of patches. */
			LSN_PI_PATCH_BROWSE,										/**< The patch Browse button. */
			LSN_PI_QUICK,												/**< The Quick Patch button. */
			LSN_PI_DETAILS_TABS,										/**< The tabs of the details. */
			LSN_PI_DETAILS,												/**< The details. */
			LSN_PI_INFO_NAME									= 20,	/**< The first name of the ROM information. */
			LSN_PI_INFO_VALUE									= 40,	/**< The first value of the ROM information. */

			LSN_PM_REVEAL_COMPATIBLE							= 1,	/**< Reveal Compatible (context menu). */
			LSN_PM_SELECT_COMPATIBLE,									/**< Select Compatible (context menu). */
			LSN_PM_REVEAL_CRC,											/**< Reveal BPS by CRC (context menu). */
			LSN_PM_EXPAND_SELECTED,										/**< Expand Selected (context menu). */
			LSN_PM_EXPAND_ALL,											/**< Expand All (context menu). */
			LSN_PM_COLLAPSE_SELECTED,									/**< Collapse Selected (context menu). */
			LSN_PM_COLLAPSE_ALL,										/**< Collapse All (context menu). */
		};

		/**
		 * Removes the carriage returns from text.
		 *
		 * \param _sText The text.
		 * \return Returns the text without carriage returns.
		 */
		std::string												NoCr( const std::string &_sText ) {
			std::string sRet;
			for ( char cThis : _sText ) {
				if ( cThis != '\r' ) { sRet.push_back( cThis ); }
			}
			return sRet;
		}

	}

	/**
	 * Shows the Patch dialog.
	 *
	 * \param _cContext The application context.
	 * \param _oOptions The options holding the folders used by the dialog.
	 */
	void CLinuxInputDialogs::ShowPatch( const LSN_CONTEXT &_cContext, LSN_OPTIONS &_oOptions ) {
		CLinuxDialog dDlg( _cContext.pdDisplay, (*_cContext.pfFont) );
		CPatchModel pmModel;
		pmModel.Init( &_oOptions );
		const auto pwLayout = CPortablePatchLayout::PatchWindow();
		dDlg.Add( CLinuxDialog::LSN_T_GROUP, 0, pwLayout.rFileGroup, CPortableStrings::m_pcPatchFile ).Anchor( 0.0f, 0.0f, 1.0f, 0.5f );
		dDlg.Add( CLinuxDialog::LSN_T_LABEL, 0, pwLayout.rRomLabel, CPortableStrings::m_pcPatchRomToPatch );
		auto & cRom = dDlg.Add( CLinuxDialog::LSN_T_EDIT, LSN_PI_ROM, pwLayout.rRom, "" );
		cRom.sMaxLen = 4096;
		cRom.Anchor( 0.0f, 0.0f, 1.0f, 0.0f );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_PI_ROM_BROWSE, pwLayout.rRomBrowse, CPortableStrings::m_pcPatchBrowse ).Anchor( 1.0f, 0.0f, 1.0f, 0.0f );
		dDlg.Add( CLinuxDialog::LSN_T_LABEL, 0, pwLayout.rPatchLabel, CPortableStrings::m_pcPatchPatchFiles );
		auto & cTree = dDlg.Add( CLinuxDialog::LSN_T_LIST, LSN_PI_TREE, pwLayout.rTree, std::string( CPortableStrings::m_pcPatchPatch ) + "\t" + CPortableStrings::m_pcPatchDetails );
		cTree.vColumns = { pwLayout.rTree.iW * 11 / 20, pwLayout.rTree.iW * 9 / 20 };
		cTree.bMulti = true;
		cTree.Anchor( 0.0f, 0.0f, 1.0f, 0.5f );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_PI_PATCH_BROWSE, pwLayout.rPatchBrowse, CPortableStrings::m_pcPatchBrowse ).Anchor( 1.0f, 0.0f, 1.0f, 0.0f );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_PI_QUICK, pwLayout.rQuick, CPortableStrings::m_pcPatchQuickPatch ).Anchor( 1.0f, 0.5f, 1.0f, 0.5f );
		dDlg.Add( CLinuxDialog::LSN_T_GROUP, 0, pwLayout.rInfoGroup, CPortableStrings::m_pcPatchSrcInfo ).Anchor( 0.0f, 0.5f, 1.0f, 0.5f );
		for ( int I = 0; I < CPortablePatchLayout::LSN_INFO_LINES; ++I ) {
			dDlg.Add( CLinuxDialog::LSN_T_LABEL, LSN_PI_INFO_NAME + I, pwLayout.rInfoName[I], "" ).Anchor( 0.0f, 0.5f, 0.0f, 0.5f );
			dDlg.Add( CLinuxDialog::LSN_T_LABEL, LSN_PI_INFO_VALUE + I, pwLayout.rInfoValue[I], "" ).Anchor( 0.0f, 0.5f, 1.0f, 0.5f );
		}
		const int iTabsH = TabsHeight( (*_cContext.pfFont), { CPortableStrings::m_pcPatchDetails }, pwLayout.rDetails.iW, -1 );
		auto & cTabs = dDlg.Add( CLinuxDialog::LSN_T_TABS, LSN_PI_DETAILS_TABS, pwLayout.rDetails );
		cTabs.vItems = { CPortableStrings::m_pcPatchDetails };
		cTabs.iSel = 0;
		cTabs.Anchor( 0.0f, 0.5f, 1.0f, 1.0f );
		dDlg.Add( CLinuxDialog::LSN_T_LIST, LSN_PI_DETAILS, { pwLayout.rDetails.iX + 4, pwLayout.rDetails.iY + iTabsH + 4, pwLayout.rDetails.iW - 8, pwLayout.rDetails.iH - iTabsH - 8 }, "", 0, LSN_PI_DETAILS_TABS ).Anchor( 0.0f, 0.5f, 1.0f, 1.0f );
		int iDetailsW = pwLayout.rDetails.iW - 8;

		std::vector<int> vRows;
		auto aRefresh = [&]() {
			vRows = pmModel.VisibleRows();
			std::vector<std::string> vItems;
			auto * pcTree = dDlg.Find( LSN_PI_TREE );
			pcTree->vRowColors.clear();
			pcTree->vMarked.clear();
			for ( int iNode : vRows ) {
				const auto & nThis = pmModel.Nodes()[size_t( iNode )];
				std::string sRow( size_t( nThis.iDepth ) * 4, ' ' );
				sRow += nThis.vChildren.size() ? (nThis.bExpanded ? "[-] " : "[+] ") : "    ";
				sRow += nThis.sName + "\t" + nThis.sDetails;
				vItems.push_back( sRow );
				pcTree->vRowColors.push_back( CPatchModel::ColorRgba( pmModel.Color( iNode ) ) );
				pcTree->vMarked.push_back( nThis.bSelected ? 1 : 0 );
			}
			pcTree->vItems = vItems;
			const int iRowH = _cContext.pfFont->Height() + 4;
			const int iVisible = std::max( (pcTree->iH - 2 - iRowH) / iRowH, 1 );
			pcTree->iScroll = std::clamp( pcTree->iScroll, 0, std::max( int( vItems.size() ) - iVisible, 0 ) );
			const auto vInfo = pmModel.InfoLines();
			for ( int I = 0; I < CPortablePatchLayout::LSN_INFO_LINES; ++I ) {
				dDlg.SetText( LSN_PI_INFO_NAME + I, size_t( I ) < vInfo.size() ? vInfo[size_t( I )].first : std::string() );
				dDlg.SetText( LSN_PI_INFO_VALUE + I, size_t( I ) < vInfo.size() ? vInfo[size_t( I )].second : std::string() );
			}
			auto * pcDetails = dDlg.Find( LSN_PI_DETAILS );
			iDetailsW = pcDetails->iW;
			pcDetails->vItems = Wrap( (*_cContext.pfFont), NoCr( pmModel.DetailsText() ), pcDetails->iW - 12 );
			if ( pcDetails->vItems.size() == 1 && pcDetails->vItems[0].empty() ) { pcDetails->vItems.clear(); }
			pcDetails->iScroll = 0;
			pcDetails->iSel = -1;
			dDlg.SetEnabled( LSN_PI_QUICK, pmModel.QuickEnabled() );
			dDlg.Dirty();
		};
		auto aError = [&]( const std::string &_sText ) {
			CLinuxDialog::MessageBox( _cContext.pdDisplay, dDlg.Wnd(), (*_cContext.pfFont), CPortableStrings::m_pcError, NoCr( _sText ), { CPortableStrings::m_pcOk }, _cContext.fAppIdle, _cContext.fOther );
		};
		auto aAsk = [&]( const std::string &_sText ) {
			return CLinuxDialog::MessageBox( _cContext.pdDisplay, dDlg.Wnd(), (*_cContext.pfFont), CPortableStrings::m_pcPatchWarnTitle, NoCr( _sText ),
				{ CPortableStrings::m_pcYes, CPortableStrings::m_pcNo }, _cContext.fAppIdle, _cContext.fOther ) == 0;
		};
		auto aQuick = [&]() {
			bool bWarn = false;
			const auto vTargets = pmModel.QuickTargets( bWarn );
			if ( vTargets.empty() || !pmModel.RomLoaded() ) { return; }
			if ( vTargets.size() == 1 ) {
				if ( bWarn && !aAsk( CPortableStrings::m_pcPatchWarnIncompatible1 ) ) { return; }
				if ( !_cContext.fSaveFile ) { return; }
				std::string sPath = _cContext.fSaveFile( CPortableStrings::m_pcPatchTitle, CPortableStrings::m_pcPatchNesFiles, "*.nes *.NES", pmModel.OutputFolder(), pmModel.DefaultOutputName( vTargets[0] ) );
				if ( sPath.empty() ) { return; }
				std::filesystem::path pPath( std::u8string( sPath.begin(), sPath.end() ) );
				if ( !pPath.has_extension() ) { pPath += ".nes"; }
				const std::u8string u8Out = pPath.u8string();
				const std::u8string u8Folder = pPath.parent_path().u8string();
				pmModel.SetOutputFolder( std::string( u8Folder.begin(), u8Folder.end() ) );
				const std::string sError = pmModel.Patch( vTargets[0], std::string( u8Out.begin(), u8Out.end() ) );
				if ( sError.size() ) { aError( sError ); }
				return;
			}
			if ( bWarn && !aAsk( CPortableStrings::m_pcPatchWarnIncompatibleX ) ) { return; }
			if ( !_cContext.fPickFolder ) { return; }
			const std::string sFolder = _cContext.fPickFolder( CPortableStrings::m_pcOutputFolder, pmModel.OutputFolder() );
			if ( sFolder.empty() ) { return; }
			pmModel.SetOutputFolder( sFolder );
			for ( int iNode : vTargets ) {
				const std::string sError = pmModel.Patch( iNode, pmModel.NewFilePath( sFolder, iNode ) );
				if ( sError.size() ) {
					aError( sError );
					break;
				}
			}
		};
		dDlg.fAppIdle = _cContext.fAppIdle;
		dDlg.fOther = _cContext.fOther;
		dDlg.fClose = [&]() { dDlg.End( 0 ); };
		dDlg.fIdle = [&]() {
			auto * pcDetails = dDlg.Find( LSN_PI_DETAILS );
			if ( !pcDetails || pcDetails->iW == iDetailsW ) { return; }
			iDetailsW = pcDetails->iW;
			pcDetails->vItems = Wrap( (*_cContext.pfFont), NoCr( pmModel.DetailsText() ), pcDetails->iW - 12 );
			if ( pcDetails->vItems.size() == 1 && pcDetails->vItems[0].empty() ) { pcDetails->vItems.clear(); }
			dDlg.Dirty();
		};
		dDlg.fContext = [&]( int _iId, int _iX, int _iY ) {
			if ( _iId != LSN_PI_TREE ) { return; }
			auto aItem = []( const char * _pcText, uint32_t _ui32Id, bool _bEnabled ) {
				LSN_MENU_ITEM miItem;
				miItem.sText = _pcText;
				miItem.ui32Id = _ui32Id;
				miItem.bEnabled = _bEnabled;
				return miItem;
			};
			LSN_MENU_ITEM miSep;
			miSep.bSeparator = true;
			const bool bHasItems = pmModel.HasItems();
			const std::vector<LSN_MENU_ITEM> vMenu = {
				aItem( CPortableStrings::m_pcPatchRevealCompatible, LSN_PM_REVEAL_COMPATIBLE, bHasItems ),
				aItem( CPortableStrings::m_pcPatchSelectCompatible, LSN_PM_SELECT_COMPATIBLE, bHasItems ),
				aItem( CPortableStrings::m_pcPatchRevealBps, LSN_PM_REVEAL_CRC, bHasItems ),
				miSep,
				aItem( CPortableStrings::m_pcPatchExpandSelected, LSN_PM_EXPAND_SELECTED, pmModel.AnySelectedHasUnexpandedChildren() ),
				aItem( CPortableStrings::m_pcPatchExpandAll, LSN_PM_EXPAND_ALL, pmModel.AnyHasUnexpandedChildren() ),
				aItem( CPortableStrings::m_pcPatchCollapseSelected, LSN_PM_COLLAPSE_SELECTED, pmModel.AnySelectedHasExpandedChildren() ),
				aItem( CPortableStrings::m_pcPatchCollapseAll, LSN_PM_COLLAPSE_ALL, pmModel.AnyHasExpandedChildren() ),
			};
			switch ( dDlg.Popup( vMenu, _iX, _iY ) ) {
				case LSN_PM_REVEAL_COMPATIBLE : { pmModel.RevealCompatible( false ); break; }
				case LSN_PM_SELECT_COMPATIBLE : { pmModel.RevealCompatible( true ); break; }
				case LSN_PM_REVEAL_CRC : { pmModel.RevealCrc(); break; }
				case LSN_PM_EXPAND_SELECTED : { pmModel.ExpandSelected(); break; }
				case LSN_PM_EXPAND_ALL : { pmModel.ExpandAll(); break; }
				case LSN_PM_COLLAPSE_SELECTED : { pmModel.CollapseSelected(); break; }
				case LSN_PM_COLLAPSE_ALL : { pmModel.CollapseAll(); break; }
				default : { return; }
			}
			aRefresh();
		};
		dDlg.fCommand = [&]( int _iId, CLinuxDialog::LSN_EVENT _eEvent ) {
			auto * pcCtrl = dDlg.Find( _iId );
			switch ( _iId ) {
				case LSN_PI_ROM : {
					if ( _eEvent == CLinuxDialog::LSN_E_CHANGE && pcCtrl ) {
						pmModel.SetRomPath( pcCtrl->sText );
						aRefresh();
					}
					break;
				}
				case LSN_PI_ROM_BROWSE : {
					if ( !_cContext.fOpenFile ) { break; }
					const std::string sFile = _cContext.fOpenFile( CPortableStrings::m_pcPatchTitle, CPortableStrings::m_pcPatchRomFiles, "*.nes *.NES *.zip *.ZIP", pmModel.RomFolder() );
					if ( sFile.empty() ) { break; }
					const std::string sPath = pmModel.RomPathForFile( sFile );
					dDlg.SetText( LSN_PI_ROM, sPath );
					pmModel.SetRomPath( sPath );
					aRefresh();
					break;
				}
				case LSN_PI_PATCH_BROWSE : {
					if ( !_cContext.fOpenFile ) { break; }
					const std::string sFile = _cContext.fOpenFile( CPortableStrings::m_pcPatchTitle, CPortableStrings::m_pcPatchPatchFileTypes, "*.ips *.IPS *.bps *.BPS *.zip *.ZIP", pmModel.PatchFolder() );
					if ( sFile.empty() ) { break; }
					pmModel.LoadPatches( sFile );
					if ( auto * pcTree = dDlg.Find( LSN_PI_TREE ) ) { pcTree->iScroll = 0; }
					aRefresh();
					break;
				}
				case LSN_PI_QUICK : {
					aQuick();
					aRefresh();
					break;
				}
				case LSN_PI_TREE : {
					if ( !pcCtrl ) { break; }
					const int iRow = pcCtrl->iSel;
					if ( iRow >= 0 && size_t( iRow ) < vRows.size() ) {
						const auto & nThis = pmModel.Nodes()[size_t( vRows[size_t( iRow )] )];
						const int iToggleW = 4 + nThis.iDepth * 4 * _cContext.pfFont->TextWidth( " " ) + _cContext.pfFont->TextWidth( "[-] " );
						if ( nThis.vChildren.size() && pcCtrl->iClickX < iToggleW ) {
							pmModel.SetExpanded( vRows[size_t( iRow )], !nThis.bExpanded );
						}
					}
					pmModel.ClearSelection();
					for ( size_t I = 0; I < vRows.size() && I < pcCtrl->vMarked.size(); ++I ) {
						if ( pcCtrl->vMarked[I] ) { pmModel.SetSelected( vRows[I], true ); }
					}
					aRefresh();
					break;
				}
				default : {}
			}
		};
		aRefresh();
		dDlg.Create( _cContext.wParent, CPortableStrings::m_pcPatchTitle, pwLayout.iW, pwLayout.iH, true );
		dDlg.Run();
	}


	/**
	 * Shows the Video dialog.
	 *
	 * \param _cContext The application context.
	 * \param _peEmu The emulator whose video options are edited.
	 * \return Returns true if OK was pressed.
	 */
	bool CLinuxInputDialogs::ShowVideo( const LSN_CONTEXT &_cContext, CPortableEmulator &_peEmu ) {
		enum LSN_VIDEO_IDS : int {
			LSN_VI_OK											= 1,
			LSN_VI_CANCEL,
			LSN_VI_TABS,
			LSN_VI_SUB_GLOBAL,
			LSN_VI_SUB_PER_GAME,
			LSN_VI_PAGE_BASE									= 1000,
			LSN_VI_PAGE_STRIDE									= 1000,
			LSN_VI_PRESET_LABEL									= 1,
			LSN_VI_PRESET,
			LSN_VI_DEFAULTS,
			LSN_VI_CONV_DEFAULTS,
			LSN_VI_GROUP										= 10,
			LSN_VI_FIELD										= 100,
			LSN_VI_FIELD_STRIDE									= 4,
		};
		CLinuxDialog dDlg( _cContext.pdDisplay, (*_cContext.pfFont) );
		CVideoOptionsModel vomModel;
		vomModel.Init( &_peEmu );
		const int iM = CPortableInputLayouts::LSN_M;
		const int iCtrl = CPortableInputLayouts::LSN_CTRL;
		std::vector<CPortableVideoLayout::LSN_PAGE_RECTS> vRects;
		int iSettingsW = 0, iSettingsH = 0;
		for ( size_t P = 0; P < vomModel.PageCount(); ++P ) {
			vRects.push_back( CPortableVideoLayout::Page( vomModel.Page( P ) ) );
			if ( P ) {
				iSettingsW = std::max( iSettingsW, vRects[P].iW );
				iSettingsH = std::max( iSettingsH, vRects[P].iH );
			}
		}
		std::vector<std::string> vKinds;
		for ( size_t K = 0; K < CVideoOptionsModel::KindCount(); ++K ) { vKinds.push_back( vomModel.Page( CVideoOptionsModel::SettingsPage( true, K ) ).sName ); }
		const std::vector<std::string> vTabs = { CPortableStrings::m_pcVoOutput, CPortableStrings::m_pcVoGlobal, CPortableStrings::m_pcVoPerGame };
		const int iSubW = iSettingsW;
		const int iSubTabsH = TabsHeight( (*_cContext.pfFont), vKinds, iSubW, -1 );
		const int iInnerW = std::max( vRects[0].iW, iSubW + iM * 2 );
		const int iInnerH = std::max( vRects[0].iH, iM + iSubTabsH + iSettingsH + iM );
		const int iTabsH = TabsHeight( (*_cContext.pfFont), vTabs, iInnerW, 2 );
		const int iPageY = iM + iTabsH;
		auto & cTabs = dDlg.Add( CLinuxDialog::LSN_T_TABS, LSN_VI_TABS, { iM, iM, iInnerW, iTabsH + iInnerH } );
		cTabs.vItems = vTabs;
		cTabs.iCheckTab = vomModel.PerGameAvailable() ? 2 : -1;
		cTabs.bTabChecked = vomModel.PerGameInUse();
		cTabs.iSel = cTabs.bTabChecked ? 2 : 1;
		for ( int G = 0; G < 2; ++G ) {
			auto & cSub = dDlg.Add( CLinuxDialog::LSN_T_TABS, G == 0 ? LSN_VI_SUB_GLOBAL : LSN_VI_SUB_PER_GAME, { iM * 2, iPageY + iM, iSubW, iSubTabsH + iSettingsH }, "", G + 1, LSN_VI_TABS );
			cSub.vItems = vKinds;
			cSub.iSel = int( vomModel.StartKind() );
		}
		auto aPageOf = [&]( size_t _sPage, int &_iPage, int &_iTabs, int &_iX, int &_iY ) {
			if ( _sPage == 0 ) {
				_iPage = 0;
				_iTabs = LSN_VI_TABS;
				_iX = iM;
				_iY = iPageY;
				return;
			}
			const bool bGlobal = _sPage <= CVideoOptionsModel::KindCount();
			_iPage = int( (_sPage - 1) % CVideoOptionsModel::KindCount() );
			_iTabs = bGlobal ? LSN_VI_SUB_GLOBAL : LSN_VI_SUB_PER_GAME;
			_iX = iM * 2;
			_iY = iPageY + iM + iSubTabsH;
		};
		for ( size_t P = 0; P < vomModel.PageCount(); ++P ) {
			int iPage, iTabsId, iX, iY;
			aPageOf( P, iPage, iTabsId, iX, iY );
			const int iBase = LSN_VI_PAGE_BASE + int( P ) * LSN_VI_PAGE_STRIDE;
			const auto & prPage = vRects[P];
			auto aAdd = [&]( CLinuxDialog::LSN_TYPE _tType, int _iId, const LSN_UI_RECT &_rRect, const std::string &_sText ) -> CLinuxDialog::LSN_CONTROL & {
				return dDlg.Add( _tType, _iId ? iBase + _iId : 0, Offset( _rRect, iX, iY ), _sText, iPage, iTabsId );
			};
			if ( prPage.bPresets ) {
				aAdd( CLinuxDialog::LSN_T_LABEL, LSN_VI_PRESET_LABEL, prPage.rPresetLabel, CPortableStrings::m_pcVoRegionalPreset );
				aAdd( CLinuxDialog::LSN_T_COMBO, LSN_VI_PRESET, prPage.rPreset, "" );
			}
			for ( size_t I = 0; I < prPage.vGroups.size(); ++I ) {
				const auto & grGroup = prPage.vGroups[I];
				aAdd( CLinuxDialog::LSN_T_GROUP, LSN_VI_GROUP + int( I ), grGroup.rGroup, grGroup.sLabel );
				for ( const auto & rrRow : grGroup.vRows ) {
					const int iField = LSN_VI_FIELD + int( rrRow.vfField ) * LSN_VI_FIELD_STRIDE;
					switch ( CVideoOptionsFields::Info( rrRow.vfField ).vftType ) {
						case CVideoOptionsFields::LSN_VFT_COMBO : {
							aAdd( CLinuxDialog::LSN_T_LABEL, iField + 1, rrRow.rLabel, "" );
							aAdd( CLinuxDialog::LSN_T_COMBO, iField, rrRow.rControl, "" );
							break;
						}
						case CVideoOptionsFields::LSN_VFT_CHECK : {
							aAdd( CLinuxDialog::LSN_T_CHECK, iField, rrRow.rControl, "" );
							break;
						}
						case CVideoOptionsFields::LSN_VFT_DISPLAY : {
							aAdd( CLinuxDialog::LSN_T_SWATCHES, iField, rrRow.rControl, "" );
							break;
						}
						default : {
							aAdd( CLinuxDialog::LSN_T_LABEL, iField + 1, rrRow.rLabel, "" );
							aAdd( CLinuxDialog::LSN_T_EDIT, iField, rrRow.rControl, "" );
						}
					}
					if ( rrRow.bDesc ) {
						aAdd( CLinuxDialog::LSN_T_LABEL, iField + 2, rrRow.rDesc, CVideoOptionsModel::ToolTip( rrRow.vfField ) ).bWrap = true;
					}
					else if ( auto * pcCtrl = dDlg.Find( iField ) ) {
						pcCtrl->sTip = NoCr( CVideoOptionsModel::ToolTip( rrRow.vfField ) );
					}
					if ( rrRow.vfCompanion != CVideoOptionsFields::LSN_VF_TOTAL ) {
						const int iCompanion = LSN_VI_FIELD + int( rrRow.vfCompanion ) * LSN_VI_FIELD_STRIDE;
						auto & cEdit = aAdd( CLinuxDialog::LSN_T_EDIT, iCompanion, rrRow.rCompanion, "" );
						cEdit.sMaxLen = 1024;
						cEdit.sTip = NoCr( CVideoOptionsModel::ToolTip( rrRow.vfCompanion ) );
						aAdd( CLinuxDialog::LSN_T_LABEL, iCompanion + 1, rrRow.rResult, "" ).bWrap = true;
					}
				}
				if ( grGroup.bDefaults ) { aAdd( CLinuxDialog::LSN_T_BUTTON, LSN_VI_CONV_DEFAULTS, grGroup.rDefaults, CPortableStrings::m_pcVoRestoreDefaults ); }
			}
			aAdd( CLinuxDialog::LSN_T_BUTTON, LSN_VI_DEFAULTS, prPage.rDefaults, CPortableStrings::m_pcVoRestoreDefaults );
		}
		const int iW = iInnerW + iM * 2;
		const int iButtonsY = iM + iTabsH + iInnerH + iM;
		const int iBtnW = CPortableInputLayouts::LSN_BUTTON_W;
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_VI_OK, { iW - iM - iBtnW * 2 - iM, iButtonsY, iBtnW, iCtrl }, CPortableStrings::m_pcOk );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_VI_CANCEL, { iW - iM - iBtnW, iButtonsY, iBtnW, iCtrl }, CPortableStrings::m_pcCancel );
		dDlg.iDefault = LSN_VI_OK;
		dDlg.iCancel = LSN_VI_CANCEL;

		auto aCurPage = [&]() -> size_t {
			const auto * pcTabs = dDlg.Find( LSN_VI_TABS );
			if ( !pcTabs || pcTabs->iSel <= 0 ) { return 0; }
			const auto * pcSub = dDlg.Find( pcTabs->iSel == 1 ? LSN_VI_SUB_GLOBAL : LSN_VI_SUB_PER_GAME );
			const size_t sKind = pcSub && pcSub->iSel >= 0 ? size_t( pcSub->iSel ) : 0;
			return CVideoOptionsModel::SettingsPage( pcTabs->iSel == 1, sKind );
		};
		auto aRefreshPage = [&]( size_t _sPage ) {
			const int iBase = LSN_VI_PAGE_BASE + int( _sPage ) * LSN_VI_PAGE_STRIDE;
			const bool bCanEdit = vomModel.CanEdit( _sPage );
			const auto & prPage = vRects[_sPage];
			if ( prPage.bPresets ) { dDlg.SetItems( iBase + LSN_VI_PRESET, vomModel.RegionNames( _sPage ), vomModel.RegionIndex( _sPage ) ); }
			dDlg.SetEnabled( iBase + LSN_VI_DEFAULTS, bCanEdit );
			dDlg.SetEnabled( iBase + LSN_VI_CONV_DEFAULTS, bCanEdit && CVideoOptionsFields::GpuAvailable() );
			for ( const auto & grGroup : prPage.vGroups ) {
				for ( const auto & rrRow : grGroup.vRows ) {
					const int iField = iBase + LSN_VI_FIELD + int( rrRow.vfField ) * LSN_VI_FIELD_STRIDE;
					const bool bEnabled = vomModel.Editable( _sPage, rrRow.vfField );
					if ( rrRow.vfCompanion != CVideoOptionsFields::LSN_VF_TOTAL ) {
						const int iCompanion = iBase + LSN_VI_FIELD + int( rrRow.vfCompanion ) * LSN_VI_FIELD_STRIDE;
						const bool bCompanion = vomModel.Editable( _sPage, rrRow.vfCompanion );
						if ( dDlg.Focus() != iCompanion ) { dDlg.SetText( iCompanion, vomModel.Text( _sPage, rrRow.vfCompanion ) ); }
						dDlg.SetText( iCompanion + 1, vomModel.ResultText( _sPage, rrRow.vfCompanion ) );
						dDlg.SetEnabled( iCompanion, bCompanion );
						dDlg.SetEnabled( iCompanion + 1, bCompanion );
					}
					switch ( CVideoOptionsFields::Info( rrRow.vfField ).vftType ) {
						case CVideoOptionsFields::LSN_VFT_COMBO : {
							dDlg.SetItems( iField, vomModel.Choices( _sPage, rrRow.vfField ), vomModel.ChoiceIndex( _sPage, rrRow.vfField ) );
							dDlg.SetText( iField + 1, vomModel.Label( _sPage, rrRow.vfField ) );
							break;
						}
						case CVideoOptionsFields::LSN_VFT_CHECK : {
							dDlg.SetText( iField, vomModel.Label( _sPage, rrRow.vfField ) );
							dDlg.SetChecked( iField, vomModel.Checked( _sPage, rrRow.vfField ) );
							break;
						}
						case CVideoOptionsFields::LSN_VFT_DISPLAY : {
							if ( auto * pcDisplay = dDlg.Find( iField ) ) {
								pcDisplay->vRowColors = vomModel.PaletteColors( _sPage );
								pcDisplay->bChecked = vomModel.ShowIndices( _sPage );
								dDlg.Dirty();
							}
							break;
						}
						default : {
							dDlg.SetText( iField + 1, vomModel.Label( _sPage, rrRow.vfField ) );
							if ( dDlg.Focus() != iField ) { dDlg.SetText( iField, vomModel.Text( _sPage, rrRow.vfField ) ); }
						}
					}
					dDlg.SetEnabled( iField, bEnabled );
					dDlg.SetEnabled( iField + 1, bEnabled );
					dDlg.SetEnabled( iField + 2, bEnabled );
				}
			}
		};
		bool bOk = false;
		int iLastFocus = 0;
		dDlg.fAppIdle = _cContext.fAppIdle;
		dDlg.fOther = _cContext.fOther;
		dDlg.fClose = [&]() { dDlg.End( 0 ); };
		dDlg.fIdle = [&]() {
			if ( dDlg.Focus() != iLastFocus ) {
				iLastFocus = dDlg.Focus();
				aRefreshPage( aCurPage() );
			}
		};
		dDlg.fCommand = [&]( int _iId, CLinuxDialog::LSN_EVENT _eEvent ) {
			if ( _iId == LSN_VI_OK ) {
				bOk = true;
				dDlg.End( 1 );
				return;
			}
			if ( _iId == LSN_VI_CANCEL ) {
				dDlg.End( 0 );
				return;
			}
			if ( _iId == LSN_VI_TABS || _iId == LSN_VI_SUB_GLOBAL || _iId == LSN_VI_SUB_PER_GAME ) {
				auto * pcTabs = dDlg.Find( LSN_VI_TABS );
				if ( _iId == LSN_VI_TABS && _eEvent == CLinuxDialog::LSN_E_CHECK && pcTabs ) {
					vomModel.SetPerGame( pcTabs->bTabChecked );
					pcTabs->iSel = pcTabs->bTabChecked ? 2 : 1;
				}
				aRefreshPage( aCurPage() );
				return;
			}
			if ( _iId < LSN_VI_PAGE_BASE ) { return; }
			const size_t sPage = size_t( (_iId - LSN_VI_PAGE_BASE) / LSN_VI_PAGE_STRIDE );
			const int iLocal = (_iId - LSN_VI_PAGE_BASE) % LSN_VI_PAGE_STRIDE;
			auto * pcCtrl = dDlg.Find( _iId );
			if ( !pcCtrl || sPage >= vomModel.PageCount() ) { return; }
			if ( iLocal == LSN_VI_PRESET ) { vomModel.SetRegion( sPage, pcCtrl->iSel ); }
			else if ( iLocal == LSN_VI_DEFAULTS ) { vomModel.RestoreDefaults( sPage ); }
			else if ( iLocal == LSN_VI_CONV_DEFAULTS ) { vomModel.RestoreConvolutionDefaults( sPage ); }
			else if ( iLocal >= LSN_VI_FIELD && (iLocal - LSN_VI_FIELD) % LSN_VI_FIELD_STRIDE == 0 ) {
				const auto vfField = CVideoOptionsFields::LSN_VIDEO_FIELD( (iLocal - LSN_VI_FIELD) / LSN_VI_FIELD_STRIDE );
				switch ( CVideoOptionsFields::Info( vfField ).vftType ) {
					case CVideoOptionsFields::LSN_VFT_COMBO : {
						if ( vomModel.SetChoice( sPage, vfField, pcCtrl->iSel ) == CVideoOptionsModel::LSN_CR_FROM_FILE && _cContext.fOpenFile ) {
							const std::string sFile = _cContext.fOpenFile( CPortableStrings::m_pcVideoOptions, CPortableStrings::m_pcVoPalTypes, "*.pal *.PAL *.fpal *.FPAL", vomModel.PaletteFolder( sPage ) );
							if ( sFile.size() ) { vomModel.SetPaletteFile( sPage, sFile ); }
						}
						break;
					}
					case CVideoOptionsFields::LSN_VFT_CHECK : {
						vomModel.SetChecked( sPage, vfField, pcCtrl->bChecked );
						break;
					}
					case CVideoOptionsFields::LSN_VFT_FLOAT : {}	LSN_FALLTHROUGH
					case CVideoOptionsFields::LSN_VFT_INT : {}		LSN_FALLTHROUGH
					case CVideoOptionsFields::LSN_VFT_TEXT : {
						if ( _eEvent == CLinuxDialog::LSN_E_CHANGE ) { vomModel.SetText( sPage, vfField, pcCtrl->sText ); }
						break;
					}
					default : {}
				}
			}
			aRefreshPage( sPage );
		};
		for ( size_t P = 0; P < vomModel.PageCount(); ++P ) { aRefreshPage( P ); }
		dDlg.Create( _cContext.wParent, CPortableStrings::m_pcVideoOptions, iW, iButtonsY + iCtrl + iM );
		dDlg.Run();
		if ( !bOk ) { vomModel.Cancel(); }
		return bOk;
	}


	namespace {

		/** The IDs of the controls of the Video Recording Settings dialog. */
		enum LSN_VIDEO_RECORDING_IDS : int {
			LSN_RS_TEXT											= 1,	/**< The edits (+ CVideoRecordingModel::LSN_TEXTS). */
			LSN_RS_COMBO										= 20,	/**< The combo boxes (+ CVideoRecordingModel::LSN_COMBOS). */
			LSN_RS_CHECK										= 40,	/**< The check boxes (+ CVideoRecordingModel::LSN_CHECKS). */
			LSN_RS_SLIDER										= 60,	/**< The sliders (+ CVideoRecordingModel::LSN_SLIDERS). */
			LSN_RS_HINT											= 80,	/**< The hints (+ CVideoRecordingModel::LSN_HINTS). */
			LSN_RS_FOLDER_BROWSE								= 100,	/**< The folder Browse button. */
			LSN_RS_FFMPEG_BROWSE,										/**< The FFmpeg Browse button. */
			LSN_RS_OK,													/**< The OK button. */
			LSN_RS_DEFAULTS,											/**< The Restore Defaults button. */
			LSN_RS_CANCEL,												/**< The Cancel button. */
		};

	}

	/**
	 * Shows the Video Recording Settings dialog.
	 *
	 * \param _cContext The application context.
	 * \param _veoOptions The video-recording options to edit.
	 * \param _rConsoleRate The frame rate of the current console.
	 * \param _sDefaultFolder The UTF-8 default movie folder.
	 * \return Returns true if OK was pressed (and _veoOptions was updated).
	 */
	bool CLinuxInputDialogs::ShowVideoRecording( const LSN_CONTEXT &_cContext, LSN_VIDEO_EXPORT_OPTIONS &_veoOptions, CVideoExporter::LSN_RATE _rConsoleRate,
		const std::string &_sDefaultFolder ) {
		using VRM = CVideoRecordingModel;
		CLinuxDialog dDlg( _cContext.pdDisplay, (*_cContext.pfFont) );
		VRM vrmModel;
		vrmModel.Init( _veoOptions, _rConsoleRate, _sDefaultFolder );
		const auto vrwLayout = CPortableVideoRecordingLayout::VideoRecordingWindow();
		bool bOk = false;

		auto aLabel = [&]( const LSN_UI_RECT &_rRect, const char * _pcText ) { dDlg.Add( CLinuxDialog::LSN_T_LABEL, 0, _rRect, _pcText ); };
		auto aEdit = [&]( VRM::LSN_TEXTS _tField, const LSN_UI_RECT &_rRect ) {
			auto & cEdit = dDlg.Add( CLinuxDialog::LSN_T_EDIT, LSN_RS_TEXT + int( _tField ), _rRect, "" );
			cEdit.sMaxLen = 4096;
		};
		auto aCombo = [&]( VRM::LSN_COMBOS _cCombo, const LSN_UI_RECT &_rRect ) { dDlg.Add( CLinuxDialog::LSN_T_COMBO, LSN_RS_COMBO + int( _cCombo ), _rRect, "" ); };
		auto aCheck = [&]( VRM::LSN_CHECKS _kCheck, const LSN_UI_RECT &_rRect, const char * _pcText ) { dDlg.Add( CLinuxDialog::LSN_T_CHECK, LSN_RS_CHECK + int( _kCheck ), _rRect, _pcText ); };
		auto aSlider = [&]( VRM::LSN_SLIDERS _sSlider, VRM::LSN_HINTS _hHint, VRM::LSN_TEXTS _tField, const CPortableVideoRecordingLayout::LSN_ROW_SLIDER &_rsRow, const char * _pcLabel ) {
			aLabel( _rsRow.rLabel, _pcLabel );
			dDlg.Add( CLinuxDialog::LSN_T_LABEL, LSN_RS_HINT + int( _hHint ), _rsRow.rHint, "" );
			dDlg.Add( CLinuxDialog::LSN_T_TRACK, LSN_RS_SLIDER + int( _sSlider ), _rsRow.rSlider, "" );
			aEdit( _tField, _rsRow.rEdit );
		};

		// == Output.
		dDlg.Add( CLinuxDialog::LSN_T_GROUP, 0, vrwLayout.rOutputGroup, CPortableStrings::m_pcVrOutput );
		aLabel( vrwLayout.rFolderLabel, CPortableStrings::m_pcVrFolder );
		aEdit( VRM::LSN_T_FOLDER, vrwLayout.rFolder );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_RS_FOLDER_BROWSE, vrwLayout.rFolderBrowse, CPortableStrings::m_pcVrBrowse );
		aLabel( vrwLayout.rFfmpegLabel, CPortableStrings::m_pcVrFfmpeg );
		aEdit( VRM::LSN_T_FFMPEG, vrwLayout.rFfmpeg );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_RS_FFMPEG_BROWSE, vrwLayout.rFfmpegBrowse, CPortableStrings::m_pcVrBrowse );

		// == Video.
		dDlg.Add( CLinuxDialog::LSN_T_GROUP, 0, vrwLayout.rVideoGroup, CPortableStrings::m_pcVrVideo );
		aLabel( vrwLayout.rFormatLabel, CPortableStrings::m_pcVrFormat );
		aCombo( VRM::LSN_C_FORMAT, vrwLayout.rFormat );
		aLabel( vrwLayout.rPresetLabel, CPortableStrings::m_pcVrPreset );
		aCombo( VRM::LSN_C_PRESET, vrwLayout.rPreset );
		aSlider( VRM::LSN_S_QUALITY, VRM::LSN_H_QUALITY, VRM::LSN_T_QUALITY, vrwLayout.rsQuality, CPortableStrings::m_pcVrQualityLabel );
		aCheck( VRM::LSN_K_LOSSLESS, vrwLayout.rsQuality.rCheck, CPortableStrings::m_pcVrLossless );
		aSlider( VRM::LSN_S_ALT_QUALITY, VRM::LSN_H_ALT_QUALITY, VRM::LSN_T_ALT_QUALITY, vrwLayout.rsAltQuality, CPortableStrings::m_pcVrAltQualityLabel );
		aCheck( VRM::LSN_K_USE_ALT, vrwLayout.rsAltQuality.rCheck, CPortableStrings::m_pcVrUse );
		aLabel( vrwLayout.rPixelLabel, CPortableStrings::m_pcVrPixelFormat );
		aCombo( VRM::LSN_C_PIXEL_FORMAT, vrwLayout.rPixel );
		aLabel( vrwLayout.rFpsLabel, CPortableStrings::m_pcVrFrameRate );
		aEdit( VRM::LSN_T_FPS, vrwLayout.rFps );
		aCheck( VRM::LSN_K_MATCH_CONSOLE, vrwLayout.rMatchConsole, CPortableStrings::m_pcVrMatchConsole );
		aCheck( VRM::LSN_K_BLEND, vrwLayout.rBlend, CPortableStrings::m_pcVrBlendFrames );

		// == Audio.
		dDlg.Add( CLinuxDialog::LSN_T_GROUP, 0, vrwLayout.rAudioGroup, CPortableStrings::m_pcVrAudio );
		aLabel( vrwLayout.rCodecLabel, CPortableStrings::m_pcVrCodec );
		aCombo( VRM::LSN_C_CODEC, vrwLayout.rCodec );
		aSlider( VRM::LSN_S_BITRATE, VRM::LSN_H_BITRATE, VRM::LSN_T_BITRATE, vrwLayout.rsBitrate, CPortableStrings::m_pcVrBitrate );

		// == Conditions.
		dDlg.Add( CLinuxDialog::LSN_T_GROUP, 0, vrwLayout.rCondGroup, CPortableStrings::m_pcVrConditions );
		aLabel( vrwLayout.rStartLabel, CPortableStrings::m_pcVrStartCondition );
		aCombo( VRM::LSN_C_START_COND, vrwLayout.rStartCond );
		aEdit( VRM::LSN_T_START, vrwLayout.rStart );
		aLabel( vrwLayout.rEndLabel, CPortableStrings::m_pcVrEndCondition );
		aCombo( VRM::LSN_C_END_COND, vrwLayout.rEndCond );
		aEdit( VRM::LSN_T_END, vrwLayout.rEnd );

		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_RS_OK, vrwLayout.rOk, CPortableStrings::m_pcOk );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_RS_DEFAULTS, vrwLayout.rDefaults, CPortableStrings::m_pcVrDefaults );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_RS_CANCEL, vrwLayout.rCancel, CPortableStrings::m_pcCancel );
		dDlg.iDefault = LSN_RS_OK;
		dDlg.iCancel = LSN_RS_CANCEL;

		/**
		 * Updates the controls from the model.  The edit being typed in keeps its text.
		 *
		 * \param _iTyping The ID of the edit being typed in, or 0.
		 */
		auto aRefresh = [&]( int _iTyping ) {
			for ( int I = 0; I < int( VRM::LSN_T_TOTAL ); ++I ) {
				if ( LSN_RS_TEXT + I != _iTyping ) { dDlg.SetText( LSN_RS_TEXT + I, vrmModel.Text( VRM::LSN_TEXTS( I ) ) ); }
				if ( auto * pcEdit = dDlg.Find( LSN_RS_TEXT + I ) ) { pcEdit->sCue = vrmModel.Cue( VRM::LSN_TEXTS( I ) ); }
			}
			for ( int I = 0; I < int( VRM::LSN_C_TOTAL ); ++I ) {
				dDlg.SetItems( LSN_RS_COMBO + I, vrmModel.ComboItems( VRM::LSN_COMBOS( I ) ), vrmModel.ComboSel( VRM::LSN_COMBOS( I ) ) );
			}
			for ( int I = 0; I < int( VRM::LSN_K_TOTAL ); ++I ) { dDlg.SetChecked( LSN_RS_CHECK + I, vrmModel.Check( VRM::LSN_CHECKS( I ) ) ); }
			for ( int I = 0; I < int( VRM::LSN_S_TOTAL ); ++I ) {
				if ( auto * pcSlider = dDlg.Find( LSN_RS_SLIDER + I ) ) {
					pcSlider->iMax = std::max( vrmModel.SliderMax( VRM::LSN_SLIDERS( I ) ), 1 );
					pcSlider->iSel = vrmModel.SliderPos( VRM::LSN_SLIDERS( I ) );
				}
			}
			for ( int I = 0; I < int( VRM::LSN_H_TOTAL ); ++I ) { dDlg.SetText( LSN_RS_HINT + I, vrmModel.Hint( VRM::LSN_HINTS( I ) ) ); }
			const struct {
				VRM::LSN_ENABLES								eEnable;
				std::vector<int>								vIds;
			} eEnables[] = {
				{ VRM::LSN_E_PRESET, { LSN_RS_COMBO + int( VRM::LSN_C_PRESET ) } },
				{ VRM::LSN_E_LOSSLESS, { LSN_RS_CHECK + int( VRM::LSN_K_LOSSLESS ) } },
				{ VRM::LSN_E_QUALITY, { LSN_RS_SLIDER + int( VRM::LSN_S_QUALITY ), LSN_RS_TEXT + int( VRM::LSN_T_QUALITY ) } },
				{ VRM::LSN_E_USE_ALT, { LSN_RS_CHECK + int( VRM::LSN_K_USE_ALT ) } },
				{ VRM::LSN_E_ALT_QUALITY, { LSN_RS_SLIDER + int( VRM::LSN_S_ALT_QUALITY ), LSN_RS_TEXT + int( VRM::LSN_T_ALT_QUALITY ) } },
				{ VRM::LSN_E_FPS, { LSN_RS_TEXT + int( VRM::LSN_T_FPS ) } },
				{ VRM::LSN_E_BLEND, { LSN_RS_CHECK + int( VRM::LSN_K_BLEND ) } },
				{ VRM::LSN_E_BITRATE, { LSN_RS_SLIDER + int( VRM::LSN_S_BITRATE ), LSN_RS_TEXT + int( VRM::LSN_T_BITRATE ) } },
				{ VRM::LSN_E_START, { LSN_RS_TEXT + int( VRM::LSN_T_START ) } },
				{ VRM::LSN_E_END, { LSN_RS_TEXT + int( VRM::LSN_T_END ) } },
			};
			for ( const auto & eThis : eEnables ) {
				const bool bEnabled = vrmModel.Enabled( eThis.eEnable );
				for ( int iId : eThis.vIds ) { dDlg.SetEnabled( iId, bEnabled ); }
			}
			dDlg.Dirty();
		};
		auto aError = [&]( const VRM::LSN_ERROR &_eError ) {
			CLinuxDialog::MessageBox( _cContext.pdDisplay, dDlg.Wnd(), (*_cContext.pfFont), CPortableStrings::m_pcError, NoCr( _eError.sMessage ), { CPortableStrings::m_pcOk },
				_cContext.fAppIdle, _cContext.fOther );
			if ( _eError.tField < VRM::LSN_T_TOTAL ) { dDlg.SetFocus( LSN_RS_TEXT + int( _eError.tField ), true ); }
		};

		dDlg.fAppIdle = _cContext.fAppIdle;
		dDlg.fOther = _cContext.fOther;
		dDlg.fClose = [&]() { dDlg.End( 0 ); };
		dDlg.fCommand = [&]( int _iId, CLinuxDialog::LSN_EVENT _eEvent ) {
			auto * pcCtrl = dDlg.Find( _iId );
			if ( _iId >= LSN_RS_TEXT && _iId < LSN_RS_TEXT + int( VRM::LSN_T_TOTAL ) ) {
				if ( _eEvent == CLinuxDialog::LSN_E_CHANGE && pcCtrl ) {
					vrmModel.SetText( VRM::LSN_TEXTS( _iId - LSN_RS_TEXT ), pcCtrl->sText );
					aRefresh( _iId );
				}
				return;
			}
			if ( _iId >= LSN_RS_COMBO && _iId < LSN_RS_COMBO + int( VRM::LSN_C_TOTAL ) ) {
				if ( pcCtrl ) {
					VRM::LSN_ERROR eError;
					if ( !vrmModel.SetComboSel( VRM::LSN_COMBOS( _iId - LSN_RS_COMBO ), pcCtrl->iSel, eError ) && eError.sMessage.size() ) {
						aRefresh( 0 );
						aError( eError );
						return;
					}
				}
				aRefresh( 0 );
				return;
			}
			if ( _iId >= LSN_RS_CHECK && _iId < LSN_RS_CHECK + int( VRM::LSN_K_TOTAL ) ) {
				if ( pcCtrl ) { vrmModel.SetCheck( VRM::LSN_CHECKS( _iId - LSN_RS_CHECK ), pcCtrl->bChecked ); }
				aRefresh( 0 );
				return;
			}
			if ( _iId >= LSN_RS_SLIDER && _iId < LSN_RS_SLIDER + int( VRM::LSN_S_TOTAL ) ) {
				if ( pcCtrl ) { vrmModel.SetSliderPos( VRM::LSN_SLIDERS( _iId - LSN_RS_SLIDER ), pcCtrl->iSel ); }
				aRefresh( 0 );
				return;
			}
			switch ( _iId ) {
				case LSN_RS_FOLDER_BROWSE : {
					if ( !_cContext.fPickFolder ) { break; }
					const std::string & sCur = vrmModel.Text( VRM::LSN_T_FOLDER );
					const std::string sFolder = _cContext.fPickFolder( CPortableStrings::m_pcVrBrowseFolder, sCur.size() ? sCur : vrmModel.DefaultFolder() );
					if ( sFolder.size() ) {
						vrmModel.SetText( VRM::LSN_T_FOLDER, sFolder );
						aRefresh( 0 );
					}
					break;
				}
				case LSN_RS_FFMPEG_BROWSE : {
					if ( !_cContext.fOpenFile ) { break; }
					const std::string sFile = _cContext.fOpenFile( CPortableStrings::m_pcVrSelectFfmpeg, "FFmpeg", "ffmpeg*", vrmModel.FfmpegFolder() );
					if ( sFile.size() ) {
						vrmModel.SetText( VRM::LSN_T_FFMPEG, sFile );
						aRefresh( 0 );
					}
					break;
				}
				case LSN_RS_DEFAULTS : {
					vrmModel.Defaults();
					aRefresh( 0 );
					break;
				}
				case LSN_RS_OK : {
					VRM::LSN_ERROR eError;
					if ( !vrmModel.Save( _veoOptions, eError ) ) {
						aError( eError );
						break;
					}
					bOk = true;
					dDlg.End( 1 );
					break;
				}
				case LSN_RS_CANCEL : {
					dDlg.End( 0 );
					break;
				}
				default : {}
			}
		};
		aRefresh( 0 );
		dDlg.Create( _cContext.wParent, CPortableStrings::m_pcVrTitle, vrwLayout.iW, vrwLayout.iH );
		dDlg.Run();
		return bOk;
	}


	namespace {

		/** The IDs of the controls of the Play Input Movie dialog. */
		enum LSN_INPUT_MOVIE_IDS : int {
			LSN_PIM_FILE											= 1,	/**< The file edit. */
			LSN_PIM_BROWSE,												/**< The Browse button. */
			LSN_PIM_INFO,												/**< The description of the movie. */
			LSN_PIM_START,												/**< The Start combo box. */
			LSN_PIM_RAM_LABEL,											/**< The RAM label. */
			LSN_PIM_RAM,													/**< The RAM combo box. */
			LSN_PIM_PATTERN_LABEL,										/**< The Pattern label. */
			LSN_PIM_PATTERN,												/**< The Pattern edit. */
			LSN_PIM_OFFSET,												/**< The Input Offset edit. */
			LSN_PIM_RECORD,												/**< The Record check box. */
			LSN_PIM_FIND,												/**< The TASVideos button. */
			LSN_PIM_PLAY,												/**< The Play button. */
			LSN_PIM_CANCEL,												/**< The Cancel button. */
		};

		/**
		 * Converts a RAM pattern to text (hexadecimal bytes separated by spaces).
		 *
		 * \param _vPattern The pattern.
		 * \return Returns the text.
		 */
		std::string												PatternText( const std::vector<uint8_t> &_vPattern ) {
			std::string sRet;
			char szBuffer[8];
			for ( size_t I = 0; I < _vPattern.size(); ++I ) {
				std::snprintf( szBuffer, sizeof( szBuffer ), I ? " %02X" : "%02X", _vPattern[I] );
				sRet += szBuffer;
			}
			return sRet;
		}

		/**
		 * Removes the white space (and any surrounding quotes) from the ends of text.
		 *
		 * \param _sText The text.
		 * \return Returns the trimmed text.
		 */
		std::string												Trim( const std::string &_sText ) {
			size_t sStart = 0, sEnd = _sText.size();
			while ( sStart < sEnd && std::isspace( uint8_t( _sText[sStart] ) ) ) { ++sStart; }
			while ( sEnd > sStart && std::isspace( uint8_t( _sText[sEnd - 1] ) ) ) { --sEnd; }
			if ( sEnd - sStart >= 2 && _sText[sStart] == '"' && _sText[sEnd - 1] == '"' ) { ++sStart; --sEnd; }
			return _sText.substr( sStart, sEnd - sStart );
		}

	}

	/**
	 * Gets the message for a movie that failed to load.
	 *
	 * \param _eError The error.
	 * \return Returns the UTF-8 message.
	 */
	const char * CLinuxInputDialogs::InputMovieError( CInputMovie::LSN_ERRORS _eError ) {
		switch ( _eError ) {
			case CInputMovie::LSN_E_OPEN : { return CPortableStrings::m_pcImEOpen; }
			case CInputMovie::LSN_E_UNKNOWN_FORMAT : { return CPortableStrings::m_pcImEUnknownFormat; }
			case CInputMovie::LSN_E_BAD_FILE : { return CPortableStrings::m_pcImEBadFile; }
			case CInputMovie::LSN_E_NO_FRAMES : { return CPortableStrings::m_pcImENoFrames; }
			case CInputMovie::LSN_E_SAVESTATE : { return CPortableStrings::m_pcImESavestate; }
			case CInputMovie::LSN_E_BINARY : { return CPortableStrings::m_pcImEBinary; }
			case CInputMovie::LSN_E_CONSOLE : { return CPortableStrings::m_pcImEConsole; }
			case CInputMovie::LSN_E_DEVICE : { return CPortableStrings::m_pcImEDevice; }
			case CInputMovie::LSN_E_FDS : { return CPortableStrings::m_pcImEFds; }
			case CInputMovie::LSN_E_FCM_VERSION : { return CPortableStrings::m_pcImEFcmVersion; }
			default : { return ""; }
		}
	}

	/**
	 * Shows the Play Input Movie dialog:  chooses an input-playback file (FCEUX .fm2, FCE Ultra .fcm, BizHawk .bk2, or Mesen .mmo), shows what it is, and
	 *	sets how it is played.
	 *
	 * \param _cContext The application context.
	 * \param _imoOptions The playback options to edit.  They are changed only if Play is pressed.
	 * \param _sPath The UTF-8 path of the movie.  It is changed only if Play is pressed.
	 * \param _sFolder The UTF-8 folder in which Browse starts.  It is changed whenever a movie is chosen.
	 * \param _imMovie Receives the loaded movie if Play is pressed.
	 * \return Returns true if Play was pressed.
	 */
	bool CLinuxInputDialogs::ShowPlayInputMovie( const LSN_CONTEXT &_cContext, LSN_INPUT_MOVIE_OPTIONS &_imoOptions, std::string &_sPath, std::string &_sFolder, CInputMovie &_imMovie ) {
		constexpr int iM = CPortableInputLayouts::LSN_M;
		constexpr int iTitle = CPortableInputLayouts::LSN_TITLE;
		constexpr int iCtrl = CPortableInputLayouts::LSN_CTRL;
		constexpr int iRow = CPortableInputLayouts::LSN_ROW;
		constexpr int iLabelH = CPortableInputLayouts::LSN_LABEL;
		constexpr int iW = 640;
		constexpr int iLabelW = 150;
		constexpr int iButtonW = 110;
		constexpr int iInfoH = iLabelH * 8 + iM;
		const int iGroupX = iM;
		const int iGroupW = iW - iM * 2;
		const int iLabelX = iGroupX + iM;
		const int iCtrlX = iLabelX + iLabelW;
		const int iCtrlW = iGroupX + iGroupW - iM - iCtrlX;
		const CInputMovie::LSN_RAM_PATTERN rpPatterns[] = { CInputMovie::LSN_RP_FCEUX, CInputMovie::LSN_RP_FCEUX_INVERTED, CInputMovie::LSN_RP_ZEROS,
			CInputMovie::LSN_RP_ONES, CInputMovie::LSN_RP_RANDOM, CInputMovie::LSN_RP_CUSTOM, CInputMovie::LSN_RP_EMULATOR };
		const std::vector<std::string> vRamItems = { CPortableStrings::m_pcImRamFceux, CPortableStrings::m_pcImRamFceuxInverted, CPortableStrings::m_pcImRamZeros,
			CPortableStrings::m_pcImRamOnes, CPortableStrings::m_pcImRamRandom, CPortableStrings::m_pcImRamCustom, CPortableStrings::m_pcImRamEmulator };
		auto aRamIndex = [&]( CInputMovie::LSN_RAM_PATTERN _rpPattern ) {
			for ( size_t I = 0; I < std::size( rpPatterns ); ++I ) {
				if ( rpPatterns[I] == _rpPattern ) { return int( I ); }
			}
			return 0;
		};

		CLinuxDialog dDlg( _cContext.pdDisplay, (*_cContext.pfFont) );
		CInputMovie imMovie;
		std::string sLoaded;
		CInputMovie::LSN_ERRORS eLoadError = CInputMovie::LSN_E_NO_FRAMES;
		bool bOk = false;

		int iY = iM;
		const int iMovieH = iTitle + iRow + iInfoH + iM;
		dDlg.Add( CLinuxDialog::LSN_T_GROUP, 0, { iGroupX, iY, iGroupW, iMovieH }, CPortableStrings::m_pcImMovie );
		iY += iTitle;
		dDlg.Add( CLinuxDialog::LSN_T_LABEL, 0, { iLabelX, iY + (iCtrl - iLabelH) / 2, iLabelW, iLabelH }, CPortableStrings::m_pcImFile );
		auto & cFile = dDlg.Add( CLinuxDialog::LSN_T_EDIT, LSN_PIM_FILE, { iCtrlX, iY, iCtrlW - iButtonW - iM, iCtrl }, _sPath );
		cFile.sMaxLen = 4096;
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_PIM_BROWSE, { iCtrlX + iCtrlW - iButtonW, iY, iButtonW, iCtrl }, CPortableStrings::m_pcImBrowse );
		iY += iRow;
		auto & cInfo = dDlg.Add( CLinuxDialog::LSN_T_EDIT, LSN_PIM_INFO, { iLabelX, iY, iGroupW - iM * 2, iInfoH }, CPortableStrings::m_pcImInfoNone );
		cInfo.bMultiLine = true;
		cInfo.bReadOnly = true;
		cInfo.sMaxLen = 8192;
		iY = iM + iMovieH + iM;

		const int iPlaybackH = iTitle + iRow * 5 + iM;
		dDlg.Add( CLinuxDialog::LSN_T_GROUP, 0, { iGroupX, iY, iGroupW, iPlaybackH }, CPortableStrings::m_pcImPlayback );
		iY += iTitle;
		dDlg.Add( CLinuxDialog::LSN_T_LABEL, 0, { iLabelX, iY + (iCtrl - iLabelH) / 2, iLabelW, iLabelH }, CPortableStrings::m_pcImStart );
		dDlg.Add( CLinuxDialog::LSN_T_COMBO, LSN_PIM_START, { iCtrlX, iY, iCtrlW, iCtrl }, "" );
		iY += iRow;
		dDlg.Add( CLinuxDialog::LSN_T_LABEL, LSN_PIM_RAM_LABEL, { iLabelX, iY + (iCtrl - iLabelH) / 2, iLabelW, iLabelH }, CPortableStrings::m_pcImRam );
		dDlg.Add( CLinuxDialog::LSN_T_COMBO, LSN_PIM_RAM, { iCtrlX, iY, iCtrlW, iCtrl }, "" );
		iY += iRow;
		dDlg.Add( CLinuxDialog::LSN_T_LABEL, LSN_PIM_PATTERN_LABEL, { iLabelX, iY + (iCtrl - iLabelH) / 2, iLabelW, iLabelH }, CPortableStrings::m_pcImPattern );
		auto & cPattern = dDlg.Add( CLinuxDialog::LSN_T_EDIT, LSN_PIM_PATTERN, { iCtrlX, iY, iCtrlW, iCtrl }, PatternText( _imoOptions.vCustomPattern ) );
		cPattern.sCue = CPortableStrings::m_pcImPatternCue;
		cPattern.sMaxLen = 8192;
		iY += iRow;
		dDlg.Add( CLinuxDialog::LSN_T_LABEL, 0, { iLabelX, iY + (iCtrl - iLabelH) / 2, iLabelW, iLabelH }, CPortableStrings::m_pcImOffset );
		auto & cOffset = dDlg.Add( CLinuxDialog::LSN_T_EDIT, LSN_PIM_OFFSET, { iCtrlX, iY, iCtrlW, iCtrl }, _imoOptions.i32FrameOffset ? std::to_string( _imoOptions.i32FrameOffset ) : std::string() );
		cOffset.sCue = CPortableStrings::m_pcImOffsetCue;
		iY += iRow;
		auto & cRecord = dDlg.Add( CLinuxDialog::LSN_T_CHECK, LSN_PIM_RECORD, { iLabelX, iY, iGroupW - iM * 2, iCtrl }, CPortableStrings::m_pcImRecord );
		cRecord.bChecked = _imoOptions.bRecordVideo;
		iY = iY + iRow + iM;

		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_PIM_FIND, { iM, iY, iButtonW, iCtrl }, CPortableStrings::m_pcImFindMovies );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_PIM_PLAY, { iW - (iButtonW + iM) * 2, iY, iButtonW, iCtrl }, CPortableStrings::m_pcImPlay );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_PIM_CANCEL, { iW - (iButtonW + iM), iY, iButtonW, iCtrl }, CPortableStrings::m_pcCancel );
		dDlg.iDefault = LSN_PIM_PLAY;
		dDlg.iCancel = LSN_PIM_CANCEL;
		const int iH = iY + iCtrl + iM;

		dDlg.SetItems( LSN_PIM_START, { CPortableStrings::m_pcImFromPowerOn, CPortableStrings::m_pcImFromCurrent }, _imoOptions.bFromPowerOn ? 0 : 1 );
		dDlg.SetItems( LSN_PIM_RAM, vRamItems, aRamIndex( _imoOptions.rpRamPattern ) );

		auto aUpdate = [&]() {
			auto * pcStart = dDlg.Find( LSN_PIM_START );
			auto * pcRam = dDlg.Find( LSN_PIM_RAM );
			const bool bPowerOn = !pcStart || pcStart->iSel != 1;
			const bool bCustom = bPowerOn && pcRam && pcRam->iSel >= 0 && size_t( pcRam->iSel ) < std::size( rpPatterns ) && rpPatterns[pcRam->iSel] == CInputMovie::LSN_RP_CUSTOM;
			dDlg.SetEnabled( LSN_PIM_RAM_LABEL, bPowerOn );
			dDlg.SetEnabled( LSN_PIM_RAM, bPowerOn );
			dDlg.SetEnabled( LSN_PIM_PATTERN_LABEL, bCustom );
			dDlg.SetEnabled( LSN_PIM_PATTERN, bCustom );
			dDlg.Dirty();
		};
		const int iInfoTextW = iGroupW - iM * 2 - 12;
		auto aSetInfo = [&]( const std::string &_sText ) {
			std::string sWrapped;
			for ( const auto & sLine : Wrap( (*_cContext.pfFont), _sText, iInfoTextW ) ) {
				if ( sWrapped.size() ) { sWrapped += '\n'; }
				sWrapped += sLine;
			}
			dDlg.SetText( LSN_PIM_INFO, sWrapped );
		};
		auto aLoad = [&]( const std::string &_sFile, bool _bApplyDefaults ) {
			sLoaded = _sFile;
			std::filesystem::path pPath( std::u8string( _sFile.begin(), _sFile.end() ) );
			eLoadError = imMovie.LoadFromFile( pPath.u16string() );
			if ( eLoadError != CInputMovie::LSN_E_NONE ) {
				aSetInfo( InputMovieError( eLoadError ) );
				return;
			}
			aSetInfo( imMovie.InfoText() );
			if ( _bApplyDefaults ) {
				if ( auto * pcRam = dDlg.Find( LSN_PIM_RAM ) ) { pcRam->iSel = aRamIndex( imMovie.RamPattern() ); }
				if ( imMovie.RamPattern() == CInputMovie::LSN_RP_CUSTOM ) { dDlg.SetText( LSN_PIM_PATTERN, PatternText( imMovie.CustomRamPattern() ) ); }
			}
		};
		auto aError = [&]( const char * _pcText, int _iFocus ) {
			CLinuxDialog::MessageBox( _cContext.pdDisplay, dDlg.Wnd(), (*_cContext.pfFont), CPortableStrings::m_pcImTitle, _pcText, { CPortableStrings::m_pcOk },
				_cContext.fAppIdle, _cContext.fOther );
			if ( _iFocus ) { dDlg.SetFocus( _iFocus, true ); }
		};
		if ( _sPath.size() ) { aLoad( _sPath, false ); }

		dDlg.fAppIdle = _cContext.fAppIdle;
		dDlg.fOther = _cContext.fOther;
		dDlg.fClose = [&]() { dDlg.End( 0 ); };
		dDlg.fCommand = [&]( int _iId, CLinuxDialog::LSN_EVENT /*_eEvent*/ ) {
			switch ( _iId ) {
				case LSN_PIM_BROWSE : {
					if ( !_cContext.fOpenFile ) { break; }
					std::string sFolder;
					if ( auto * pcFile = dDlg.Find( LSN_PIM_FILE ) ) {
						std::string sCur = Trim( pcFile->sText );
						if ( sCur.size() ) { sFolder = std::filesystem::path( sCur ).parent_path().string(); }
					}
					if ( sFolder.empty() ) { sFolder = _sFolder; }
					const std::string sFile = _cContext.fOpenFile( CPortableStrings::m_pcImTitle, CPortableStrings::m_pcImFileTypes,
						"*.fm2 *.FM2 *.fcm *.FCM *.bk2 *.BK2 *.mmo *.MMO", sFolder );
					if ( sFile.size() ) {
						_sFolder = std::filesystem::path( sFile ).parent_path().string();
						dDlg.SetText( LSN_PIM_FILE, sFile );
						aLoad( sFile, true );
					}
					break;
				}
				case LSN_PIM_FIND : {
					if ( std::system( "xdg-open https://tasvideos.org/Movies-NES >/dev/null 2>&1 &" ) != 0 ) {}
					break;
				}
				case LSN_PIM_PLAY : {
					auto * pcFile = dDlg.Find( LSN_PIM_FILE );
					const std::string sFile = pcFile ? Trim( pcFile->sText ) : std::string();
					if ( !sFile.size() ) {
						aError( CPortableStrings::m_pcImENoFile, LSN_PIM_FILE );
						break;
					}
					if ( sFile != sLoaded || eLoadError != CInputMovie::LSN_E_NONE ) { aLoad( sFile, false ); }
					if ( eLoadError != CInputMovie::LSN_E_NONE ) {
						aError( InputMovieError( eLoadError ), LSN_PIM_FILE );
						break;
					}
					LSN_INPUT_MOVIE_OPTIONS imoNew = _imoOptions;
					auto * pcStart = dDlg.Find( LSN_PIM_START );
					auto * pcRam = dDlg.Find( LSN_PIM_RAM );
					imoNew.bFromPowerOn = !pcStart || pcStart->iSel != 1;
					imoNew.rpRamPattern = (pcRam && pcRam->iSel >= 0 && size_t( pcRam->iSel ) < std::size( rpPatterns )) ? rpPatterns[pcRam->iSel] : CInputMovie::LSN_RP_FCEUX;
					std::vector<uint8_t> vPattern;
					auto * pcPattern = dDlg.Find( LSN_PIM_PATTERN );
					const bool bPatternOk = pcPattern && CInputMovie::ParseRamPattern( pcPattern->sText, vPattern );
					if ( imoNew.bFromPowerOn && imoNew.rpRamPattern == CInputMovie::LSN_RP_CUSTOM && !bPatternOk ) {
						aError( CPortableStrings::m_pcImEPattern, LSN_PIM_PATTERN );
						break;
					}
					if ( bPatternOk ) { imoNew.vCustomPattern = vPattern; }
					auto * pcOffset = dDlg.Find( LSN_PIM_OFFSET );
					const std::string sOffset = pcOffset ? Trim( pcOffset->sText ) : std::string();
					int32_t i32Offset = 0;
					if ( sOffset.size() ) {
						char * pcEnd = nullptr;
						const long lVal = std::strtol( sOffset.c_str(), &pcEnd, 10 );
						if ( !pcEnd || (*pcEnd) != '\0' || lVal < -600 || lVal > 600 ) {
							aError( CPortableStrings::m_pcImEOffset, LSN_PIM_OFFSET );
							break;
						}
						i32Offset = int32_t( lVal );
					}
					imoNew.i32FrameOffset = i32Offset;
					auto * pcRecord = dDlg.Find( LSN_PIM_RECORD );
					imoNew.bRecordVideo = pcRecord && pcRecord->bChecked;
					_imoOptions = std::move( imoNew );
					_sPath = sFile;
					_sFolder = std::filesystem::path( sFile ).parent_path().string();
					_imMovie = std::move( imMovie );
					bOk = true;
					dDlg.End( 1 );
					break;
				}
				case LSN_PIM_CANCEL : {
					dDlg.End( 0 );
					break;
				}
				default : {}
			}
			aUpdate();
		};
		aUpdate();
		dDlg.Create( _cContext.wParent, CPortableStrings::m_pcImTitle, iW, iH );
		dDlg.Run();
		return bOk;
	}

}

#endif
