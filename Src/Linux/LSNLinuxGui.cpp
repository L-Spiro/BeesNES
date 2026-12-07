/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Minimal Xlib widgets for the Linux front end (no toolkit is required):  a UTF-8 font, a menu bar with cascading pop-up
 *	menus, and modal-loop helpers.
 */

#ifdef __linux__

// The BeesNES headers come before Xlib (its DisplayWidth()/DisplayHeight() macros clash with CDisplayClient).
#include "../Portable/LSNPortableStrings.h"
#include "LSNLinuxGui.h"

#include <X11/Xatom.h>
#include <X11/cursorfont.h>
#include <X11/keysym.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <poll.h>

namespace lsn {

	// == CLinuxFont.
	/**
	 * Loads the font.
	 *
	 * \param _pdDisplay The display.
	 * \return Returns true if a font was loaded.
	 */
	bool CLinuxFont::Create( Display * _pdDisplay ) {
		Destroy();
		m_pdDisplay = _pdDisplay;
		const char * pcFonts[] = {
			"-*-dejavu sans-medium-r-normal--13-*-*-*-p-*-*-*,-*-*-medium-r-normal--13-*-*-*-*-*-*-*,*",
			"-*-helvetica-medium-r-normal--12-*-*-*-p-*-*-*,-*-*-medium-r-*--*-120-*-*-*-*-*-*,*",
			"-misc-fixed-medium-r-normal--13-*-*-*-*-*-*-*,*",
			"*",
		};
		for ( const char * pcThis : pcFonts ) {
			char ** ppcMissing = nullptr;
			int iMissing = 0;
			char * pcDef = nullptr;
			m_fsFontSet = ::XCreateFontSet( _pdDisplay, pcThis, &ppcMissing, &iMissing, &pcDef );
			if ( ppcMissing ) { ::XFreeStringList( ppcMissing ); }
			if ( m_fsFontSet ) { break; }
		}
		if ( m_fsFontSet ) {
			XFontSetExtents * pfseExtents = ::XExtentsOfFontSet( m_fsFontSet );
			if ( pfseExtents ) {
				m_iAscent = std::max( -pfseExtents->max_logical_extent.y, 1 );
				m_iDescent = std::max( pfseExtents->max_logical_extent.height - m_iAscent, 0 );
			}
			return true;
		}
		m_pfsFont = ::XLoadQueryFont( _pdDisplay, "fixed" );
		if ( !m_pfsFont ) { m_pfsFont = ::XLoadQueryFont( _pdDisplay, "*" ); }
		if ( m_pfsFont ) {
			m_iAscent = m_pfsFont->ascent;
			m_iDescent = m_pfsFont->descent;
			return true;
		}
		return false;
	}

	/**
	 * Frees the font.
	 */
	void CLinuxFont::Destroy() {
		if ( m_fsFontSet ) {
			::XFreeFontSet( m_pdDisplay, m_fsFontSet );
			m_fsFontSet = nullptr;
		}
		if ( m_pfsFont ) {
			::XFreeFont( m_pdDisplay, m_pfsFont );
			m_pfsFont = nullptr;
		}
	}

	/**
	 * Gets the width of UTF-8 text.
	 *
	 * \param _sText The text.
	 * \return Returns the width of the text in pixels.
	 */
	int CLinuxFont::TextWidth( const std::string &_sText ) const {
		if ( m_fsFontSet ) {
			XRectangle rInk, rLogical;
			const std::string sText = Expand( _sText );
			::Xutf8TextExtents( m_fsFontSet, sText.c_str(), int( sText.size() ), &rInk, &rLogical );
			return rLogical.width;
		}
		if ( m_pfsFont ) {
			std::string sLatin = ToLatin1( _sText );
			return ::XTextWidth( m_pfsFont, sLatin.c_str(), int( sLatin.size() ) );
		}
		return int( _sText.size() ) * 7;
	}

	/**
	 * Draws UTF-8 text.
	 *
	 * \param _dDrawable The drawable.
	 * \param _gcGc The graphics context (its foreground is the text color).
	 * \param _iX The left of the text.
	 * \param _iBaseline The baseline of the text.
	 * \param _sText The text.
	 */
	void CLinuxFont::Draw( Drawable _dDrawable, GC _gcGc, int _iX, int _iBaseline, const std::string &_sText ) const {
		if ( m_fsFontSet ) {
			const std::string sText = Expand( _sText );
			::Xutf8DrawString( m_pdDisplay, _dDrawable, m_fsFontSet, _gcGc, _iX, _iBaseline, sText.c_str(), int( sText.size() ) );
		}
		else if ( m_pfsFont ) {
			std::string sLatin = ToLatin1( _sText );
			::XSetFont( m_pdDisplay, _gcGc, m_pfsFont->fid );
			::XDrawString( m_pdDisplay, _dDrawable, _gcGc, _iX, _iBaseline, sLatin.c_str(), int( sLatin.size() ) );
		}
	}

	/**
	 * Replaces characters that X core fonts often lack (the ellipsis becomes "...").
	 *
	 * \param _sText The UTF-8 text.
	 * \return Returns the UTF-8 text to draw.
	 */
	std::string CLinuxFont::Expand( const std::string &_sText ) {
		std::string sRet = _sText;
		size_t sPos;
		while ( (sPos = sRet.find( "\xE2\x80\xA6" )) != std::string::npos ) { sRet.replace( sPos, 3, "..." ); }
		static const struct { const char * pcFrom; const char * pcTo; } sReplace[] = {
			{ "\xE2\x86\x91", "^" },
			{ "\xE2\x86\x90", "<" },
			{ "\xE2\x86\x92", ">" },
			{ "\xE2\x86\x93", "v" },
			{ "\xE2\x84\xA2", "(TM)" },
			{ "\xF0\x9F\x97\xB9", "+" },
			{ "\xF0\x9F\x97\xB7", "x" },
			{ "\xE2\x9C\x93", "+" },
			{ "\xE2\x9C\x97", "x" },
			{ "\xE2\x80\x9C", "\"" },
			{ "\xE2\x80\x9D", "\"" },
			{ "\xE2\x80\x98", "'" },
			{ "\xE2\x80\x99", "'" },
			{ "\xE2\x80\x93", "-" },
			{ "\xE2\x80\x94", "-" },
			{ "\xE2\x96\xA0", "[x]" },
			{ "\xE2\x96\xA1", "[  ]" },
		};
		for ( const auto & rThis : sReplace ) {
			const size_t sLen = std::strlen( rThis.pcFrom );
			while ( (sPos = sRet.find( rThis.pcFrom )) != std::string::npos ) { sRet.replace( sPos, sLen, rThis.pcTo ); }
		}
		return sRet;
	}

	/**
	 * Converts UTF-8 to Latin-1 for the fallback font (other characters become '?').
	 *
	 * \param _sText The UTF-8 text.
	 * \return Returns the Latin-1 text.
	 */
	std::string CLinuxFont::ToLatin1( const std::string &_sText ) {
		std::string sRet;
		for ( size_t I = 0; I < _sText.size(); ) {
			const uint8_t ui8C = uint8_t( _sText[I] );
			uint32_t ui32Code = ui8C;
			size_t sLen = 1;
			if ( ui8C >= 0xF0 ) { sLen = 4; ui32Code = ui8C & 0x07; }
			else if ( ui8C >= 0xE0 ) { sLen = 3; ui32Code = ui8C & 0x0F; }
			else if ( ui8C >= 0xC0 ) { sLen = 2; ui32Code = ui8C & 0x1F; }
			for ( size_t J = 1; J < sLen && I + J < _sText.size(); ++J ) { ui32Code = (ui32Code << 6) | (uint8_t( _sText[I+J] ) & 0x3F); }
			I += sLen;
			if ( ui32Code == 0x2026 ) { sRet += "..."; }
			else if ( ui32Code == 0x2013 ) { sRet += '-'; }
			else { sRet += ui32Code < 0x100 ? char( ui32Code ) : '?'; }
		}
		return sRet;
	}


