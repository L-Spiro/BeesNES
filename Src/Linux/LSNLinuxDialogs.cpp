#ifdef __linux__

#include "../Portable/LSNPortableStrings.h"
#include "LSNLinuxDialogs.h"

#include <X11/Xatom.h>
#include <X11/keysym.h>

#include <algorithm>
#include <cstring>

namespace lsn {

	std::vector<CLinuxDialog *> CLinuxDialog::s_vOpen;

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

		inline bool											In( const CLinuxDialog::LSN_CONTROL &_cControl, int _iX, int _iY ) {
			return _iX >= _cControl.iX && _iX < _cControl.iX + _cControl.iW && _iY >= _cControl.iY && _iY < _cControl.iY + _cControl.iH;
		}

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

		size_t												PrevChar( const std::string &_sText, size_t _sPos ) {
			if ( !_sPos ) { return 0; }
			--_sPos;
			while ( _sPos && (static_cast<unsigned char>(_sText[_sPos]) & 0xC0) == 0x80 ) { --_sPos; }
			return _sPos;
		}

		size_t												NextChar( const std::string &_sText, size_t _sPos ) {
			if ( _sPos >= _sText.size() ) { return _sText.size(); }
			++_sPos;
			while ( _sPos < _sText.size() && (static_cast<unsigned char>(_sText[_sPos]) & 0xC0) == 0x80 ) { ++_sPos; }
			return _sPos;
		}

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
		auto aThis = std::find( s_vOpen.begin(), s_vOpen.end(), this );
		if ( aThis != s_vOpen.end() ) { s_vOpen.erase( aThis ); }
		if ( m_pBack ) { ::XFreePixmap( m_pdDisplay, m_pBack ); }
		if ( m_gcGc ) { ::XFreeGC( m_pdDisplay, m_gcGc ); }
		if ( m_wWindow ) {
			::XDestroyWindow( m_pdDisplay, m_wWindow );
			::XFlush( m_pdDisplay );
		}
	}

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

	CLinuxDialog::LSN_CONTROL * CLinuxDialog::Find( int _iId ) {
		if ( !_iId ) { return nullptr; }
		for ( auto & upThis : m_vControls ) {
			if ( upThis->iId == _iId ) { return upThis.get(); }
		}
		return nullptr;
	}

	void CLinuxDialog::Create( Window _wParent, const std::string &_sTitle, int _iW, int _iH ) {
		m_wParent = _wParent;
		m_iW = _iW;
		m_iH = _iH;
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
		swaAttr.event_mask = ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | KeyPressMask | KeyReleaseMask | StructureNotifyMask | FocusChangeMask;
		m_wWindow = ::XCreateWindow( m_pdDisplay, RootWindow( m_pdDisplay, iScreen ), iX, iY, unsigned( m_iW ), unsigned( m_iH ), 0,
			CopyFromParent, InputOutput, CopyFromParent, CWBackPixmap | CWEventMask, &swaAttr );
		::Xutf8SetWMProperties( m_pdDisplay, m_wWindow, _sTitle.c_str(), _sTitle.c_str(), nullptr, 0, nullptr, nullptr, nullptr );
		::XSetTransientForHint( m_pdDisplay, m_wWindow, _wParent );
		XSizeHints * pshHints = ::XAllocSizeHints();
		if ( pshHints ) {
			pshHints->flags = PMinSize | PMaxSize | PPosition;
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

	int CLinuxDialog::Run() {
		m_bDone = false;
		while ( !m_bDone ) {
			while ( !m_bDone && ::XPending( m_pdDisplay ) ) {
				XEvent eEvent;
				::XNextEvent( m_pdDisplay, &eEvent );
				if ( eEvent.xany.window == m_wWindow ) { HandleEvent( eEvent ); }
				else { Route( eEvent ); }
			}
			if ( m_bDone ) { break; }
			if ( fIdle ) { fIdle(); }
			if ( fAppIdle ) { fAppIdle(); }
			if ( m_bDirty ) { Draw(); }
			CLinuxGui::WaitForEvents( m_pdDisplay, 4 );
		}
		if ( m_wParent ) { ::XSetInputFocus( m_pdDisplay, m_wParent, RevertToParent, CurrentTime ); }
		::XUnmapWindow( m_pdDisplay, m_wWindow );
		::XFlush( m_pdDisplay );
		return m_iResult;
	}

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

	void CLinuxDialog::SetText( int _iId, const std::string &_sText ) {
		LSN_CONTROL * pcThis = Find( _iId );
		if ( !pcThis || pcThis->sText == _sText ) { return; }
		pcThis->sText = _sText;
		pcThis->sCaret = std::min( pcThis->sCaret, pcThis->sText.size() );
		if ( pcThis->tType == LSN_T_EDIT ) { pcThis->sCaret = pcThis->sText.size(); }
		m_bDirty = true;
	}

	void CLinuxDialog::SetEnabled( int _iId, bool _bEnabled ) {
		LSN_CONTROL * pcThis = Find( _iId );
		if ( !pcThis || pcThis->bEnabled == _bEnabled ) { return; }
		pcThis->bEnabled = _bEnabled;
		m_bDirty = true;
	}

	void CLinuxDialog::SetVisible( int _iId, bool _bVisible ) {
		LSN_CONTROL * pcThis = Find( _iId );
		if ( !pcThis || pcThis->bVisible == _bVisible ) { return; }
		pcThis->bVisible = _bVisible;
		m_bDirty = true;
	}

	void CLinuxDialog::SetChecked( int _iId, bool _bChecked ) {
		LSN_CONTROL * pcThis = Find( _iId );
		if ( !pcThis || pcThis->bChecked == _bChecked ) { return; }
		pcThis->bChecked = _bChecked;
		m_bDirty = true;
	}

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

	bool CLinuxDialog::Visible( const LSN_CONTROL &_cControl ) {
		if ( !_cControl.bVisible ) { return false; }
		if ( _cControl.iPage >= 0 ) {
			LSN_CONTROL * pcTabs = Find( _cControl.iTabs );
			if ( pcTabs && pcTabs->iSel != _cControl.iPage ) { return false; }
		}
		return true;
	}

	CLinuxDialog::LSN_CONTROL * CLinuxDialog::Hit( int _iX, int _iY ) {
		for ( auto I = m_vControls.size(); I--; ) {
			LSN_CONTROL & cThis = (*m_vControls[I]);
			if ( cThis.tType == LSN_T_LABEL || cThis.tType == LSN_T_GROUP || cThis.tType == LSN_T_TRACK ) { continue; }
			if ( !Visible( cThis ) ) { continue; }
			if ( cThis.tType == LSN_T_TABS ) {
				if ( _iY >= cThis.iY && _iY < TabsBottom( cThis ) && _iX >= cThis.iX && _iX < cThis.iX + cThis.iW ) { return &cThis; }
				continue;
			}
			if ( In( cThis, _iX, _iY ) ) { return &cThis; }
		}
		return nullptr;
	}

	void CLinuxDialog::Frame( int _iX, int _iY, int _iW, int _iH, uint32_t _ui32Fill, uint32_t _ui32Border ) {
		CLinuxGui::SetColor( m_pdDisplay, m_gcGc, _ui32Fill );
		::XFillRectangle( m_pdDisplay, m_pBack, m_gcGc, _iX, _iY, unsigned( std::max( _iW, 1 ) ), unsigned( std::max( _iH, 1 ) ) );
		CLinuxGui::SetColor( m_pdDisplay, m_gcGc, _ui32Border );
		::XDrawRectangle( m_pdDisplay, m_pBack, m_gcGc, _iX, _iY, unsigned( std::max( _iW - 1, 0 ) ), unsigned( std::max( _iH - 1, 0 ) ) );
	}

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

	int CLinuxDialog::TabsBottom( const LSN_CONTROL &_cControl ) {
		auto vRects = TabRects( _cControl );
		return vRects.size() ? vRects.back().y + vRects.back().height : _cControl.iY;
	}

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

	void CLinuxDialog::DrawControl( const LSN_CONTROL &_cControl ) {
		const uint32_t ui32Text = _cControl.bEnabled ? CLinuxGui::LSN_C_TEXT : CLinuxGui::LSN_C_DISABLED;
		const bool bFocus = m_iFocus && m_iFocus == _cControl.iId;
		switch ( _cControl.tType ) {
			case LSN_T_LABEL : {
				DrawText( _cControl.iX, _cControl.iY, _cControl.iW, _cControl.iH, _cControl.sText, ui32Text, _cControl.bCenter );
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
					if ( _cControl.bChecked ) {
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
					CLinuxGui::SetColor( m_pdDisplay, m_gcGc, ui32Text );
					m_fFont.Draw( m_pBack, m_gcGc, iInnerX - iShift, _cControl.iY + (_cControl.iH - m_fFont.Height()) / 2 + m_fFont.Ascent(), _cControl.sText );
					::XSetClipMask( m_pdDisplay, m_gcGc, None );
				}
				if ( bFocus && !_cControl.bSelectAll ) {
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
					if ( I == _cControl.iSel ) {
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
				const int iThumb = _cControl.iX + 4 + (_cControl.iW - 16) * std::clamp( _cControl.iSel, 0, 100 ) / 100;
				Frame( iThumb, _cControl.iY + 2, 8, _cControl.iH - 4, _cControl.bEnabled ? LSN_C_BUTTON : LSN_C_DISABLED_FACE, LSN_C_DISABLED_BORDER );
				break;
			}
		}
	}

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
			case ClientMessage : {
				if ( Atom( _eEvent.xclient.data.l[0] ) == m_aDelete ) {
					if ( fClose ) { fClose(); }
					else { End( 0 ); }
				}
				break;
			}
			case ButtonPress : {
				Press( _eEvent.xbutton );
				break;
			}
			case ButtonRelease : {
				Release( _eEvent.xbutton );
				break;
			}
			case KeyPress : {
				OnKeyPress( _eEvent.xkey );
				break;
			}
			default : {}
		}
	}

	void CLinuxDialog::Press( const XButtonEvent &_beEvent ) {
		LSN_CONTROL * pcHit = Hit( _beEvent.x, _beEvent.y );
		if ( _beEvent.button == Button4 || _beEvent.button == Button5 ) {
			if ( pcHit && pcHit->tType == LSN_T_LIST ) {
				pcHit->iScroll = std::max( pcHit->iScroll + (_beEvent.button == Button4 ? -3 : 3), 0 );
				const int iVisible = std::max( (pcHit->iH - 2 - (pcHit->vColumns.size() ? ListRowH() : 0)) / ListRowH(), 1 );
				pcHit->iScroll = std::min( pcHit->iScroll, std::max( int( pcHit->vItems.size() ) - iVisible, 0 ) );
				m_bDirty = true;
			}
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
				pcHit->bChecked = !pcHit->bChecked;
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
			case LSN_T_EDIT : {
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

	void CLinuxDialog::Release( const XButtonEvent &_beEvent ) {
		if ( _beEvent.button != Button1 || !m_iPressed ) { return; }
		const int iId = m_iPressed;
		m_iPressed = 0;
		m_bDirty = true;
		LSN_CONTROL * pcThis = Find( iId );
		if ( pcThis && pcThis->bEnabled && Visible( (*pcThis) ) && In( (*pcThis), _beEvent.x, _beEvent.y ) ) { Notify( iId, LSN_E_CLICK ); }
	}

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
					pcFocus->bChecked = !pcFocus->bChecked;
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
					SetItems( pcFocus->iId, pcFocus->vItems, iNew );
					Notify( pcFocus->iId, LSN_E_CHANGE );
				}
			}
		}
	}

	void CLinuxDialog::EditKey( LSN_CONTROL &_cControl, XKeyEvent &_keEvent ) {
		char szBuffer[32] = {};
		KeySym ksKey = 0;
		const int iLen = ::XLookupString( &_keEvent, szBuffer, sizeof( szBuffer ) - 1, &ksKey, nullptr );
		const std::string sOld = _cControl.sText;
		auto aDeleteSelection = [&]() {
			if ( _cControl.bSelectAll ) {
				_cControl.sText.clear();
				_cControl.sCaret = 0;
				_cControl.bSelectAll = false;
				return true;
			}
			return false;
		};
		switch ( ksKey ) {
			case XK_Return : {}				LSN_FALLTHROUGH
			case XK_KP_Enter : {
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
			case XK_Home : {
				_cControl.bSelectAll = false;
				_cControl.sCaret = 0;
				break;
			}
			case XK_End : {
				_cControl.bSelectAll = false;
				_cControl.sCaret = _cControl.sText.size();
				break;
			}
			case XK_BackSpace : {
				if ( !aDeleteSelection() && _cControl.sCaret ) {
					size_t sPrev = PrevChar( _cControl.sText, _cControl.sCaret );
					_cControl.sText.erase( sPrev, _cControl.sCaret - sPrev );
					_cControl.sCaret = sPrev;
				}
				break;
			}
			case XK_Delete : {
				if ( !aDeleteSelection() && _cControl.sCaret < _cControl.sText.size() ) {
					size_t sNext = NextChar( _cControl.sText, _cControl.sCaret );
					_cControl.sText.erase( _cControl.sCaret, sNext - _cControl.sCaret );
				}
				break;
			}
			default : {
				if ( (_keEvent.state & ControlMask) && (ksKey == XK_a || ksKey == XK_A) ) {
					_cControl.bSelectAll = true;
					break;
				}
				if ( iLen <= 0 || static_cast<unsigned char>(szBuffer[0]) < 0x20 || szBuffer[0] == 0x7F ) { return; }
				std::string sIns = Latin1ToUtf8( szBuffer, iLen );
				aDeleteSelection();
				if ( _cControl.sText.size() + sIns.size() > _cControl.sMaxLen ) { return; }
				_cControl.sText.insert( _cControl.sCaret, sIns );
				_cControl.sCaret += sIns.size();
			}
		}
		m_bDirty = true;
		if ( sOld != _cControl.sText ) { Notify( _cControl.iId, LSN_E_CHANGE ); }
	}

	void CLinuxDialog::OpenCombo( LSN_CONTROL &_cControl ) {
		if ( _cControl.vItems.empty() ) { return; }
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

	void CLinuxDialog::Notify( int _iId, LSN_EVENT _eEvent ) {
		m_bDirty = true;
		if ( fCommand && _iId ) { fCommand( _iId, _eEvent ); }
	}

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
			case MotionNotify : { return; }
			default : {}
		}
		if ( fOther ) { fOther( _eEvent ); }
	}

	namespace {

		enum LSN_IDS : int {
			LSN_ID_OK											= 1,
			LSN_ID_CANCEL,
			LSN_ID_TABS,
			LSN_ID_PAGE_BASE									= 100,
			LSN_ID_PAGE_STRIDE									= 100,
		};

		enum LSN_INPUT_PAGE_IDS : int {
			LSN_IP_GENERAL,
			LSN_IP_CONSOLE_LABEL,
			LSN_IP_CONSOLE,
			LSN_IP_SETTINGS,
			LSN_IP_PLAYER_LABEL,
			LSN_IP_PLAYER										= LSN_IP_PLAYER_LABEL + 4,
			LSN_IP_PLAYER_BUTTON								= LSN_IP_PLAYER + 4,
			LSN_IP_FOUR_SCORE									= LSN_IP_PLAYER_BUTTON + 4,
			LSN_IP_EXP_LABEL,
			LSN_IP_EXP,
			LSN_IP_EXP_BUTTON,
		};

		enum LSN_STD_PAGE_IDS : int {
			LSN_SP_BUTTON										= 1,
			LSN_SP_TURBO										= LSN_SP_BUTTON + 8,
			LSN_SP_COMBO										= LSN_SP_TURBO + 8,
			LSN_SP_DEVICES										= LSN_SP_COMBO + 8,
			LSN_SP_SET_NORMAL,
			LSN_SP_SET_TURBO,
			LSN_SP_CLEAR_ALL,
			LSN_SP_PRESET,
			LSN_SP_TURBO_CONFIGURE,
			LSN_SP_TURBO_SPEED,
		};

		enum LSN_TURBO_IDS : int {
			LSN_TC_LIST											= 10,
			LSN_TC_NEW,
			LSN_TC_DUPLICATE,
			LSN_TC_DELETE,
			LSN_TC_NAME,
			LSN_TC_STATES,
			LSN_TC_LENGTH,
			LSN_TC_ALL_OFF,
			LSN_TC_ALL_ON,
			LSN_TC_ALTERNATE,
			LSN_TC_LOOP,
			LSN_TC_RESTART,
			LSN_TC_ONCE,
			LSN_TC_HOLD,
			LSN_TC_FPS,
			LSN_TC_GLOBAL,
			LSN_TC_INFO,
			LSN_TC_SAVE,
			LSN_TC_CLOSE,
			LSN_TC_CHECK										= 100,
		};

		LSN_UI_RECT											Offset( const LSN_UI_RECT &_rRect, int _iX, int _iY ) {
			return { _rRect.iX + _iX, _rRect.iY + _iY, _rRect.iW, _rRect.iH };
		}

		std::vector<std::string>							Texts( const std::vector<LSN_UI_CHOICE> &_vChoices ) {
			std::vector<std::string> vRet;
			for ( const auto & cThis : _vChoices ) { vRet.push_back( cThis.sText ); }
			return vRet;
		}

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

}

#endif