	// == CLinuxGui.
	/**
	 * Converts a 0xRRGGBB color to a pixel value (TrueColor visuals).
	 *
	 * \param _pvVisual The visual.
	 * \param _ui32Rgb The color.
	 * \return Returns the pixel value.
	 */
	unsigned long CLinuxGui::Pixel( const Visual * _pvVisual, uint32_t _ui32Rgb ) {
		/**
		 * Scales an 8-bit channel into a mask.
		 *
		 * \param _ui32Val The 8-bit value.
		 * \param _ulMask The channel mask.
		 * \return Returns the value placed in the mask.
		 */
		auto aChannel = []( uint32_t _ui32Val, unsigned long _ulMask ) -> unsigned long {
			if ( !_ulMask ) { return 0; }
			int iShift = 0;
			while ( !((_ulMask >> iShift) & 1) ) { ++iShift; }
			const unsigned long ulMax = _ulMask >> iShift;
			return ((unsigned long)( _ui32Val ) * ulMax / 255UL) << iShift;
		};
		return aChannel( (_ui32Rgb >> 16) & 0xFF, _pvVisual->red_mask ) | aChannel( (_ui32Rgb >> 8) & 0xFF, _pvVisual->green_mask ) |
			aChannel( _ui32Rgb & 0xFF, _pvVisual->blue_mask );
	}

	/**
	 * Sets the foreground of a graphics context to a 0xRRGGBB color.
	 *
	 * \param _pdDisplay The display.
	 * \param _gcGc The graphics context.
	 * \param _ui32Rgb The color.
	 */
	void CLinuxGui::SetColor( Display * _pdDisplay, GC _gcGc, uint32_t _ui32Rgb ) {
		::XSetForeground( _pdDisplay, _gcGc, Pixel( DefaultVisual( _pdDisplay, DefaultScreen( _pdDisplay ) ), _ui32Rgb ) );
	}

	/**
	 * Waits up to a number of milliseconds for X events.
	 *
	 * \param _pdDisplay The display.
	 * \param _iMs The maximum time to wait.
	 */
	void CLinuxGui::WaitForEvents( Display * _pdDisplay, int _iMs ) {
		if ( ::XPending( _pdDisplay ) ) { return; }
		::pollfd pfdFd = { ConnectionNumber( _pdDisplay ), POLLIN, 0 };
		::poll( &pfdFd, 1, _iMs );
	}

	/**
	 * Gets a window's position on the root window.
	 *
	 * \param _pdDisplay The display.
	 * \param _wWindow The window.
	 * \param _iX Receives the left.
	 * \param _iY Receives the top.
	 */
	void CLinuxGui::RootPos( Display * _pdDisplay, Window _wWindow, int &_iX, int &_iY ) {
		Window wChild;
		_iX = _iY = 0;
		::XTranslateCoordinates( _pdDisplay, _wWindow, DefaultRootWindow( _pdDisplay ), 0, 0, &_iX, &_iY, &wChild );
	}


	// == CLinuxMenus.
	namespace {

		/** An open pop-up menu (one level of a cascade). */
		struct LSN_POPUP {
			/** The window. */
			Window											wWindow = 0;
			/** The items. */
			const std::vector<LSN_MENU_ITEM> *				pvItems = nullptr;
			/** The left on the root window. */
			int												iX = 0;
			/** The top on the root window. */
			int												iY = 0;
			/** The width. */
			int												iW = 0;
			/** The height. */
			int												iH = 0;
			/** The top of each item. */
			std::vector<int>								vTop;
			/** The height of each item. */
			std::vector<int>								vHeight;
			/** The highlighted item or -1. */
			int												iHot = -1;
		};

		/** The left margin (the check mark goes here). */
		constexpr int										LSN_MENU_LEFT = 24;
		/** The right margin (the sub-menu arrow goes here). */
		constexpr int										LSN_MENU_RIGHT = 28;
		/** The extra height of an item over the font height. */
		constexpr int										LSN_MENU_PAD = 8;
		/** The height of a separator. */
		constexpr int										LSN_MENU_SEP = 7;

		/**
		 * Determines whether an item can be selected or opened.
		 *
		 * \param _miItem The item.
		 * \return Returns true if the item is enabled and not a separator.
		 */
		bool												Selectable( const LSN_MENU_ITEM &_miItem ) {
			return !_miItem.bSeparator && _miItem.bEnabled;
		}

		/**
		 * Draws a pop-up menu.
		 *
		 * \param _pdDisplay The display.
		 * \param _gcGc The graphics context.
		 * \param _fFont The font.
		 * \param _pPopup The menu.
		 */
		void												DrawPopup( Display * _pdDisplay, GC _gcGc, const CLinuxFont &_fFont, const LSN_POPUP &_pPopup ) {
			CLinuxGui::SetColor( _pdDisplay, _gcGc, CLinuxGui::LSN_C_FACE );
			::XFillRectangle( _pdDisplay, _pPopup.wWindow, _gcGc, 0, 0, unsigned( _pPopup.iW ), unsigned( _pPopup.iH ) );
			CLinuxGui::SetColor( _pdDisplay, _gcGc, CLinuxGui::LSN_C_BORDER );
			::XDrawRectangle( _pdDisplay, _pPopup.wWindow, _gcGc, 0, 0, unsigned( _pPopup.iW - 1 ), unsigned( _pPopup.iH - 1 ) );
			const std::vector<LSN_MENU_ITEM> & vItems = (*_pPopup.pvItems);
			for ( size_t I = 0; I < vItems.size(); ++I ) {
				const LSN_MENU_ITEM & miThis = vItems[I];
				const int iTop = _pPopup.vTop[I], iH = _pPopup.vHeight[I];
				if ( miThis.bSeparator ) {
					CLinuxGui::SetColor( _pdDisplay, _gcGc, CLinuxGui::LSN_C_BORDER );
					::XDrawLine( _pdDisplay, _pPopup.wWindow, _gcGc, 4, iTop + iH / 2, _pPopup.iW - 5, iTop + iH / 2 );
					continue;
				}
				const bool bHot = int( I ) == _pPopup.iHot && miThis.bEnabled;
				if ( bHot ) {
					CLinuxGui::SetColor( _pdDisplay, _gcGc, CLinuxGui::LSN_C_HIGHLIGHT );
					::XFillRectangle( _pdDisplay, _pPopup.wWindow, _gcGc, 2, iTop, unsigned( _pPopup.iW - 4 ), unsigned( iH ) );
				}
				const uint32_t ui32Text = !miThis.bEnabled ? CLinuxGui::LSN_C_DISABLED : (bHot ? CLinuxGui::LSN_C_HIGHLIGHT_TEXT : CLinuxGui::LSN_C_TEXT);
				CLinuxGui::SetColor( _pdDisplay, _gcGc, ui32Text );
				_fFont.Draw( _pPopup.wWindow, _gcGc, LSN_MENU_LEFT, iTop + (iH - _fFont.Height()) / 2 + _fFont.Ascent(), miThis.sText );
				const int iMid = iTop + iH / 2;
				if ( miThis.bChecked ) {
					// A check mark.
					XPoint pPoints[] = { { 7, short( iMid ) }, { 10, short( iMid + 3 ) }, { 16, short( iMid - 4 ) } };
					::XSetLineAttributes( _pdDisplay, _gcGc, 2, LineSolid, CapRound, JoinRound );
					::XDrawLines( _pdDisplay, _pPopup.wWindow, _gcGc, pPoints, 3, CoordModeOrigin );
					::XSetLineAttributes( _pdDisplay, _gcGc, 0, LineSolid, CapButt, JoinMiter );
				}
				if ( miThis.vSub.size() ) {
					// A sub-menu arrow.
					const int iX = _pPopup.iW - 14;
					XPoint pPoints[] = { { short( iX ), short( iMid - 4 ) }, { short( iX + 4 ), short( iMid ) }, { short( iX ), short( iMid + 4 ) } };
					::XFillPolygon( _pdDisplay, _pPopup.wWindow, _gcGc, pPoints, 3, Convex, CoordModeOrigin );
				}
			}
		}

		/**
		 * Opens a pop-up menu.
		 *
		 * \param _pdDisplay The display.
		 * \param _fFont The font.
		 * \param _vItems The items.
		 * \param _iX The left on the root window.
		 * \param _iY The top on the root window.
		 * \param _iAltX The left to use if the menu does not fit to the right (the left of the parent menu), or _iX.
		 * \return Returns the open menu.
		 */
		LSN_POPUP											OpenPopup( Display * _pdDisplay, const CLinuxFont &_fFont, const std::vector<LSN_MENU_ITEM> &_vItems,
			int _iX, int _iY, int _iAltX ) {
			LSN_POPUP pRet;
			pRet.pvItems = &_vItems;
			int iTextW = 60, iY = 3;
			for ( const auto & miThis : _vItems ) {
				const int iH = miThis.bSeparator ? LSN_MENU_SEP : (_fFont.Height() + LSN_MENU_PAD);
				pRet.vTop.push_back( iY );
				pRet.vHeight.push_back( iH );
				iY += iH;
				if ( !miThis.bSeparator ) { iTextW = std::max( iTextW, _fFont.TextWidth( miThis.sText ) ); }
			}
			pRet.iW = LSN_MENU_LEFT + iTextW + LSN_MENU_RIGHT;
			pRet.iH = iY + 3;

			const int iScreen = DefaultScreen( _pdDisplay );
			const int iScrW = DisplayWidth( _pdDisplay, iScreen ), iScrH = DisplayHeight( _pdDisplay, iScreen );
			pRet.iX = _iX;
			if ( pRet.iX + pRet.iW > iScrW ) { pRet.iX = (_iAltX != _iX) ? (_iAltX - pRet.iW) : (iScrW - pRet.iW); }
			pRet.iX = std::max( pRet.iX, 0 );
			pRet.iY = std::max( std::min( _iY, iScrH - pRet.iH ), 0 );

			XSetWindowAttributes swaAttr;
			swaAttr.override_redirect = True;
			swaAttr.save_under = True;
			swaAttr.background_pixel = CLinuxGui::Pixel( DefaultVisual( _pdDisplay, iScreen ), CLinuxGui::LSN_C_FACE );
			swaAttr.event_mask = ExposureMask;
			pRet.wWindow = ::XCreateWindow( _pdDisplay, RootWindow( _pdDisplay, iScreen ), pRet.iX, pRet.iY, unsigned( pRet.iW ), unsigned( pRet.iH ), 0,
				CopyFromParent, InputOutput, CopyFromParent, CWOverrideRedirect | CWSaveUnder | CWBackPixel | CWEventMask, &swaAttr );
			::XMapRaised( _pdDisplay, pRet.wWindow );
			return pRet;
		}

		/**
		 * Finds the item under a point.
		 *
		 * \param _pPopup The menu.
		 * \param _iRootX The X on the root window.
		 * \param _iRootY The Y on the root window.
		 * \return Returns the item index or -1.
		 */
		int													ItemAt( const LSN_POPUP &_pPopup, int _iRootX, int _iRootY ) {
			const int iX = _iRootX - _pPopup.iX, iY = _iRootY - _pPopup.iY;
			if ( iX < 0 || iY < 0 || iX >= _pPopup.iW || iY >= _pPopup.iH ) { return -1; }
			for ( size_t I = 0; I < _pPopup.vTop.size(); ++I ) {
				if ( iY >= _pPopup.vTop[I] && iY < _pPopup.vTop[I] + _pPopup.vHeight[I] ) { return int( I ); }
			}
			return -1;
		}

		/**
		 * Determines whether a point is inside a menu.
		 *
		 * \param _pPopup The menu.
		 * \param _iRootX The X on the root window.
		 * \param _iRootY The Y on the root window.
		 * \return Returns true if the point is inside the menu.
		 */
		bool												Inside( const LSN_POPUP &_pPopup, int _iRootX, int _iRootY ) {
			return _iRootX >= _pPopup.iX && _iRootY >= _pPopup.iY && _iRootX < _pPopup.iX + _pPopup.iW && _iRootY < _pPopup.iY + _pPopup.iH;
		}

	}	// namespace

	/**
	 * Shows a pop-up menu and waits for a selection.
	 *
	 * \param _pdDisplay The display.
	 * \param _fFont The font.
	 * \param _vItems The menu items.
	 * \param _iRootX The left of the menu on the root window.
	 * \param _iRootY The top of the menu on the root window.
	 * \param _fIdle Called while waiting (draws frames).
	 * \param _fOther Receives events for other windows.
	 * \param _pbBar The menu bar, or nullptr.
	 * \param _iSwitchTo Receives the index of the bar title to open next, or -1.
	 * \return Returns the selected command ID or 0.
	 */
	uint32_t CLinuxMenus::Track( Display * _pdDisplay, const CLinuxFont &_fFont, const std::vector<LSN_MENU_ITEM> &_vItems,
		int _iRootX, int _iRootY, const std::function<void ()> &_fIdle, const std::function<void ( XEvent & )> &_fOther,
		const LSN_BAR * _pbBar, int &_iSwitchTo ) {
		_iSwitchTo = -1;
		if ( _vItems.empty() ) { return 0; }
		std::vector<LSN_POPUP> vLevels;
		vLevels.push_back( OpenPopup( _pdDisplay, _fFont, _vItems, _iRootX, _iRootY, _iRootX ) );
		GC gcGc = ::XCreateGC( _pdDisplay, vLevels[0].wWindow, 0, nullptr );
		::XSync( _pdDisplay, False );
		// Grab so that clicks anywhere close the menus.
		for ( int I = 0; I < 50; ++I ) {
			if ( ::XGrabPointer( _pdDisplay, vLevels[0].wWindow, False, ButtonPressMask | ButtonReleaseMask | PointerMotionMask,
				GrabModeAsync, GrabModeAsync, None, None, CurrentTime ) == GrabSuccess ) { break; }
			CLinuxGui::WaitForEvents( _pdDisplay, 2 );
		}
		::XGrabKeyboard( _pdDisplay, vLevels[0].wWindow, False, GrabModeAsync, GrabModeAsync, CurrentTime );

		/**
		 * Closes the levels after a given level.
		 *
		 * \param _sKeep The number of levels to keep.
		 */
		auto aCloseAfter = [&]( size_t _sKeep ) {
			while ( vLevels.size() > _sKeep ) {
				::XDestroyWindow( _pdDisplay, vLevels.back().wWindow );
				vLevels.pop_back();
			}
		};
		/**
		 * Highlights an item and opens or closes sub-menus to match.
		 *
		 * \param _sLevel The level.
		 * \param _iItem The item or -1.
		 * \param _bOpenSub If true, the item's sub-menu is opened.
		 */
		auto aSetHot = [&]( size_t _sLevel, int _iItem, bool _bOpenSub ) {
			LSN_POPUP & pLevel = vLevels[_sLevel];
			if ( pLevel.iHot != _iItem ) {
				pLevel.iHot = _iItem;
				DrawPopup( _pdDisplay, gcGc, _fFont, pLevel );
			}
			const LSN_MENU_ITEM * pmiItem = (_iItem >= 0) ? &(*pLevel.pvItems)[size_t( _iItem )] : nullptr;
			const bool bHasSub = pmiItem && pmiItem->vSub.size() && pmiItem->bEnabled;
			if ( vLevels.size() > _sLevel + 1 ) {
				if ( bHasSub && vLevels[_sLevel+1].pvItems == &pmiItem->vSub ) { return; }
				aCloseAfter( _sLevel + 1 );
			}
			if ( bHasSub && _bOpenSub ) {
				const LSN_POPUP & pParent = vLevels[_sLevel];
				LSN_POPUP pSub = OpenPopup( _pdDisplay, _fFont, pmiItem->vSub, pParent.iX + pParent.iW - 3, pParent.iY + pParent.vTop[size_t( _iItem )] - 3, pParent.iX + 3 );
				vLevels.push_back( pSub );
			}
		};

		uint32_t ui32Ret = 0;
		bool bDone = false;
		bool bMoved = false;
		while ( !bDone ) {
			while ( !bDone && ::XPending( _pdDisplay ) ) {
				XEvent eEvent;
				::XNextEvent( _pdDisplay, &eEvent );
				bool bOurs = false;
				for ( auto & pThis : vLevels ) {
					if ( eEvent.xany.window == pThis.wWindow ) {
						bOurs = true;
						if ( eEvent.type == Expose && eEvent.xexpose.count == 0 ) { DrawPopup( _pdDisplay, gcGc, _fFont, pThis ); }
					}
				}
				switch ( eEvent.type ) {
					case MotionNotify : {
						const int iX = eEvent.xmotion.x_root, iY = eEvent.xmotion.y_root;
						bMoved = true;
						bool bFound = false;
						for ( size_t I = vLevels.size(); I--; ) {
							if ( Inside( vLevels[I], iX, iY ) ) {
								int iItem = ItemAt( vLevels[I], iX, iY );
								if ( iItem >= 0 && !Selectable( (*vLevels[I].pvItems)[size_t( iItem )] ) ) { iItem = -1; }
								aSetHot( I, iItem, true );
								bFound = true;
								break;
							}
						}
						if ( !bFound && _pbBar && iY >= _pbBar->iRootY && iY < _pbBar->iRootY + _pbBar->iH && iX >= _pbBar->iRootX && iX < _pbBar->iRootX + _pbBar->iW ) {
							const int iTitle = _pbBar->fTitleAt ? _pbBar->fTitleAt( iX - _pbBar->iRootX ) : -1;
							if ( iTitle >= 0 && iTitle != _pbBar->iOpen ) {
								_iSwitchTo = iTitle;
								bDone = true;
							}
						}
						else if ( !bFound && vLevels.size() == 1 ) { aSetHot( 0, -1, false ); }
						break;
					}
					case ButtonPress : {
						if ( eEvent.xbutton.button > Button3 ) { break; }
						const int iX = eEvent.xbutton.x_root, iY = eEvent.xbutton.y_root;
						bool bIn = false;
						for ( const auto & pThis : vLevels ) { bIn = bIn || Inside( pThis, iX, iY ); }
						if ( !bIn ) {
							if ( _pbBar && iY >= _pbBar->iRootY && iY < _pbBar->iRootY + _pbBar->iH && iX >= _pbBar->iRootX && iX < _pbBar->iRootX + _pbBar->iW ) {
								const int iTitle = _pbBar->fTitleAt ? _pbBar->fTitleAt( iX - _pbBar->iRootX ) : -1;
								if ( iTitle >= 0 && iTitle != _pbBar->iOpen ) { _iSwitchTo = iTitle; }
							}
							bDone = true;
						}
						bMoved = true;
						break;
					}
					case ButtonRelease : {
						if ( eEvent.xbutton.button > Button3 || !bMoved ) { break; }
						const int iX = eEvent.xbutton.x_root, iY = eEvent.xbutton.y_root;
						for ( size_t I = vLevels.size(); I--; ) {
							if ( Inside( vLevels[I], iX, iY ) ) {
								const int iItem = ItemAt( vLevels[I], iX, iY );
								if ( iItem >= 0 ) {
									const LSN_MENU_ITEM & miThis = (*vLevels[I].pvItems)[size_t( iItem )];
									if ( Selectable( miThis ) && miThis.vSub.empty() && miThis.ui32Id ) {
										ui32Ret = miThis.ui32Id;
										bDone = true;
									}
								}
								break;
							}
						}
						break;
					}
					case KeyPress : {
						const KeySym ksKey = ::XLookupKeysym( &eEvent.xkey, 0 );
						LSN_POPUP & pDeep = vLevels.back();
						const std::vector<LSN_MENU_ITEM> & vDeep = (*pDeep.pvItems);
						switch ( ksKey ) {
							case XK_Escape : {
								if ( vLevels.size() > 1 ) {
									aCloseAfter( vLevels.size() - 1 );
								}
								else { bDone = true; }
								break;
							}
							case XK_Up : {}				LSN_FALLTHROUGH
							case XK_Down : {
								const int iDir = ksKey == XK_Up ? -1 : 1;
								int iItem = pDeep.iHot;
								for ( size_t I = 0; I < vDeep.size(); ++I ) {
									iItem = (iItem + iDir + int( vDeep.size() ) + (iItem < 0 && iDir < 0 ? 1 : 0)) % int( vDeep.size() );
									if ( Selectable( vDeep[size_t( iItem )] ) ) { break; }
								}
								aSetHot( vLevels.size() - 1, iItem, false );
								break;
							}
							case XK_Right : {
								if ( pDeep.iHot >= 0 && vDeep[size_t( pDeep.iHot )].vSub.size() ) {
									aSetHot( vLevels.size() - 1, pDeep.iHot, true );
								}
								else if ( _pbBar && _pbBar->iOpen >= 0 ) { _iSwitchTo = _pbBar->iOpen + 1; bDone = true; }
								break;
							}
							case XK_Left : {
								if ( vLevels.size() > 1 ) { aCloseAfter( vLevels.size() - 1 ); }
								else if ( _pbBar && _pbBar->iOpen > 0 ) { _iSwitchTo = _pbBar->iOpen - 1; bDone = true; }
								break;
							}
							case XK_Return : {}			LSN_FALLTHROUGH
							case XK_KP_Enter : {}		LSN_FALLTHROUGH
							case XK_space : {
								if ( pDeep.iHot >= 0 ) {
									const LSN_MENU_ITEM & miThis = vDeep[size_t( pDeep.iHot )];
									if ( miThis.vSub.size() ) { aSetHot( vLevels.size() - 1, pDeep.iHot, true ); }
									else if ( Selectable( miThis ) && miThis.ui32Id ) {
										ui32Ret = miThis.ui32Id;
										bDone = true;
									}
								}
								break;
							}
							default : {}
						}
						break;
					}
					default : {
						if ( !bOurs ) { _fOther( eEvent ); }
					}
				}
			}
			if ( !bDone ) {
				if ( _fIdle ) { _fIdle(); }
				CLinuxGui::WaitForEvents( _pdDisplay, 2 );
			}
		}
		::XUngrabPointer( _pdDisplay, CurrentTime );
		::XUngrabKeyboard( _pdDisplay, CurrentTime );
		aCloseAfter( 0 );
		::XFreeGC( _pdDisplay, gcGc );
		::XFlush( _pdDisplay );
		return ui32Ret;
	}


	// == CLinuxMenuBar.
	/**
	 * Creates the bar.
	 *
	 * \param _pdDisplay The display.
	 * \param _wParent The window that holds the bar.
	 * \param _pfFont The font (must outlive the bar).
	 * \param _vTitles The menu titles.
	 * \return Returns true if the bar was created.
	 */
	bool CLinuxMenuBar::Create( Display * _pdDisplay, Window _wParent, const CLinuxFont * _pfFont, const std::vector<std::string> &_vTitles ) {
		Destroy();
		m_pdDisplay = _pdDisplay;
		m_pfFont = _pfFont;
		m_vTitles = _vTitles;
		int iX = 4;
		for ( const auto & sThis : m_vTitles ) {
			const int iW = m_pfFont->TextWidth( sThis ) + 16;
			m_vTitleX.push_back( iX );
			m_vTitleW.push_back( iW );
			iX += iW;
		}
		const int iScreen = DefaultScreen( _pdDisplay );
		XSetWindowAttributes swaAttr;
		swaAttr.background_pixel = CLinuxGui::Pixel( DefaultVisual( _pdDisplay, iScreen ), CLinuxGui::LSN_C_FACE );
		swaAttr.event_mask = ExposureMask | ButtonPressMask;
		m_wWindow = ::XCreateWindow( _pdDisplay, _wParent, 0, 0, unsigned( m_iW ), unsigned( Height() ), 0, CopyFromParent, InputOutput, CopyFromParent,
			CWBackPixel | CWEventMask, &swaAttr );
		if ( !m_wWindow ) { return false; }
		m_gcGc = ::XCreateGC( _pdDisplay, m_wWindow, 0, nullptr );
		::XMapWindow( _pdDisplay, m_wWindow );
		m_bShown = true;
		return true;
	}

	/**
	 * Destroys the bar.
	 */
	void CLinuxMenuBar::Destroy() {
		if ( m_gcGc ) {
			::XFreeGC( m_pdDisplay, m_gcGc );
			m_gcGc = nullptr;
		}
		if ( m_wWindow ) {
			::XDestroyWindow( m_pdDisplay, m_wWindow );
			m_wWindow = 0;
		}
		m_vTitles.clear();
		m_vTitleX.clear();
		m_vTitleW.clear();
	}

	/**
	 * Gets the height of the bar.
	 *
	 * \return Returns the height of the bar in pixels.
	 */
	int CLinuxMenuBar::Height() const {
		return m_bShown && m_pfFont ? (m_pfFont->Height() + 10) : 0;
	}

	/**
	 * Resizes the bar to the width of its parent.
	 *
	 * \param _iW The new width.
	 */
	void CLinuxMenuBar::SetWidth( int _iW ) {
		m_iW = std::max( _iW, 1 );
		if ( m_wWindow && m_bShown ) { ::XResizeWindow( m_pdDisplay, m_wWindow, unsigned( m_iW ), unsigned( Height() ) ); }
	}

	/**
	 * Shows or hides the bar.
	 *
	 * \param _bShow If true, the bar is shown.
	 */
	void CLinuxMenuBar::Show( bool _bShow ) {
		if ( !m_wWindow || m_bShown == _bShow ) { return; }
		m_bShown = _bShow;
		if ( _bShow ) {
			::XResizeWindow( m_pdDisplay, m_wWindow, unsigned( m_iW ), unsigned( Height() ) );
			::XMapRaised( m_pdDisplay, m_wWindow );
		}
		else { ::XUnmapWindow( m_pdDisplay, m_wWindow ); }
	}

	/**
	 * Draws the bar.
	 */
	void CLinuxMenuBar::Draw() {
		if ( !m_wWindow || !m_bShown ) { return; }
		const int iH = Height();
		CLinuxGui::SetColor( m_pdDisplay, m_gcGc, CLinuxGui::LSN_C_FACE );
		::XFillRectangle( m_pdDisplay, m_wWindow, m_gcGc, 0, 0, unsigned( m_iW ), unsigned( iH ) );
		CLinuxGui::SetColor( m_pdDisplay, m_gcGc, CLinuxGui::LSN_C_BORDER );
		::XDrawLine( m_pdDisplay, m_wWindow, m_gcGc, 0, iH - 1, m_iW, iH - 1 );
		for ( size_t I = 0; I < m_vTitles.size(); ++I ) {
			const bool bHot = int( I ) == m_iHot;
			if ( bHot ) {
				CLinuxGui::SetColor( m_pdDisplay, m_gcGc, CLinuxGui::LSN_C_HIGHLIGHT );
				::XFillRectangle( m_pdDisplay, m_wWindow, m_gcGc, m_vTitleX[I], 2, unsigned( m_vTitleW[I] ), unsigned( iH - 4 ) );
			}
			CLinuxGui::SetColor( m_pdDisplay, m_gcGc, bHot ? CLinuxGui::LSN_C_HIGHLIGHT_TEXT : CLinuxGui::LSN_C_TEXT );
			m_pfFont->Draw( m_wWindow, m_gcGc, m_vTitleX[I] + 8, (iH - m_pfFont->Height()) / 2 + m_pfFont->Ascent(), m_vTitles[I] );
		}
	}

	/**
	 * Gets the title at a bar-relative X.
	 *
	 * \param _iX The X position.
	 * \return Returns the index of the title or -1.
	 */
	int CLinuxMenuBar::TitleAt( int _iX ) const {
		for ( size_t I = 0; I < m_vTitleX.size(); ++I ) {
			if ( _iX >= m_vTitleX[I] && _iX < m_vTitleX[I] + m_vTitleW[I] ) { return int( I ); }
		}
		return -1;
	}

	/**
	 * Runs the bar's menus, starting with a title, until a command is selected or the menus close.
	 *
	 * \param _iTitle The title to open first.
	 * \param _fItems Gets the items of a title.
	 * \param _fIdle Called while waiting (draws frames).
	 * \param _fOther Receives events for other windows.
	 * \return Returns the selected command ID or 0.
	 */
	uint32_t CLinuxMenuBar::Run( int _iTitle, const std::function<std::vector<LSN_MENU_ITEM> ( int )> &_fItems,
		const std::function<void ()> &_fIdle, const std::function<void ( XEvent & )> &_fOther ) {
		uint32_t ui32Ret = 0;
		while ( _iTitle >= 0 && _iTitle < int( m_vTitles.size() ) ) {
			m_iHot = _iTitle;
			Draw();
			int iRootX, iRootY;
			CLinuxGui::RootPos( m_pdDisplay, m_wWindow, iRootX, iRootY );
			CLinuxMenus::LSN_BAR bBar;
			bBar.iRootX = iRootX;
			bBar.iRootY = iRootY;
			bBar.iW = m_iW;
			bBar.iH = Height();
			bBar.fTitleAt = [this]( int _iX ) { return TitleAt( _iX ); };
			bBar.iOpen = _iTitle;
			std::vector<LSN_MENU_ITEM> vItems = _fItems( _iTitle );
			int iNext = -1;
			ui32Ret = CLinuxMenus::Track( m_pdDisplay, (*m_pfFont), vItems, iRootX + m_vTitleX[size_t( _iTitle )], iRootY + Height(), _fIdle, _fOther, &bBar, iNext );
			if ( ui32Ret ) { break; }
			_iTitle = iNext;
		}
		m_iHot = -1;
		Draw();
		return ui32Ret;
	}


	// == CLinuxAboutWindow.
	namespace {

		/**
		 * Wraps text to a width (at spaces; paragraphs at '\n').
		 *
		 * \param _fFont The font.
		 * \param _sText The text.
		 * \param _iWidth The maximum width of a line.
		 * \return Returns the lines.
		 */
		std::vector<std::string>							Wrap( const CLinuxFont &_fFont, const std::string &_sText, int _iWidth ) {
			std::vector<std::string> vRet;
			size_t sPara = 0;
			while ( sPara <= _sText.size() ) {
				size_t sParaEnd = _sText.find( '\n', sPara );
				if ( sParaEnd == std::string::npos ) { sParaEnd = _sText.size(); }
				const std::string sLine = _sText.substr( sPara, sParaEnd - sPara );
				if ( sLine.empty() ) {
					if ( sParaEnd < _sText.size() ) { vRet.push_back( std::string() ); }
				}
				size_t sStart = 0;
				while ( sStart < sLine.size() ) {
					size_t sEnd = sStart, sSearch = sStart;
					for ( ;; ) {
						const size_t sSpace = sLine.find( ' ', sSearch );
						const size_t sCand = (sSpace == std::string::npos) ? sLine.size() : sSpace;
						if ( _fFont.TextWidth( sLine.substr( sStart, sCand - sStart ) ) > _iWidth && sEnd > sStart ) { break; }
						sEnd = sCand;
						if ( sSpace == std::string::npos ) { break; }
						sSearch = sSpace + 1;
					}
					vRet.push_back( sLine.substr( sStart, sEnd - sStart ) );
					sStart = sEnd;
					while ( sStart < sLine.size() && sLine[sStart] == ' ' ) { ++sStart; }
				}
				sPara = sParaEnd + 1;
			}
			return vRet;
		}

		/** The About dialog's state. */
		struct LSN_ABOUT {
			/** The display. */
			Display *										pdDisplay = nullptr;
			/** The dialog window. */
			Window											wWindow = 0;
			/** The graphics context. */
			GC												gcGc = nullptr;
			/** The font. */
			const CLinuxFont *								pfFont = nullptr;
			/** The width. */
			int												iW = 0;
			/** The height. */
			int												iH = 0;
			/** The top of the first group. */
			int												iGroup0Y = 0;
			/** The height of the first group. */
			int												iGroup0H = 0;
			/** The top of the second group. */
			int												iGroup1Y = 0;
			/** The height of the second group. */
			int												iGroup1H = 0;
			/** The tops of the lines in the first group. */
			int												iLineY[4] = {};
			/** The top of the Icons8 line. */
			int												iIcons8Y = 0;
			/** The text box. */
			XRectangle										rText = {};
			/** The OK button. */
			XRectangle										rOk = {};
			/** The GitHub link. */
			XRectangle										rGitHub = {};
			/** The Icons8 link. */
			XRectangle										rIcons8 = {};
			/** The wrapped credits. */
			std::vector<std::string>						vLines;
			/** The first visible line of the credits. */
			int												iScroll = 0;
			/** The number of visible lines of credits. */
			int												iVisible = 1;
			/** The height of a line of credits. */
			int												iLineH = 14;
			/** Set while the OK button is held. */
			bool											bOkDown = false;
			/** Set while the scroll thumb is dragged. */
			bool											bDragThumb = false;
			/** The Y at which the thumb drag started. */
			int												iDragY = 0;
			/** The scroll position at which the thumb drag started. */
			int												iDragScroll = 0;
			/** The hand cursor. */
			Cursor											cHand = 0;
			/** Set while the hand cursor is shown. */
			bool											bHand = false;

			/** The width of the scroll bar. */
			static constexpr int							LSN_SCROLL_W = 14;
			/** The margin. */
			static constexpr int							LSN_MARGIN = 10;


			// == Functions.
			/**
			 * Gets the maximum scroll position.
			 *
			 * \return Returns the maximum scroll position.
			 */
			int												MaxScroll() const { return std::max( int( vLines.size() ) - iVisible, 0 ); }

			/**
			 * Sets the scroll position.
			 *
			 * \param _iScroll The new position.
			 */
			void											SetScroll( int _iScroll ) {
				_iScroll = std::clamp( _iScroll, 0, MaxScroll() );
				if ( _iScroll != iScroll ) {
					iScroll = _iScroll;
					DrawText();
				}
			}

			/**
			 * Gets the scroll thumb.
			 *
			 * \return Returns the thumb rectangle.
			 */
			XRectangle										Thumb() const {
				const int iTrackY = rText.y + 1, iTrackH = rText.height - 2;
				const int iTotal = std::max( int( vLines.size() ), 1 );
				const int iThumbH = std::max( iTrackH * std::min( iVisible, iTotal ) / iTotal, 12 );
				const int iThumbY = iTrackY + (MaxScroll() ? (iTrackH - iThumbH) * iScroll / MaxScroll() : 0);
				return XRectangle{ short( rText.x + rText.width - LSN_SCROLL_W - 1 ), short( iThumbY ), static_cast<unsigned short>( LSN_SCROLL_W ), static_cast<unsigned short>( iThumbH ) };
			}

			/**
			 * Determines whether a point is inside a rectangle.
			 *
			 * \param _rRect The rectangle.
			 * \param _iX The X.
			 * \param _iY The Y.
			 * \return Returns true if the point is inside.
			 */
			static bool										In( const XRectangle &_rRect, int _iX, int _iY ) {
				return _iX >= _rRect.x && _iY >= _rRect.y && _iX < _rRect.x + int( _rRect.width ) && _iY < _rRect.y + int( _rRect.height );
			}

			/**
			 * Draws a group box.
			 *
			 * \param _iY The top.
			 * \param _iH The height.
			 * \param _sTitle The title.
			 */
			void											DrawGroup( int _iY, int _iH, const std::string &_sTitle ) {
				const int iX = LSN_MARGIN, iGroupW = iW - LSN_MARGIN * 2;
				const int iLineY = _iY + pfFont->Height() / 2;
				CLinuxGui::SetColor( pdDisplay, gcGc, CLinuxGui::LSN_C_BORDER );
				::XDrawRectangle( pdDisplay, wWindow, gcGc, iX, iLineY, unsigned( iGroupW ), unsigned( _iH - (iLineY - _iY) ) );
				const int iTextW = pfFont->TextWidth( _sTitle );
				CLinuxGui::SetColor( pdDisplay, gcGc, CLinuxGui::LSN_C_FACE );
				::XFillRectangle( pdDisplay, wWindow, gcGc, iX + 6, _iY, unsigned( iTextW + 6 ), unsigned( pfFont->Height() ) );
				CLinuxGui::SetColor( pdDisplay, gcGc, CLinuxGui::LSN_C_TEXT );
				pfFont->Draw( wWindow, gcGc, iX + 9, _iY + pfFont->Ascent(), _sTitle );
			}

			/**
			 * Draws a link.
			 *
			 * \param _rRect The link rectangle.
			 * \param _sText The text.
			 */
			void											DrawLink( const XRectangle &_rRect, const std::string &_sText ) {
				CLinuxGui::SetColor( pdDisplay, gcGc, CLinuxGui::LSN_C_LINK );
				pfFont->Draw( wWindow, gcGc, _rRect.x, _rRect.y + pfFont->Ascent(), _sText );
				::XDrawLine( pdDisplay, wWindow, gcGc, _rRect.x, _rRect.y + pfFont->Ascent() + 2, _rRect.x + int( _rRect.width ) - 1, _rRect.y + pfFont->Ascent() + 2 );
			}

			/**
			 * Draws the credits text box.
			 */
			void											DrawText() {
				CLinuxGui::SetColor( pdDisplay, gcGc, CLinuxGui::LSN_C_LIGHT );
				::XFillRectangle( pdDisplay, wWindow, gcGc, rText.x, rText.y, rText.width, rText.height );
				CLinuxGui::SetColor( pdDisplay, gcGc, CLinuxGui::LSN_C_BORDER );
				::XDrawRectangle( pdDisplay, wWindow, gcGc, rText.x, rText.y, unsigned( rText.width - 1 ), unsigned( rText.height - 1 ) );
				CLinuxGui::SetColor( pdDisplay, gcGc, CLinuxGui::LSN_C_TEXT );
				for ( int I = 0; I < iVisible && iScroll + I < int( vLines.size() ); ++I ) {
					pfFont->Draw( wWindow, gcGc, rText.x + 5, rText.y + 4 + I * iLineH + pfFont->Ascent(), vLines[size_t( iScroll + I )] );
				}
				// The scroll bar.
				const int iBarX = rText.x + rText.width - LSN_SCROLL_W - 1;
				CLinuxGui::SetColor( pdDisplay, gcGc, CLinuxGui::LSN_C_FACE );
				::XFillRectangle( pdDisplay, wWindow, gcGc, iBarX, rText.y + 1, unsigned( LSN_SCROLL_W ), unsigned( rText.height - 2 ) );
				if ( MaxScroll() ) {
					const XRectangle rThumb = Thumb();
					CLinuxGui::SetColor( pdDisplay, gcGc, bDragThumb ? 0x7A7A7A : 0xC2C2C2 );
					::XFillRectangle( pdDisplay, wWindow, gcGc, rThumb.x + 3, rThumb.y + 2, unsigned( rThumb.width - 6 ), unsigned( rThumb.height - 4 ) );
				}
			}

			/**
			 * Draws the OK button.
			 */
			void											DrawOk() {
				CLinuxGui::SetColor( pdDisplay, gcGc, bOkDown ? 0xCCE4F7 : 0xE1E1E1 );
				::XFillRectangle( pdDisplay, wWindow, gcGc, rOk.x, rOk.y, rOk.width, rOk.height );
				CLinuxGui::SetColor( pdDisplay, gcGc, CLinuxGui::LSN_C_HIGHLIGHT );
				::XDrawRectangle( pdDisplay, wWindow, gcGc, rOk.x, rOk.y, unsigned( rOk.width - 1 ), unsigned( rOk.height - 1 ) );
				CLinuxGui::SetColor( pdDisplay, gcGc, CLinuxGui::LSN_C_TEXT );
				const std::string sOk = CPortableStrings::m_pcOk;
				pfFont->Draw( wWindow, gcGc, rOk.x + (int( rOk.width ) - pfFont->TextWidth( sOk )) / 2, rOk.y + (int( rOk.height ) - pfFont->Height()) / 2 + pfFont->Ascent(), sOk );
			}

			/**
			 * Draws the dialog.
			 */
			void											Draw() {
				CLinuxGui::SetColor( pdDisplay, gcGc, CLinuxGui::LSN_C_FACE );
				::XFillRectangle( pdDisplay, wWindow, gcGc, 0, 0, unsigned( iW ), unsigned( iH ) );
				DrawGroup( iGroup0Y, iGroup0H, CPortableStrings::m_pcAboutTitle );
				CLinuxGui::SetColor( pdDisplay, gcGc, CLinuxGui::LSN_C_TEXT );
				const int iTextX = LSN_MARGIN * 2;
				pfFont->Draw( wWindow, gcGc, iTextX, iLineY[0] + pfFont->Ascent(), CPortableStrings::m_pcAboutDesc );
				pfFont->Draw( wWindow, gcGc, iTextX, iLineY[1] + pfFont->Ascent(), CPortableStrings::m_pcAboutCreator );
				pfFont->Draw( wWindow, gcGc, iTextX, iLineY[2] + pfFont->Ascent(), CPortableStrings::m_pcAboutCopyright );
				DrawLink( rGitHub, CPortableStrings::m_pcGitHubUrl );
				DrawGroup( iGroup1Y, iGroup1H, CPortableStrings::m_pcAboutCredits );
				DrawLink( rIcons8, Icons8Text() );
				DrawText();
				DrawOk();
			}

			/**
			 * Gets the Icons8 link text.
			 *
			 * \return Returns the text.
			 */
			static std::string								Icons8Text() {
				return std::string( CPortableStrings::m_pcAboutIcons8 ) + ":  " + CPortableStrings::m_pcIcons8Url;
			}

			/**
			 * Shows the hand cursor over links.
			 *
			 * \param _iX The pointer X.
			 * \param _iY The pointer Y.
			 */
			void											UpdateCursor( int _iX, int _iY ) {
				const bool bOverLink = In( rGitHub, _iX, _iY ) || In( rIcons8, _iX, _iY );
				if ( bOverLink == bHand ) { return; }
				bHand = bOverLink;
				if ( bHand ) { ::XDefineCursor( pdDisplay, wWindow, cHand ); }
				else { ::XUndefineCursor( pdDisplay, wWindow ); }
			}

		};

	}	// namespace

	/**
	 * Shows the dialog and waits until it closes.
	 *
	 * \param _pdDisplay The display.
	 * \param _wParent The parent window.
	 * \param _fFont The font.
	 * \param _fIdle Called while waiting (draws frames).
	 * \param _fOther Receives events for other windows.
	 */
	void CLinuxAboutWindow::Show( Display * _pdDisplay, Window _wParent, const CLinuxFont &_fFont,
		const std::function<void ()> &_fIdle, const std::function<void ( XEvent & )> &_fOther ) {
		LSN_ABOUT aAbout;
		aAbout.pdDisplay = _pdDisplay;
		aAbout.pfFont = &_fFont;
		const int iFontH = _fFont.Height();
		const int iLine = iFontH + 6;
		const int iM = LSN_ABOUT::LSN_MARGIN;

		// Layout (as LSNAboutWindowLayout.cpp:  2 groups, the text box, and OK at the bottom right).
		const int iContentW = std::max( { 440, _fFont.TextWidth( CPortableStrings::m_pcAboutCopyright ), _fFont.TextWidth( CPortableStrings::m_pcAboutDesc ),
			_fFont.TextWidth( LSN_ABOUT::Icons8Text() ) } );
		aAbout.iW = iContentW + iM * 4;
		aAbout.iGroup0Y = iM;
		const int iGroupTop = iFontH + 6;
		for ( int I = 0; I < 4; ++I ) { aAbout.iLineY[I] = aAbout.iGroup0Y + iGroupTop + I * iLine; }
		aAbout.iGroup0H = iGroupTop + 4 * iLine + iM / 2;
		aAbout.rGitHub = XRectangle{ short( iM * 2 ), short( aAbout.iLineY[3] ), static_cast<unsigned short>( _fFont.TextWidth( CPortableStrings::m_pcGitHubUrl ) ), static_cast<unsigned short>( iFontH ) };
		aAbout.iGroup1Y = aAbout.iGroup0Y + aAbout.iGroup0H + iM;
		aAbout.iIcons8Y = aAbout.iGroup1Y + iGroupTop;
		aAbout.rIcons8 = XRectangle{ short( iM * 2 ), short( aAbout.iIcons8Y ), static_cast<unsigned short>( _fFont.TextWidth( LSN_ABOUT::Icons8Text() ) ), static_cast<unsigned short>( iFontH ) };
		aAbout.iLineH = iFontH + 2;
		aAbout.iVisible = 8;
		aAbout.rText = XRectangle{ short( iM * 2 ), short( aAbout.iIcons8Y + iLine ), static_cast<unsigned short>( iContentW ), static_cast<unsigned short>( aAbout.iVisible * aAbout.iLineH + 8 ) };
		aAbout.iGroup1H = (aAbout.rText.y + aAbout.rText.height + iM) - aAbout.iGroup1Y;
		const int iOkW = std::max( 80, _fFont.TextWidth( CPortableStrings::m_pcOk ) + 30 ), iOkH = iFontH + 12;
		aAbout.rOk = XRectangle{ short( aAbout.iW - iM - iOkW ), short( aAbout.iGroup1Y + aAbout.iGroup1H + iM ), static_cast<unsigned short>( iOkW ), static_cast<unsigned short>( iOkH ) };
		aAbout.iH = aAbout.rOk.y + iOkH + iM;
		aAbout.vLines = Wrap( _fFont, CPortableStrings::m_pcAboutCreditsText, int( aAbout.rText.width ) - LSN_ABOUT::LSN_SCROLL_W - 12 );
		while ( aAbout.vLines.size() && aAbout.vLines.back().empty() ) { aAbout.vLines.pop_back(); }

		// Centered over the parent.
		int iParentX = 0, iParentY = 0;
		unsigned int uiParentW = 0, uiParentH = 0;
		{
			Window wRoot;
			int iX, iY;
			unsigned int uiBorder, uiDepth;
			::XGetGeometry( _pdDisplay, _wParent, &wRoot, &iX, &iY, &uiParentW, &uiParentH, &uiBorder, &uiDepth );
			CLinuxGui::RootPos( _pdDisplay, _wParent, iParentX, iParentY );
		}
		const int iScreen = DefaultScreen( _pdDisplay );
		int iX = iParentX + (int( uiParentW ) - aAbout.iW) / 2, iY = iParentY + (int( uiParentH ) - aAbout.iH) / 2;
		iX = std::clamp( iX, 0, std::max( DisplayWidth( _pdDisplay, iScreen ) - aAbout.iW, 0 ) );
		iY = std::clamp( iY, 0, std::max( DisplayHeight( _pdDisplay, iScreen ) - aAbout.iH, 0 ) );

		XSetWindowAttributes swaAttr;
		swaAttr.background_pixel = CLinuxGui::Pixel( DefaultVisual( _pdDisplay, iScreen ), CLinuxGui::LSN_C_FACE );
		swaAttr.event_mask = ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | KeyPressMask | StructureNotifyMask;
		aAbout.wWindow = ::XCreateWindow( _pdDisplay, RootWindow( _pdDisplay, iScreen ), iX, iY, unsigned( aAbout.iW ), unsigned( aAbout.iH ), 0,
			CopyFromParent, InputOutput, CopyFromParent, CWBackPixel | CWEventMask, &swaAttr );
		::Xutf8SetWMProperties( _pdDisplay, aAbout.wWindow, CPortableStrings::m_pcAboutBeesNes, CPortableStrings::m_pcAboutBeesNes, nullptr, 0, nullptr, nullptr, nullptr );
		::XSetTransientForHint( _pdDisplay, aAbout.wWindow, _wParent );
		{
			// A fixed-size dialog.
			XSizeHints * pshHints = ::XAllocSizeHints();
			if ( pshHints ) {
				pshHints->flags = PMinSize | PMaxSize | PPosition;
				pshHints->min_width = pshHints->max_width = aAbout.iW;
				pshHints->min_height = pshHints->max_height = aAbout.iH;
				pshHints->x = iX;
				pshHints->y = iY;
				::XSetWMNormalHints( _pdDisplay, aAbout.wWindow, pshHints );
				::XFree( pshHints );
			}
			Atom aType = ::XInternAtom( _pdDisplay, "_NET_WM_WINDOW_TYPE", False );
			Atom aDialog = ::XInternAtom( _pdDisplay, "_NET_WM_WINDOW_TYPE_DIALOG", False );
			::XChangeProperty( _pdDisplay, aAbout.wWindow, aType, XA_ATOM, 32, PropModeReplace, reinterpret_cast<unsigned char *>(&aDialog), 1 );
		}
		Atom aDelete = ::XInternAtom( _pdDisplay, "WM_DELETE_WINDOW", False );
		::XSetWMProtocols( _pdDisplay, aAbout.wWindow, &aDelete, 1 );
		aAbout.gcGc = ::XCreateGC( _pdDisplay, aAbout.wWindow, 0, nullptr );
		aAbout.cHand = ::XCreateFontCursor( _pdDisplay, XC_hand2 );
		::XMapRaised( _pdDisplay, aAbout.wWindow );

		bool bDone = false;
		while ( !bDone ) {
			while ( !bDone && ::XPending( _pdDisplay ) ) {
				XEvent eEvent;
				::XNextEvent( _pdDisplay, &eEvent );
				if ( eEvent.xany.window != aAbout.wWindow ) {
					// Input to other windows is ignored while the dialog is open (it is modal).
					switch ( eEvent.type ) {
						case KeyPress : {}			LSN_FALLTHROUGH
						case KeyRelease : {}		LSN_FALLTHROUGH
						case ButtonPress : {}		LSN_FALLTHROUGH
						case ButtonRelease : {}		LSN_FALLTHROUGH
						case MotionNotify : { break; }
						case ClientMessage : { break; }
						default : { _fOther( eEvent ); }
					}
					continue;
				}
				switch ( eEvent.type ) {
					case Expose : {
						if ( eEvent.xexpose.count == 0 ) { aAbout.Draw(); }
						break;
					}
					case MapNotify : {
						::XSetInputFocus( _pdDisplay, aAbout.wWindow, RevertToParent, CurrentTime );
						break;
					}
					case ClientMessage : {
						if ( Atom( eEvent.xclient.data.l[0] ) == aDelete ) { bDone = true; }
						break;
					}
					case KeyPress : {
						const KeySym ksKey = ::XLookupKeysym( &eEvent.xkey, 0 );
						switch ( ksKey ) {
							case XK_Escape : {}			LSN_FALLTHROUGH
							case XK_Return : {}			LSN_FALLTHROUGH
							case XK_KP_Enter : {}		LSN_FALLTHROUGH
							case XK_space : { bDone = true; break; }
							case XK_Up : { aAbout.SetScroll( aAbout.iScroll - 1 ); break; }
							case XK_Down : { aAbout.SetScroll( aAbout.iScroll + 1 ); break; }
							case XK_Page_Up : { aAbout.SetScroll( aAbout.iScroll - aAbout.iVisible ); break; }
							case XK_Page_Down : { aAbout.SetScroll( aAbout.iScroll + aAbout.iVisible ); break; }
							default : {}
						}
						break;
					}
					case ButtonPress : {
						const int iBx = eEvent.xbutton.x, iBy = eEvent.xbutton.y;
						if ( eEvent.xbutton.button == Button4 || eEvent.xbutton.button == Button5 ) {
							if ( LSN_ABOUT::In( aAbout.rText, iBx, iBy ) ) {
								aAbout.SetScroll( aAbout.iScroll + (eEvent.xbutton.button == Button4 ? -3 : 3) );
							}
							break;
						}
						if ( eEvent.xbutton.button != Button1 ) { break; }
						if ( LSN_ABOUT::In( aAbout.rOk, iBx, iBy ) ) {
							aAbout.bOkDown = true;
							aAbout.DrawOk();
						}
						else if ( LSN_ABOUT::In( aAbout.rGitHub, iBx, iBy ) ) { OpenUrl( CPortableStrings::m_pcGitHubUrl ); }
						else if ( LSN_ABOUT::In( aAbout.rIcons8, iBx, iBy ) ) { OpenUrl( CPortableStrings::m_pcIcons8Url ); }
						else if ( LSN_ABOUT::In( aAbout.rText, iBx, iBy ) && iBx >= aAbout.rText.x + int( aAbout.rText.width ) - LSN_ABOUT::LSN_SCROLL_W - 1 ) {
							const XRectangle rThumb = aAbout.Thumb();
							if ( LSN_ABOUT::In( rThumb, iBx, iBy ) ) {
								aAbout.bDragThumb = true;
								aAbout.iDragY = iBy;
								aAbout.iDragScroll = aAbout.iScroll;
								aAbout.DrawText();
							}
							else { aAbout.SetScroll( aAbout.iScroll + (iBy < rThumb.y ? -aAbout.iVisible : aAbout.iVisible) ); }
						}
						break;
					}
					case ButtonRelease : {
						if ( eEvent.xbutton.button != Button1 ) { break; }
						if ( aAbout.bOkDown ) {
							aAbout.bOkDown = false;
							aAbout.DrawOk();
							if ( LSN_ABOUT::In( aAbout.rOk, eEvent.xbutton.x, eEvent.xbutton.y ) ) { bDone = true; }
						}
						if ( aAbout.bDragThumb ) {
							aAbout.bDragThumb = false;
							aAbout.DrawText();
						}
						break;
					}
					case MotionNotify : {
						aAbout.UpdateCursor( eEvent.xmotion.x, eEvent.xmotion.y );
						if ( aAbout.bDragThumb && aAbout.MaxScroll() ) {
							const XRectangle rThumb = aAbout.Thumb();
							const int iTrack = std::max( int( aAbout.rText.height ) - 2 - int( rThumb.height ), 1 );
							aAbout.SetScroll( aAbout.iDragScroll + (eEvent.xmotion.y - aAbout.iDragY) * aAbout.MaxScroll() / iTrack );
						}
						break;
					}
					default : {}
				}
			}
			if ( !bDone ) {
				if ( _fIdle ) { _fIdle(); }
				CLinuxGui::WaitForEvents( _pdDisplay, 2 );
			}
		}
		::XFreeCursor( _pdDisplay, aAbout.cHand );
		::XFreeGC( _pdDisplay, aAbout.gcGc );
		::XDestroyWindow( _pdDisplay, aAbout.wWindow );
		::XSetInputFocus( _pdDisplay, _wParent, RevertToParent, CurrentTime );
		::XFlush( _pdDisplay );
	}

	/**
	 * Opens a URL in the default browser (xdg-open).
	 *
	 * \param _pcUrl The URL.
	 */
	void CLinuxAboutWindow::OpenUrl( const char * _pcUrl ) {
		// The URLs are constants (no quoting needed beyond the quotes).
		const std::string sCmd = std::string( "xdg-open \"" ) + _pcUrl + "\" >/dev/null 2>&1 &";
		[[maybe_unused]] int iRet = std::system( sCmd.c_str() );
	}

}	// namespace lsn

#endif	// #ifdef __linux__
