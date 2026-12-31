/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The Linux (X11) front end.  Software rendering through the software filters, OpenAL audio, keyboard and USB controller input.
 *
 * Usage: BeesNES [rom.nes|rom.zip]  (File > Open ROM uses zenity if it is installed).  F11 or Alt+Enter toggles full screen.
 */

#ifdef __linux__

// The BeesNES headers come before Xlib (its DisplayWidth()/DisplayHeight() macros clash with CDisplayClient).
#include "../Input/LSNControllerManager.h"
#include "../Input/LSNKeyboardState.h"
#include "../Portable/LSNPortableEmulator.h"
#include "../Portable/LSNPortableStrings.h"
#include "../Utilities/LSNUtilities.h"
#include "LSNLinuxDialogs.h"
#include "LSNLinuxGui.h"

#include <X11/XKBlib.h>
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>

#include <algorithm>
#include <chrono>
#include <clocale>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <langinfo.h>
#include <spawn.h>
#include <sys/wait.h>
#include <thread>
#include <string>
#include <unistd.h>
#include <vector>

namespace lsn {

	/**
	 * Class CLinuxWindow
	 * \brief The main X11 window:  a menu bar and the emulator's frames.
	 *
	 * Description: The main X11 window:  a menu bar and the emulator's frames, letterboxed.  The window resizes in steps of 1/8 scale, as
	 *	on Windows, and can be made full screen (the menu bar and the mouse cursor are then hidden).
	 */
	class CLinuxWindow {
	public :
		CLinuxWindow() {}
		~CLinuxWindow() {
			DestroyImage();
			if ( m_pdDisplay ) {
				if ( m_wVideo ) { ::XDestroyWindow( m_pdDisplay, m_wVideo ); }
				m_mbBar.Destroy();
				m_fFont.Destroy();
				if ( m_cBlank ) { ::XFreeCursor( m_pdDisplay, m_cBlank ); }
				if ( m_wWindow ) { ::XDestroyWindow( m_pdDisplay, m_wWindow ); }
				::XCloseDisplay( m_pdDisplay );
			}
		}


		// == Functions.
		/**
		 * Creates the window.
		 *
		 * \param _ui32SrcHeight The height of the emulator's frame (DisplayHeight()).
		 * \param _dRatio The display aspect ratio.
		 * \param _dScale The initial scale.
		 * \return Returns true if the window was created.
		 */
		bool											Create( uint32_t _ui32SrcHeight, double _dRatio, double _dScale ) {
			m_pdDisplay = ::XOpenDisplay( nullptr );
			if ( !m_pdDisplay ) { return false; }
			int iScreen = DefaultScreen( m_pdDisplay );
			m_pvVisual = DefaultVisual( m_pdDisplay, iScreen );
			m_iDepth = DefaultDepth( m_pdDisplay, iScreen );
			if ( m_pvVisual->c_class != TrueColor || (m_iDepth != 24 && m_iDepth != 32) ) {
				std::fprintf( stderr, "BeesNES needs a 24- or 32-bit TrueColor display.\n" );
				return false;
			}
			m_fFont.Create( m_pdDisplay );
			m_ui32SrcHeight = std::max( _ui32SrcHeight, 1U );
			m_dRatio = _dRatio > 0.0 ? _dRatio : (4.0 / 3.0);
			m_dScale = CBeesNes::SnapScale( _dScale );

			m_wWindow = ::XCreateSimpleWindow( m_pdDisplay, RootWindow( m_pdDisplay, iScreen ), 0, 0, FinalWidth( m_dScale ), FinalHeight( m_dScale ), 0,
				BlackPixel( m_pdDisplay, iScreen ), BlackPixel( m_pdDisplay, iScreen ) );
			::XSelectInput( m_pdDisplay, m_wWindow, ExposureMask | StructureNotifyMask | KeyPressMask | KeyReleaseMask | ButtonPressMask | FocusChangeMask );
			::XkbSetDetectableAutoRepeat( m_pdDisplay, True, nullptr );
			m_aDeleteWindow = ::XInternAtom( m_pdDisplay, "WM_DELETE_WINDOW", False );
			::XSetWMProtocols( m_pdDisplay, m_wWindow, &m_aDeleteWindow, 1 );
			SetTitle( CPortableStrings::m_pcBeesNes );
			m_gcGc = DefaultGC( m_pdDisplay, iScreen );
			m_mbBar.Create( m_pdDisplay, m_wWindow, &m_fFont, { CPortableStrings::m_pcFile, CPortableStrings::m_pcGame, CPortableStrings::m_pcOptions, CPortableStrings::m_pcTools, CPortableStrings::m_pcHelp } );
			// The window holds the bar above the frame.
			m_ui32ClientW = FinalWidth( m_dScale );
			m_ui32ClientH = FinalHeight( m_dScale ) + BarHeight();
			::XResizeWindow( m_pdDisplay, m_wWindow, m_ui32ClientW, m_ui32ClientH );
			m_mbBar.SetWidth( int( m_ui32ClientW ) );
			SetSizeHints();
			{
				XSetWindowAttributes swaAttr;
				swaAttr.background_pixel = BlackPixel( m_pdDisplay, iScreen );
				m_wVideo = ::XCreateWindow( m_pdDisplay, m_wWindow, 0, int( BarHeight() ), m_ui32ClientW, std::max( m_ui32ClientH - BarHeight(), 1U ), 0,
					CopyFromParent, InputOutput, CopyFromParent, CWBackPixel, &swaAttr );
			}

			// An invisible cursor for full screen.
			Pixmap pBlank = ::XCreatePixmap( m_pdDisplay, m_wWindow, 1, 1, 1 );
			GC gcBlank = ::XCreateGC( m_pdDisplay, pBlank, 0, nullptr );
			::XSetForeground( m_pdDisplay, gcBlank, 0 );
			::XFillRectangle( m_pdDisplay, pBlank, gcBlank, 0, 0, 1, 1 );
			::XFreeGC( m_pdDisplay, gcBlank );
			XColor cBlack = {};
			m_cBlank = ::XCreatePixmapCursor( m_pdDisplay, pBlank, pBlank, &cBlack, &cBlack, 0, 0 );
			::XFreePixmap( m_pdDisplay, pBlank );

			::XMapWindow( m_pdDisplay, m_wWindow );
			return true;
		}

		/**
		 * Sets the window title.
		 *
		 * \param _sTitle The window title (UTF-8).
		 */
		void											SetTitle( const std::string &_sTitle ) {
			::Xutf8SetWMProperties( m_pdDisplay, m_wWindow, _sTitle.c_str(), _sTitle.c_str(), nullptr, 0, nullptr, nullptr, nullptr );
		}

		/**
		 * Sets the size of the emulator's frame (after a ROM loads).
		 *
		 * \param _ui32SrcHeight The height of the emulator's frame (DisplayHeight()).
		 * \param _dRatio The display aspect ratio.
		 */
		void											SetSource( uint32_t _ui32SrcHeight, double _dRatio ) {
			m_ui32SrcHeight = std::max( _ui32SrcHeight, 1U );
			m_dRatio = _dRatio > 0.0 ? _dRatio : (4.0 / 3.0);
			if ( !m_bFullScreen ) {
				SetSizeHints();
				SetScale( m_dScale );
			}
		}

		/**
		 * Sets the scale and resizes the window (the Video Size menu).  In full screen, the scale is used when full screen ends.
		 *
		 * \param _dScale The new scale.
		 */
		void											SetScale( double _dScale ) {
			m_dScale = CBeesNes::SnapScale( _dScale );
			if ( m_bFullScreen ) { return; }
			const uint32_t ui32W = FinalWidth( m_dScale ), ui32H = FinalHeight( m_dScale ) + BarHeight();
			if ( ui32W != m_ui32ClientW || ui32H != m_ui32ClientH ) {
				::XResizeWindow( m_pdDisplay, m_wWindow, ui32W, ui32H );
			}
		}

		/**
		 * Enters or leaves full screen (the menu bar and the mouse cursor are hidden in full screen).
		 *
		 * \param _bFullScreen If true, the window becomes full screen.
		 */
		void											SetFullScreen( bool _bFullScreen ) {
			if ( _bFullScreen == m_bFullScreen ) { return; }
			m_bFullScreen = _bFullScreen;
			m_mbBar.Show( !_bFullScreen );
			if ( _bFullScreen ) {
				::XDefineCursor( m_pdDisplay, m_wWindow, m_cBlank );
				SetSizeHints();
			}
			else { ::XUndefineCursor( m_pdDisplay, m_wWindow ); }

			if ( HaveWindowManager() ) {
				XEvent eEvent = {};
				eEvent.xclient.type = ClientMessage;
				eEvent.xclient.window = m_wWindow;
				eEvent.xclient.message_type = ::XInternAtom( m_pdDisplay, "_NET_WM_STATE", False );
				eEvent.xclient.format = 32;
				eEvent.xclient.data.l[0] = _bFullScreen ? 1 : 0;		// _NET_WM_STATE_ADD/_REMOVE.
				eEvent.xclient.data.l[1] = long( ::XInternAtom( m_pdDisplay, "_NET_WM_STATE_FULLSCREEN", False ) );
				eEvent.xclient.data.l[3] = 1;
				::XSendEvent( m_pdDisplay, DefaultRootWindow( m_pdDisplay ), False, SubstructureRedirectMask | SubstructureNotifyMask, &eEvent );
			}
			else if ( _bFullScreen ) {
				const int iScreen = DefaultScreen( m_pdDisplay );
				::XMoveResizeWindow( m_pdDisplay, m_wWindow, 0, 0, unsigned( DisplayWidth( m_pdDisplay, iScreen ) ), unsigned( DisplayHeight( m_pdDisplay, iScreen ) ) );
			}
			if ( !_bFullScreen ) {
				SetSizeHints();
				const uint32_t ui32W = FinalWidth( m_dScale ), ui32H = FinalHeight( m_dScale ) + BarHeight();
				::XResizeWindow( m_pdDisplay, m_wWindow, ui32W, ui32H );
			}
			m_bDirty = true;
			::XFlush( m_pdDisplay );
		}

		/**
		 * Handles a window event (resizing, focus, and exposure).
		 *
		 * \param _eEvent The event.
		 */
		void											HandleEvent( const XEvent &_eEvent ) {
			if ( _eEvent.xany.window == m_mbBar.Wnd() ) {
				if ( _eEvent.type == Expose && _eEvent.xexpose.count == 0 ) { m_mbBar.Draw(); }
				return;
			}
			if ( _eEvent.xany.window != m_wWindow ) { return; }
			switch ( _eEvent.type ) {
				case Expose : {
					m_bDirty = true;
					break;
				}
				case ConfigureNotify : {
					uint32_t ui32W = uint32_t( std::max( _eEvent.xconfigure.width, 1 ) );
					uint32_t ui32H = uint32_t( std::max( _eEvent.xconfigure.height, 1 ) );
					if ( ui32W != m_ui32ClientW || ui32H != m_ui32ClientH ) {
						if ( m_bFullScreen ) {
							m_ui32ClientW = ui32W;
							m_ui32ClientH = ui32H;
							m_bDirty = true;
						}
						else { Snap( ui32W, ui32H ); }
						m_mbBar.SetWidth( int( m_ui32ClientW ) );
					}
					break;
				}
				case FocusIn : {
					m_bFocused = true;
					break;
				}
				case FocusOut : {
					m_bFocused = false;
					break;
				}
				default : {}
			}
		}

		/**
		 * Gets the area in which the frame is drawn (letterboxed below the menu bar).
		 *
		 * \param _ui32X Receives the left.
		 * \param _ui32Y Receives the top.
		 * \param _ui32W Receives the width.
		 * \param _ui32H Receives the height.
		 */
		void											FrameRect( uint32_t &_ui32X, uint32_t &_ui32Y, uint32_t &_ui32W, uint32_t &_ui32H ) const {
			const uint32_t ui32Bar = BarHeight();
			const uint32_t ui32AreaH = m_ui32ClientH > ui32Bar ? (m_ui32ClientH - ui32Bar) : 1;
			_ui32W = m_ui32ClientW;
			_ui32H = uint32_t( std::round( m_ui32ClientW / m_dRatio ) );
			if ( _ui32H > ui32AreaH ) {
				_ui32H = ui32AreaH;
				_ui32W = std::min( m_ui32ClientW, uint32_t( std::round( ui32AreaH * m_dRatio ) ) );
			}
			_ui32W = std::max( _ui32W, 1U );
			_ui32H = std::max( _ui32H, 1U );
			_ui32X = (m_ui32ClientW - _ui32W) / 2;
			_ui32Y = ui32Bar + (ui32AreaH - _ui32H) / 2;
		}

		/**
		 * Draws a frame (already scaled to FrameRect()) or black if there is none.
		 *
		 * \param _pui32Src The BGRA pixels or nullptr.
		 * \param _ui32SrcW The width of the pixels.
		 * \param _ui32SrcH The height of the pixels.
		 */
		void											Draw( const uint32_t * _pui32Src, uint32_t _ui32SrcW, uint32_t _ui32SrcH ) {
			const uint32_t ui32Bar = BarHeight();
			const uint32_t ui32AreaW = m_ui32ClientW, ui32AreaH = m_ui32ClientH > ui32Bar ? (m_ui32ClientH - ui32Bar) : 1;
			if ( !m_piImage || uint32_t( m_piImage->width ) != ui32AreaW || uint32_t( m_piImage->height ) != ui32AreaH ) {
				if ( !CreateImage( ui32AreaW, ui32AreaH ) ) { return; }
			}
			uint32_t ui32X, ui32Y, ui32W, ui32H;
			FrameRect( ui32X, ui32Y, ui32W, ui32H );
			ui32Y -= ui32Bar;
			const size_t sStride = size_t( m_piImage->bytes_per_line ) / sizeof( uint32_t );
			uint32_t * pui32Dst = reinterpret_cast<uint32_t *>(m_piImage->data);
			if ( !_pui32Src || _ui32SrcW != ui32W || _ui32SrcH != ui32H || ui32W != ui32AreaW || ui32H != ui32AreaH ) {
				std::memset( pui32Dst, 0, size_t( m_piImage->bytes_per_line ) * ui32AreaH );
			}
			if ( _pui32Src && _ui32SrcW == ui32W && _ui32SrcH == ui32H ) {
				for ( uint32_t Y = 0; Y < ui32H; ++Y ) {
					std::memcpy( pui32Dst + (ui32Y + Y) * sStride + ui32X, _pui32Src + size_t( Y ) * _ui32SrcW, size_t( _ui32SrcW ) * sizeof( uint32_t ) );
				}
			}
			::XPutImage( m_pdDisplay, m_wWindow, m_gcGc, m_piImage, 0, 0, 0, int( ui32Bar ), ui32AreaW, ui32AreaH );
			::XFlush( m_pdDisplay );
			m_bDirty = false;
		}

		/**
		 * Shows or hides the child window into which the Vulkan (GPU) filters present, and keeps it covering the area below the menu bar.
		 *
		 * \param _bVisible True to show the window.
		 * \param _ui32W Receives the width of the window.
		 * \param _ui32H Receives the height of the window.
		 */
		void											ShowVideo( bool _bVisible, uint32_t &_ui32W, uint32_t &_ui32H ) {
			const uint32_t ui32Bar = BarHeight();
			_ui32W = std::max( m_ui32ClientW, 1U );
			_ui32H = m_ui32ClientH > ui32Bar ? (m_ui32ClientH - ui32Bar) : 1U;
			if ( !m_wVideo ) { return; }
			if ( _bVisible ) {
				if ( _ui32W != m_ui32VideoW || _ui32H != m_ui32VideoH || ui32Bar != m_ui32VideoY ) {
					::XMoveResizeWindow( m_pdDisplay, m_wVideo, 0, int( ui32Bar ), _ui32W, _ui32H );
					m_ui32VideoW = _ui32W;
					m_ui32VideoH = _ui32H;
					m_ui32VideoY = ui32Bar;
				}
				if ( !m_bVideoMapped ) {
					::XMapWindow( m_pdDisplay, m_wVideo );
					m_bVideoMapped = true;
				}
			}
			else if ( m_bVideoMapped ) {
				::XUnmapWindow( m_pdDisplay, m_wVideo );
				m_bVideoMapped = false;
				m_bDirty = true;
			}
			::XFlush( m_pdDisplay );
		}

		/**
		 * Gets the child window into which the Vulkan (GPU) filters present.
		 *
		 * \return Returns the window.
		 */
		inline Window									VideoWnd() const { return m_wVideo; }

		/**
		 * Gets the top of the area below the menu bar (the height of the menu bar, or 0 in full screen).
		 *
		 * \return Returns the top of the frame area.
		 */
		inline uint32_t									FrameTop() const { return BarHeight(); }

		/**
		 * Determines whether the window needs to be redrawn even without a new frame.
		 *
		 * \return Returns true if the window needs to be redrawn.
		 */
		inline bool										Dirty() const { return m_bDirty; }

		/**
		 * Determines whether the window has the keyboard focus.
		 *
		 * \return Returns true if the window has the focus.
		 */
		inline bool										Focused() const { return m_bFocused; }

		/**
		 * Determines whether the window is full screen.
		 *
		 * \return Returns true if the window is full screen.
		 */
		inline bool										FullScreen() const { return m_bFullScreen; }

		/**
		 * Gets the current (snapped) scale.
		 *
		 * \return Returns the current scale.
		 */
		inline double									Scale() const { return m_dScale; }

		/**
		 * Gets the display.
		 *
		 * \return Returns the display.
		 */
		inline Display *								Disp() const { return m_pdDisplay; }

		/**
		 * Gets the window.
		 *
		 * \return Returns the window.
		 */
		inline Window									Wnd() const { return m_wWindow; }

		/**
		 * Gets the font.
		 *
		 * \return Returns the font.
		 */
		inline const CLinuxFont &						Font() const { return m_fFont; }

		/**
		 * Gets the menu bar.
		 *
		 * \return Returns the menu bar.
		 */
		inline CLinuxMenuBar &							Bar() { return m_mbBar; }

		/**
		 * Gets the window-close message atom.
		 *
		 * \return Returns the WM_DELETE_WINDOW atom.
		 */
		inline Atom										DeleteAtom() const { return m_aDeleteWindow; }

		/**
		 * Gets the frame width for a scale (as CMainWindow::FinalWidth() on Windows).
		 *
		 * \param _dScale The scale.
		 * \return Returns the frame width.
		 */
		uint32_t										FinalWidth( double _dScale ) const {
			return std::max( uint32_t( std::round( m_ui32SrcHeight * _dScale * m_dRatio ) ), 1U );
		}

		/**
		 * Gets the frame height for a scale (as CMainWindow::FinalHeight() on Windows).
		 *
		 * \param _dScale The scale.
		 * \return Returns the frame height.
		 */
		uint32_t										FinalHeight( double _dScale ) const {
			return std::max( uint32_t( std::round( m_ui32SrcHeight * _dScale ) ), 1U );
		}


	protected :
		// == Members.
		/** The X display. */
		Display *										m_pdDisplay = nullptr;
		/** The visual. */
		Visual *										m_pvVisual = nullptr;
		/** The window. */
		Window											m_wWindow = 0;
		/** The child window into which the Vulkan (GPU) filters present. */
		Window											m_wVideo = 0;
		/** The width of m_wVideo. */
		uint32_t										m_ui32VideoW = 0;
		/** The height of m_wVideo. */
		uint32_t										m_ui32VideoH = 0;
		/** The top of m_wVideo. */
		uint32_t										m_ui32VideoY = 0;
		/** Set while m_wVideo is shown. */
		bool											m_bVideoMapped = false;
		/** The graphics context. */
		GC												m_gcGc = nullptr;
		/** The window-close message atom. */
		Atom											m_aDeleteWindow = 0;
		/** The frame-area back buffer. */
		XImage *										m_piImage = nullptr;
		/** The invisible cursor (full screen). */
		Cursor											m_cBlank = 0;
		/** The UI font. */
		CLinuxFont										m_fFont;
		/** The menu bar. */
		CLinuxMenuBar									m_mbBar;
		/** The display depth. */
		int												m_iDepth = 24;
		/** The client width. */
		uint32_t										m_ui32ClientW = 0;
		/** The client height (including the menu bar). */
		uint32_t										m_ui32ClientH = 0;
		/** The emulator's frame height. */
		uint32_t										m_ui32SrcHeight = 240;
		/** The display aspect ratio. */
		double											m_dRatio = 4.0 / 3.0;
		/** The current scale. */
		double											m_dScale = 3.0;
		/** Set when the window must be redrawn. */
		bool											m_bDirty = true;
		/** Set while the window has the focus. */
		bool											m_bFocused = true;
		/** Set while the window is full screen. */
		bool											m_bFullScreen = false;


		// == Functions.
		/**
		 * Gets the height of the menu bar (0 in full screen).
		 *
		 * \return Returns the height of the menu bar.
		 */
		uint32_t										BarHeight() const { return m_bFullScreen ? 0 : uint32_t( m_mbBar.Height() ); }

		/**
		 * Determines whether an EWMH window manager is running.
		 *
		 * \return Returns true if a window manager supports _NET_WM_STATE.
		 */
		bool											HaveWindowManager() const {
			Atom aCheck = ::XInternAtom( m_pdDisplay, "_NET_SUPPORTING_WM_CHECK", True );
			if ( aCheck == None ) { return false; }
			Atom aType;
			int iFormat;
			unsigned long ulItems, ulAfter;
			unsigned char * pucData = nullptr;
			bool bRet = false;
			if ( ::XGetWindowProperty( m_pdDisplay, DefaultRootWindow( m_pdDisplay ), aCheck, 0, 1, False, XA_WINDOW, &aType, &iFormat, &ulItems, &ulAfter, &pucData ) == Success ) {
				bRet = pucData && ulItems;
			}
			if ( pucData ) { ::XFree( pucData ); }
			return bRet;
		}

		/**
		 * Tells the window manager to resize in steps of 1/8 scale at a fixed aspect ratio (the menu bar is the base size).  In full screen,
		 *	only a minimum size is set.
		 */
		void											SetSizeHints() {
			XSizeHints * pshHints = ::XAllocSizeHints();
			if ( !pshHints ) { return; }
			const int iBar = int( BarHeight() );
			pshHints->flags = PMinSize;
			pshHints->min_width = int( FinalWidth( 1.0 / CBeesNes::LSN_SCALE_STEPS ) );
			pshHints->min_height = int( FinalHeight( 1.0 / CBeesNes::LSN_SCALE_STEPS ) ) + iBar;
			if ( !m_bFullScreen ) {
				pshHints->flags |= PResizeInc | PAspect | PBaseSize;
				pshHints->base_width = 0;
				pshHints->base_height = iBar;
				// Window managers want whole-pixel increments; the height step is exact and Snap() corrects the width.
				pshHints->width_inc = std::max( int( std::round( FinalWidth( 1.0 ) / CBeesNes::LSN_SCALE_STEPS ) ), 1 );
				pshHints->height_inc = std::max( int( std::round( FinalHeight( 1.0 ) / CBeesNes::LSN_SCALE_STEPS ) ), 1 );
				pshHints->min_aspect.x = pshHints->max_aspect.x = int( FinalWidth( 1.0 ) );
				pshHints->min_aspect.y = pshHints->max_aspect.y = int( FinalHeight( 1.0 ) );
			}
			::XSetWMNormalHints( m_pdDisplay, m_wWindow, pshHints );
			::XFree( pshHints );
		}

		/**
		 * Snaps a new client size to the nearest scale step (as CMainWindow::Sizing() on Windows) and resizes the window if needed.
		 *
		 * \param _ui32W The new client width.
		 * \param _ui32H The new client height (including the menu bar).
		 */
		void											Snap( uint32_t _ui32W, uint32_t _ui32H ) {
			const uint32_t ui32Bar = BarHeight();
			const double dFrameH = double( _ui32H > ui32Bar ? (_ui32H - ui32Bar) : 1 );
			const double dOldFrameH = double( m_ui32ClientH > ui32Bar ? (m_ui32ClientH - ui32Bar) : 1 );
			// Use whichever dimension changed more (dragging a horizontal edge sets the height, a vertical edge the width).
			const double dScaleH = dFrameH / FinalHeight( 1.0 );
			const double dScaleW = double( _ui32W ) / FinalWidth( 1.0 );
			const double dChangeH = std::fabs( dFrameH - dOldFrameH ) / FinalHeight( 1.0 );
			const double dChangeW = std::fabs( double( _ui32W ) - double( m_ui32ClientW ) ) / FinalWidth( 1.0 );
			m_dScale = CBeesNes::SnapScale( dChangeH >= dChangeW ? dScaleH : dScaleW );

			m_ui32ClientW = _ui32W;
			m_ui32ClientH = _ui32H;
			m_bDirty = true;
			const uint32_t ui32W = FinalWidth( m_dScale ), ui32H = FinalHeight( m_dScale ) + ui32Bar;
			if ( ui32W != _ui32W || ui32H != _ui32H ) {
				::XResizeWindow( m_pdDisplay, m_wWindow, ui32W, ui32H );
			}
		}

		/**
		 * Creates the frame-area XImage.
		 *
		 * \param _ui32W The width.
		 * \param _ui32H The height.
		 * \return Returns true if the image was created.
		 */
		bool											CreateImage( uint32_t _ui32W, uint32_t _ui32H ) {
			DestroyImage();
			char * pcData = static_cast<char *>(std::calloc( size_t( _ui32W ) * _ui32H, sizeof( uint32_t ) ));
			if ( !pcData ) { return false; }
			m_piImage = ::XCreateImage( m_pdDisplay, m_pvVisual, unsigned( m_iDepth ), ZPixmap, 0, pcData, _ui32W, _ui32H, 32, 0 );
			if ( !m_piImage ) {
				std::free( pcData );
				return false;
			}
			return true;
		}

		/**
		 * Destroys the XImage (and its pixels).
		 */
		void											DestroyImage() {
			if ( m_piImage ) {
				XDestroyImage( m_piImage );
				m_piImage = nullptr;
			}
		}
	};

	/**
	 * Gets the folder containing the executable.
	 *
	 * \return Returns the folder containing the executable.
	 */
	static std::filesystem::path						ExeFolder() {
		std::error_code ecError;
		std::filesystem::path pExe = std::filesystem::read_symlink( "/proc/self/exe", ecError );
		return ecError ? std::filesystem::current_path( ecError ) : pExe.parent_path();
	}

	/**
	 * Finds the folder containing Palettes/ and Database/.
	 *
	 * \return Returns the resource folder.
	 */
	static std::filesystem::path						ResFolder() {
		std::error_code ecError;
		std::filesystem::path pExe = ExeFolder();
		if ( std::filesystem::exists( pExe / "Palettes", ecError ) && std::filesystem::exists( pExe / "Database", ecError ) ) { return pExe; }
#ifdef LSN_SOURCE_DIR
		if ( std::filesystem::exists( std::filesystem::path( LSN_SOURCE_DIR ) / "Database", ecError ) ) { return std::filesystem::path( LSN_SOURCE_DIR ); }
#endif	// #ifdef LSN_SOURCE_DIR
		return pExe;
	}

	/**
	 * Gets a folder from an XDG environment variable, falling back to a folder under $HOME.
	 *
	 * \param _pcVar The XDG variable.
	 * \param _pcHomeSub The folder under $HOME to use if the variable is not set.
	 * \return Returns the BeesNES folder within it.
	 */
	static std::filesystem::path						XdgFolder( const char * _pcVar, const char * _pcHomeSub ) {
		const char * pcXdg = std::getenv( _pcVar );
		if ( pcXdg && (*pcXdg) ) { return std::filesystem::path( pcXdg ) / "BeesNES"; }
		const char * pcHome = std::getenv( "HOME" );
		if ( pcHome && (*pcHome) ) { return std::filesystem::path( pcHome ) / _pcHomeSub / "BeesNES"; }
		return ExeFolder();
	}

	/**
	 * Escapes a string for use inside double quotes in a shell command.
	 *
	 * \param _sText The text to escape.
	 * \return Returns the escaped text.
	 */
	static std::string									ShellQuote( const std::string &_sText ) {
		std::string sRet = "\"";
		for ( char cThis : _sText ) {
			if ( cThis == '"' || cThis == '\\' || cThis == '$' || cThis == '`' ) { sRet += '\\'; }
			sRet += cThis;
		}
		return sRet + "\"";
	}

	/**
	 * Runs a command and returns its first line of output.
	 *
	 * \param _sCmd The command.
	 * \return Returns the first line of output, or an empty string.
	 */
	static std::string									RunForLine( const std::string &_sCmd ) {
		FILE * pfPipe = ::popen( _sCmd.c_str(), "r" );
		if ( !pfPipe ) { return std::string(); }
		std::string sRet;
		char szBuffer[1024];
		while ( std::fgets( szBuffer, sizeof( szBuffer ), pfPipe ) ) { sRet += szBuffer; }
		::pclose( pfPipe );
		size_t sEnd = sRet.find( '\n' );
		if ( sEnd != std::string::npos ) { sRet.resize( sEnd ); }
		while ( sRet.size() && sRet.back() == '\r' ) { sRet.pop_back(); }
		return sRet;
	}

	/**
	 * Converts UTF-16 to a UTF-8 std::string.
	 *
	 * \param _u16Text The text.
	 * \return Returns the UTF-8 text.
	 */
	static std::string									ToUtf8( const std::u16string &_u16Text ) {
		std::u8string u8Tmp = CUtilities::Utf16ToUtf8( _u16Text.c_str() );
		return std::string( u8Tmp.begin(), u8Tmp.end() );
	}

	/**
	 * Converts a UTF-8 path to a std::filesystem::path.
	 *
	 * \param _sPath The UTF-8 path.
	 * \return Returns the path.
	 */
	static std::filesystem::path						PathFromUtf8( const std::string &_sPath ) {
		return std::filesystem::path( std::u8string( _sPath.begin(), _sPath.end() ) );
	}

	/**
	 * Asks for a ROM with zenity, if it is installed.
	 *
	 * \param _pStartFolder The folder in which to start.
	 * \return Returns the selected path or an empty string.
	 */
	static std::string									AskForRom( const std::filesystem::path &_pStartFolder ) {
		if ( ::system( "command -v zenity >/dev/null 2>&1" ) != 0 ) {
			std::fprintf( stderr, "Install zenity to open ROMs from the menu, or pass a ROM on the command line.\n" );
			return std::string();
		}
		std::string sCmd = "zenity --file-selection --title=" + ShellQuote( CPortableStrings::m_pcOpenRom ) +
			" --file-filter=" + ShellQuote( std::string( CPortableStrings::m_pcNesRoms ) + " | *.nes *.NES *.zip *.ZIP" );
		if ( !_pStartFolder.empty() ) {
			sCmd += " --filename=" + ShellQuote( (_pStartFolder / "").string() );
		}
		return RunForLine( sCmd + " 2>/dev/null" );
	}

	/**
	 * Asks for a file with zenity.
	 *
	 * \param _sTitle The UTF-8 title.
	 * \param _sFilter The UTF-8 name of the file filter.
	 * \param _sPatterns The patterns of the filter, separated by spaces.
	 * \param _sFolder The UTF-8 folder in which to start.
	 * \param _sName The UTF-8 default file name.
	 * \param _bSave True to ask for a file to save (confirming overwrites), false for a file to open.
	 * \return Returns the UTF-8 path chosen, or an empty string if cancelled or zenity is not installed.
	 */
	static std::string									AskForFile( const std::string &_sTitle, const std::string &_sFilter, const std::string &_sPatterns, const std::string &_sFolder,
		const std::string &_sName, bool _bSave ) {
		if ( ::system( "command -v zenity >/dev/null 2>&1" ) != 0 ) { return std::string(); }
		std::string sCmd = std::string( "zenity --file-selection" ) + (_bSave ? " --save --confirm-overwrite" : "") + " --title=" + ShellQuote( _sTitle ) +
			" --file-filter=" + ShellQuote( _sFilter + " | " + _sPatterns );
		if ( _sFolder.size() || _sName.size() ) { sCmd += " --filename=" + ShellQuote( (_sFolder.size() ? _sFolder + "/" : std::string()) + _sName ); }
		return RunForLine( sCmd + " 2>/dev/null" );
	}

	/**
	 * Asks for any number of files to open with zenity.
	 *
	 * \param _sTitle The UTF-8 title.
	 * \param _sFilter The UTF-8 name of the filter.
	 * \param _sPatterns The patterns of the filter, separated by spaces.
	 * \param _sFolder The UTF-8 starting folder.
	 * \return Returns the UTF-8 paths of the chosen files, or an empty vector.
	 */
	static std::vector<std::string>						AskForFiles( const std::string &_sTitle, const std::string &_sFilter, const std::string &_sPatterns, const std::string &_sFolder ) {
		std::vector<std::string> vRet;
		if ( ::system( "command -v zenity >/dev/null 2>&1" ) != 0 ) { return vRet; }
		std::string sCmd = "zenity --file-selection --multiple --separator=" + ShellQuote( "\n" ) + " --title=" + ShellQuote( _sTitle ) +
			" --file-filter=" + ShellQuote( _sFilter + " | " + _sPatterns );
		if ( _sFolder.size() ) { sCmd += " --filename=" + ShellQuote( _sFolder + "/" ); }
		sCmd += " 2>/dev/null";
		FILE * pfPipe = ::popen( sCmd.c_str(), "r" );
		if ( !pfPipe ) { return vRet; }
		std::string sOut;
		char szBuffer[1024];
		while ( std::fgets( szBuffer, sizeof( szBuffer ), pfPipe ) ) { sOut += szBuffer; }
		::pclose( pfPipe );
		size_t sStart = 0;
		while ( sStart < sOut.size() ) {
			size_t sEnd = sOut.find( '\n', sStart );
			if ( sEnd == std::string::npos ) { sEnd = sOut.size(); }
			std::string sLine = sOut.substr( sStart, sEnd - sStart );
			while ( sLine.size() && sLine.back() == '\r' ) { sLine.pop_back(); }
			if ( sLine.size() ) { vRet.push_back( sLine ); }
			sStart = sEnd + 1;
		}
		return vRet;
	}

	/**
	 * Asks for a folder with zenity.
	 *
	 * \param _sTitle The UTF-8 title.
	 * \param _sFolder The UTF-8 folder in which to start.
	 * \return Returns the UTF-8 folder chosen, or an empty string if cancelled or zenity is not installed.
	 */
	static std::string									AskForFolder( const std::string &_sTitle, const std::string &_sFolder ) {
		if ( ::system( "command -v zenity >/dev/null 2>&1" ) != 0 ) { return std::string(); }
		std::string sCmd = "zenity --file-selection --directory --title=" + ShellQuote( _sTitle );
		if ( _sFolder.size() ) { sCmd += " --filename=" + ShellQuote( _sFolder + "/" ); }
		return RunForLine( sCmd + " 2>/dev/null" );
	}

	/**
	 * Asks for a WAV file to save with zenity.
	 *
	 * \param _sFolder The UTF-8 folder in which to start.
	 * \return Returns the UTF-8 path chosen, or an empty string if cancelled or zenity is not installed.
	 */
	static std::string									AskForWav( const std::string &_sFolder ) {
		if ( ::system( "command -v zenity >/dev/null 2>&1" ) != 0 ) { return std::string(); }
		std::string sCmd = "zenity --file-selection --save --confirm-overwrite --title=" + ShellQuote( CPortableStrings::m_pcAudioOptions ) +
			" --file-filter=" + ShellQuote( std::string( CPortableStrings::m_pcAoWavFiles ) + " | *.wav *.WAV" );
		if ( _sFolder.size() ) { sCmd += " --filename=" + ShellQuote( _sFolder + "/" ); }
		return RunForLine( sCmd + " 2>/dev/null" );
	}

	/**
	 * Asks which ROM to load from a ZIP file (zenity), or picks the first if zenity is not installed.
	 *
	 * \param _vRoms The ROMs in the ZIP file.
	 * \return Returns the selected entry or an empty string if canceled.
	 */
	static std::u16string								AskForZipEntry( const std::vector<std::u16string> &_vRoms ) {
		if ( _vRoms.size() == 1 ) { return _vRoms[0]; }
		std::string sCmd = "zenity --list --title=" + ShellQuote( CPortableStrings::m_pcSelectRom ) + " --text=" + ShellQuote( CPortableStrings::m_pcZipMultipleRoms ) +
			" --column=ROM --hide-header";
		for ( const auto & aThis : _vRoms ) {
			sCmd += " " + ShellQuote( ToUtf8( aThis ) );
		}
		std::string sRet = RunForLine( sCmd + " 2>/dev/null" );
		if ( sRet.empty() ) {
			if ( ::system( "command -v zenity >/dev/null 2>&1" ) != 0 ) {
				std::fprintf( stderr, "The ZIP file contains more than 1 ROM; loading the first (install zenity to choose).\n" );
				return _vRoms[0];
			}
			return std::u16string();		// Canceled.
		}
		return std::filesystem::path( std::u8string( sRet.begin(), sRet.end() ) ).u16string();
	}


	/**
	 * Class CLinuxApp
	 * \brief The Linux application:  the emulator, the settings, the main window, and the menus.
	 *
	 * Description: The Linux application:  the emulator, the settings, the main window, and the menus.
	 */
	class CLinuxApp {
	public :
		// == Enumerations.
		/** Menu command IDs. */
		enum LSN_COMMANDS : uint32_t {
			LSN_C_OPEN										= 1,								/**< File > Open ROM. */
			LSN_C_CLEAR_RECENT,																	/**< File > Open Recent > Clear Menu. */
			LSN_C_QUIT,																			/**< File > Quit. */
			LSN_C_FULL_SCREEN,																	/**< Options > Full Screen. */
			LSN_C_ABOUT,																		/**< Help > About. */
			LSN_C_PAUSE,																		/**< Game > Pause. */
			LSN_C_RESET,																		/**< Game > Reset. */
			LSN_C_POWER_CYCLE,																	/**< Game > Power Cycle. */
			LSN_C_RELOAD_ROM,																	/**< Game > Reload ROM. */
			LSN_C_POWER_OFF,																	/**< Game > Power Off. */
			LSN_C_INPUT,																		/**< Options > Input. */
			LSN_C_AUDIO,																		/**< Options > Audio. */
			LSN_C_VIDEO,																		/**< Options > Video. */
			LSN_C_PATCH,																		/**< Tools > Patch. */
			LSN_C_WAV_EDITOR,																	/**< Tools > WAV Editor. */
			LSN_C_CHEATS,																		/**< Tools > Cheats. */
			LSN_C_RECORD,																		/**< Tools > Record Video > Record (or Stop Recording). */
			LSN_C_RECORDING_SETTINGS,															/**< Tools > Record Video > Recording Settings. */
			LSN_C_SCREENSHOT,																	/**< Tools > Take Screenshot. */
			LSN_C_EXPORT_SIGNAL,																/**< Tools > Export PPU Signal. */
			LSN_C_OPEN_MOVIES_FOLDER,															/**< Tools > Record Video > Open Movies Folder. */
			LSN_C_OPEN_SCREENSHOTS_FOLDER,														/**< Tools > Screenshot > Open Screenshots Folder. */
			LSN_C_OPEN_SIGNALS_FOLDER,															/**< Tools > PPU Signal > Open Signals Folder. */
			LSN_C_OPEN_DATA_FOLDER,																/**< Tools > Open BeesNES Folder. */
			LSN_C_PLAY_INPUT_MOVIE,																/**< Tools > Input Playback > Play Input Movie. */
			LSN_C_STOP_INPUT_MOVIE,																/**< Tools > Input Playback > Stop Playback. */
			LSN_C_FIND_MOVIES,																	/**< Tools > Input Playback > Find Movies on TASVideos. */
			LSN_C_SIZE_BASE									= 100,								/**< Options > Video Size (+ the index into m_siSizes). */
			LSN_C_FILTER_BASE								= 200,								/**< Options > Video Filter (+ the filter). */
			LSN_C_RECENT_BASE								= 300,								/**< File > Open Recent (+ the index into the recent files). */
			LSN_C_REGION_BASE								= 400,
		};


		// == Functions.
		/**
		 * Runs the application.
		 *
		 * \param _iArgC The number of arguments.
		 * \param _ppcArgV The arguments.
		 * \return Returns the exit code.
		 */
		int												Run( int _iArgC, char ** _ppcArgV ) {
			m_pRes = ResFolder();
			m_pData = XdgFolder( "XDG_DATA_HOME", ".local/share" );
			m_pCache = XdgFolder( "XDG_CACHE_HOME", ".cache" );

			CPortableEmulator::LoadDatabase( m_pRes, m_pCache );
			if ( !CPortableEmulator::InitializeAudio() ) {
				std::fprintf( stderr, "Unable to start audio; continuing without it.\n" );
			}
			CPortableEmulator::SetFolders( m_pRes, m_pData, m_pCache );
			m_ppeEmu = std::make_unique<CPortableEmulator>();
			m_ppeEmu->LoadSettings();
			m_cmControllers.Start();
			m_ui64ControllerGen = m_cmControllers.Generation();
			m_ppeEmu->UpdatePeripherals( m_cmControllers.Controllers() );

			m_dShownRatio = m_ppeEmu->Ratio();
			if ( !m_lwWindow.Create( m_ppeEmu->Height(), m_dShownRatio, m_ppeEmu->Scale() ) ) {
				std::fprintf( stderr, "Unable to open an X11 window (is DISPLAY set?).\n" );
				m_ppeEmu.reset();
				m_cmControllers.Stop();
				CPortableEmulator::ShutdownAudio();
				return 1;
			}

			{
				Display * pdDisplay = m_lwWindow.Disp();
				CStdControllerModel::m_fKeyName = [pdDisplay]( uint32_t _ui32Code ) { return KeyName( pdDisplay, _ui32Code ); };
			}
			StartVulkan();

			if ( _iArgC > 1 ) {
				LoadRom( PathFromUtf8( _ppcArgV[1] ), std::u16string() );
			}

			// BEESNES_FPS=1 prints the emulated frame rate once per second.
			m_bShowFps = std::getenv( "BEESNES_FPS" ) != nullptr;
			m_aFpsTime = std::chrono::steady_clock::now();
			while ( !m_bQuit ) {
				while ( !m_bQuit && ::XPending( m_lwWindow.Disp() ) ) {
					XEvent eEvent;
					::XNextEvent( m_lwWindow.Disp(), &eEvent );
					HandleEvent( eEvent );
				}
				UpdateFocus();
				Idle();
				CLinuxGui::WaitForEvents( m_lwWindow.Disp(), 2 );
			}
			if ( m_ppeEmu->IsRecordingVideo() ) {
				// Let FFmpeg finish the movie file.
				std::string sError;
				if ( !m_ppeEmu->StopVideoRecording( sError ) ) { std::fprintf( stderr, "%s\n", sError.c_str() ); }
			}
			m_ppeEmu->Stop();
			m_ppeEmu->SetScale( m_lwWindow.Scale() );
			m_ppeEmu->SaveSettings();
			m_ppeEmu.reset();
			StopVulkan();
			m_cmControllers.Stop();
			CPortableEmulator::ShutdownAudio();

			return 0;
		}


	protected :
		// == Members.
		/** The main window. */
		CLinuxWindow									m_lwWindow;
		/** The aspect ratio of the frame that the main window was last given. */
		double											m_dShownRatio = 4.0 / 3.0;
#ifdef LSN_VULKAN1
		/** The display connection used only by the Vulkan (GPU) filters. */
		Display *										m_pdVulkan = nullptr;
		/** The window into which the Vulkan (GPU) filters present. */
		lsw::LSW_XLIB_TARGET							m_xtVulkan;
#endif	// #ifdef LSN_VULKAN1
		CControllerManager								m_cmControllers;			/**< The USB controller manager. */
		uint64_t										m_ui64ControllerGen = 0;	/**< The generation of the controller list last given to the emulator. */
		/** The emulator. */
		std::unique_ptr<CPortableEmulator>				m_ppeEmu;
		/** The resource folder. */
		std::filesystem::path							m_pRes;
		/** The writable data folder. */
		std::filesystem::path							m_pData;
		/** The folder for temporary caches. */
		std::filesystem::path							m_pCache;
		/** The last frame. */
		std::vector<uint32_t>							m_vFrame;
		std::u16string									m_u16LastRom;	/**< The path of the last ROM loaded (for Reload ROM). */
		/** The width of the last frame. */
		uint32_t										m_ui32FrameW = 0;
		/** The height of the last frame. */
		uint32_t										m_ui32FrameH = 0;
		/** The number of the last frame. */
		uint64_t										m_ui64Frame = ~0ULL;
		/** True while the main window has the keyboard focus (as last given to the emulator). */
		bool											m_bFocused = true;
		/** True while the WAV Editor is open (it is modeless, so its menu item must not open a second one). */
		bool											m_bWavEditorOpen = false;

		/**
		 * Tells the emulator when the main window gains or loses the keyboard focus.
		 */
		void											UpdateFocus() {
			if ( m_bFocused != m_lwWindow.Focused() ) {
				m_bFocused = m_lwWindow.Focused();
				m_ppeEmu->SetInBackground( !m_bFocused );
				if ( !m_bFocused ) { CKeyboardState::Clear(); }
			}
		}
		/** Set when the application should quit. */
		bool											m_bQuit = false;
		/** Set if a ROM is running. */
		bool											m_bRunning = false;
		/** Set while a recording that ended by itself is being stopped (the error message keeps the application updated). */
		bool											m_bStoppingRecording = false;
		/** How the last input movie was played. */
		LSN_INPUT_MOVIE_OPTIONS							m_imoInputMovie;
		/** The UTF-8 path of the last input movie played. */
		std::string										m_sInputMoviePath;
		/** Print the frame rate. */
		bool											m_bShowFps = false;
		/** When the frame rate was last printed. */
		std::chrono::steady_clock::time_point			m_aFpsTime;
		/** The frame number when the frame rate was last printed. */
		uint64_t										m_ui64FpsFrame = 0;
		/** The render time when the frame rate was last printed, in microseconds. */
		uint64_t										m_ui64FpsRenderUs = 0;
		/** The rendered-frame count when the frame rate was last printed. */
		uint64_t										m_ui64FpsRendered = 0;


		// == Functions.
		/**
		 * Draws a new frame if there is one (or redraws the window if needed).
		 */
		void											Idle() {
			if ( m_ppeEmu->VideoRecordingNeedsStop() && !m_bStoppingRecording ) {
				// The recording failed or reached its end condition.  Stop it (which finishes what can be finished) and report any error.
				m_bStoppingRecording = true;
				std::string sError;
				const bool bOk = m_ppeEmu->StopVideoRecording( sError );
				if ( !bOk || sError.size() ) { ShowError( CPortableStrings::m_pcVeTitle, sError ); }
				m_bStoppingRecording = false;
			}
			if ( m_cmControllers.Generation() != m_ui64ControllerGen ) {
				m_ui64ControllerGen = m_cmControllers.Generation();
				m_ppeEmu->UpdatePeripherals( m_cmControllers.Controllers() );
			}
			if ( m_ppeEmu->Ratio() != m_dShownRatio ) {
				m_dShownRatio = m_ppeEmu->Ratio();
				m_lwWindow.SetSource( m_ppeEmu->Height(), m_dShownRatio );
			}
			uint32_t ui32X, ui32Y, ui32W, ui32H;
			m_lwWindow.FrameRect( ui32X, ui32Y, ui32W, ui32H );
			{
				const bool bGpu = m_bRunning && m_ppeEmu->IsRomLoaded() && m_ppeEmu->UsingGpuFilter();
				uint32_t ui32TargetW, ui32TargetH;
				m_lwWindow.ShowVideo( bGpu, ui32TargetW, ui32TargetH );
				if ( bGpu ) {
					m_ppeEmu->SetGpuViewport( ui32TargetW, ui32TargetH, int32_t( ui32X ), int32_t( ui32Y ) - int32_t( m_lwWindow.FrameTop() ), ui32W, ui32H );
				}
			}
			const bool bNew = m_bRunning && m_ppeEmu->Render( ui32W, ui32H, m_vFrame, m_ui32FrameW, m_ui32FrameH, m_ui64Frame );
			if ( m_bShowFps && bNew ) {
				const auto aNow = std::chrono::steady_clock::now();
				const double dSecs = std::chrono::duration<double>( aNow - m_aFpsTime ).count();
				if ( dSecs >= 1.0 ) {
					uint64_t ui64Us, ui64Rendered;
					m_ppeEmu->RenderStats( ui64Us, ui64Rendered );
					const uint64_t ui64Count = ui64Rendered - m_ui64FpsRendered;
					std::fprintf( stderr, "FPS: %.2f, rendered %.2f, filter+scale %.2f ms, %llu long gaps, longest gap %.1f ms\n",
						double( m_ui64Frame - m_ui64FpsFrame ) / dSecs, double( ui64Count ) / dSecs,
						ui64Count ? double( ui64Us - m_ui64FpsRenderUs ) / 1000.0 / double( ui64Count ) : 0.0,
						static_cast<unsigned long long>(m_ppeEmu->LongGaps()), m_ppeEmu->MaxGapMicros() / 1000.0 );
					m_aFpsTime = aNow;
					m_ui64FpsFrame = m_ui64Frame;
					m_ui64FpsRenderUs = ui64Us;
					m_ui64FpsRendered = ui64Rendered;
				}
			}
			if ( bNew || m_lwWindow.Dirty() ) {
				m_lwWindow.Draw( m_vFrame.size() ? m_vFrame.data() : nullptr, m_ui32FrameW, m_ui32FrameH );
			}
		}

		/**
		 * Handles an event for the main window (or its menu bar).
		 *
		 * \param _eEvent The event.
		 */
		void											HandleEvent( XEvent &_eEvent ) {
			if ( CLinuxDialog::HandleClipboardEvent( _eEvent ) ) { return; }
			m_lwWindow.HandleEvent( _eEvent );
			if ( _eEvent.xany.window == m_lwWindow.Bar().Wnd() ) {
				if ( _eEvent.type == ButtonPress && _eEvent.xbutton.button == Button1 ) {
					const int iTitle = m_lwWindow.Bar().TitleAt( _eEvent.xbutton.x );
					if ( iTitle >= 0 ) { RunBar( iTitle ); }
				}
				return;
			}
			if ( _eEvent.xany.window != m_lwWindow.Wnd() ) { return; }
			switch ( _eEvent.type ) {
				case ButtonPress : {
					if ( _eEvent.xbutton.button == Button3 ) {
						// The context menu (the whole menu bar, useful in full screen).
						std::vector<LSN_MENU_ITEM> vItems;
						const char * pcTitles[] = { CPortableStrings::m_pcFile, CPortableStrings::m_pcGame, CPortableStrings::m_pcOptions, CPortableStrings::m_pcTools, CPortableStrings::m_pcHelp };
						for ( int I = 0; I < int( std::size( pcTitles ) ); ++I ) {
							LSN_MENU_ITEM miTitle;
							miTitle.sText = pcTitles[I];
							miTitle.vSub = MenuItems( I );
							vItems.push_back( miTitle );
						}
						int iSwitch;
						const uint32_t ui32Cmd = CLinuxMenus::Track( m_lwWindow.Disp(), m_lwWindow.Font(), vItems, _eEvent.xbutton.x_root, _eEvent.xbutton.y_root,
							[this]() { Idle(); }, [this]( XEvent &_eOther ) { OtherEvent( _eOther ); }, nullptr, iSwitch );
						Command( ui32Cmd );
					}
					break;
				}
				case KeyRelease : {
					CKeyboardState::SetKey( CKeyboardState::FromNative( _eEvent.xkey.keycode ), false );
					break;
				}
				case KeyPress : {
					const bool bRepeat = CKeyboardState::KeyDown( CKeyboardState::FromNative( _eEvent.xkey.keycode ) );
					CKeyboardState::SetKey( CKeyboardState::FromNative( _eEvent.xkey.keycode ), true );
					if ( !bRepeat ) { m_ppeEmu->CheatKeyPressed( uint32_t( _eEvent.xkey.keycode ), CLinuxInputDialogs::CheatModifiers( _eEvent.xkey.state ) ); }
					const KeySym ksKey = ::XLookupKeysym( &_eEvent.xkey, 0 );
					const bool bAlt = (_eEvent.xkey.state & Mod1Mask) != 0;
					const bool bCtrl = (_eEvent.xkey.state & ControlMask) != 0;
					if ( ksKey == XK_F11 || (bAlt && (ksKey == XK_Return || ksKey == XK_KP_Enter)) ) { Command( LSN_C_FULL_SCREEN ); }
					else if ( ksKey == XK_Escape && m_lwWindow.FullScreen() ) { m_lwWindow.SetFullScreen( false ); }
					else if ( bCtrl && ksKey == XK_o ) { Command( LSN_C_OPEN ); }
					else if ( bCtrl && ksKey == XK_q ) { Command( LSN_C_QUIT ); }
					else if ( ksKey == XK_F2 ) { Command( LSN_C_PAUSE ); }
					else if ( bCtrl && ksKey == XK_F1 ) { Command( LSN_C_POWER_CYCLE ); }
					else if ( ksKey == XK_F1 ) { Command( LSN_C_RESET ); }
					else if ( ksKey == XK_F9 && !bCtrl && !bAlt && !(_eEvent.xkey.state & ShiftMask) ) {
						if ( !bRepeat ) { Command( LSN_C_RECORD ); }
					}
					else if ( ksKey == XK_F3 && !bCtrl && !bAlt && !(_eEvent.xkey.state & ShiftMask) ) {
						if ( !bRepeat ) { Command( LSN_C_SCREENSHOT ); }
					}
					else if ( ksKey == XK_F4 && !bCtrl && !bAlt && !(_eEvent.xkey.state & ShiftMask) ) {
						if ( !bRepeat ) { Command( LSN_C_EXPORT_SIGNAL ); }
					}
					break;
				}
				case ClientMessage : {
					if ( Atom( _eEvent.xclient.data.l[0] ) == m_lwWindow.DeleteAtom() ) { m_bQuit = true; }
					break;
				}
				default : {}
			}
		}

		/**
		 * Handles events for the main window while a menu or dialog is open (only drawing and resizing).
		 *
		 * \param _eEvent The event.
		 */
		void											OtherEvent( XEvent &_eEvent ) {
			if ( CLinuxDialog::HandleOpenDialogEvent( _eEvent ) ) { return; }
			m_lwWindow.HandleEvent( _eEvent );
			if ( _eEvent.type == ClientMessage && _eEvent.xany.window == m_lwWindow.Wnd() && Atom( _eEvent.xclient.data.l[0] ) == m_lwWindow.DeleteAtom() ) {
				m_bQuit = true;
			}
		}

		/**
		 * Runs the menu bar from a title.
		 *
		 * \param _iTitle The title.
		 */
		void											RunBar( int _iTitle ) {
			const uint32_t ui32Cmd = m_lwWindow.Bar().Run( _iTitle, [this]( int _iMenu ) { return MenuItems( _iMenu ); },
				[this]() { Idle(); }, [this]( XEvent &_eOther ) { OtherEvent( _eOther ); } );
			Command( ui32Cmd );
		}

		/**
		 * Builds the items of a menu (File, Options, or Help), as on Windows.
		 *
		 * \param _iMenu The menu index.
		 * \return Returns the items.
		 */
		std::vector<LSN_MENU_ITEM>						MenuItems( int _iMenu ) const {
			std::vector<LSN_MENU_ITEM> vRet;
			/**
			 * Makes an item.
			 *
			 * \param _sText The text.
			 * \param _ui32Id The command ID.
			 * \param _bChecked The check state.
			 * \return Returns the item.
			 */
			auto aItem = []( const std::string &_sText, uint32_t _ui32Id, bool _bChecked = false ) {
				LSN_MENU_ITEM miRet;
				miRet.sText = _sText;
				miRet.ui32Id = _ui32Id;
				miRet.bChecked = _bChecked;
				return miRet;
			};
			LSN_MENU_ITEM miSep;
			miSep.bSeparator = true;
			switch ( _iMenu ) {
				case 0 : {
					vRet.push_back( aItem( CPortableStrings::m_pcOpenRom, LSN_C_OPEN ) );
					LSN_MENU_ITEM miRecent = aItem( CPortableStrings::m_pcOpenRecent, 0 );
					for ( size_t I = 0; I < m_ppeEmu->RecentFiles().size(); ++I ) {
						std::filesystem::path pFile;
						std::u16string u16Entry;
						CPortableEmulator::SplitRomPath( m_ppeEmu->RecentFiles()[I], pFile, u16Entry );
						std::u16string u16Title = pFile.filename().u16string();
						if ( u16Entry.size() ) { u16Title += u" → " + std::filesystem::path( u16Entry ).filename().u16string(); }
						miRecent.vSub.push_back( aItem( ToUtf8( u16Title ), uint32_t( LSN_C_RECENT_BASE + I ) ) );
					}
					if ( miRecent.vSub.size() ) { miRecent.vSub.push_back( miSep ); }
					LSN_MENU_ITEM miClear = aItem( CPortableStrings::m_pcClearRecent, LSN_C_CLEAR_RECENT );
					miClear.bEnabled = m_ppeEmu->RecentFiles().size() != 0;
					miRecent.vSub.push_back( miClear );
					vRet.push_back( miRecent );
					vRet.push_back( miSep );
					vRet.push_back( aItem( CPortableStrings::m_pcQuit, LSN_C_QUIT ) );
					break;
				}
				case 1 : {
					const bool bLoaded = m_ppeEmu->IsRomLoaded();
					LSN_MENU_ITEM miPause = aItem( std::string( m_ppeEmu->IsPaused() ? CPortableStrings::m_pcUnpause : CPortableStrings::m_pcPause ), LSN_C_PAUSE );
					vRet.push_back( miPause );
					vRet.push_back( miSep );
					LSN_MENU_ITEM miReset = aItem( std::string( CPortableStrings::m_pcReset ), LSN_C_RESET );
					miReset.bEnabled = bLoaded;
					vRet.push_back( miReset );
					LSN_MENU_ITEM miCycle = aItem( CPortableStrings::m_pcPowerCycle, LSN_C_POWER_CYCLE );
					miCycle.bEnabled = bLoaded;
					vRet.push_back( miCycle );
					LSN_MENU_ITEM miReload = aItem( CPortableStrings::m_pcReloadRom, LSN_C_RELOAD_ROM );
					miReload.bEnabled = m_u16LastRom.size() != 0;
					vRet.push_back( miReload );
					vRet.push_back( miSep );
					LSN_MENU_ITEM miOff = aItem( CPortableStrings::m_pcPowerOff, LSN_C_POWER_OFF );
					miOff.bEnabled = bLoaded;
					vRet.push_back( miOff );
					break;
				}
				case 2 : {
					LSN_MENU_ITEM miSize = aItem( CPortableStrings::m_pcVideoSize, 0 );
					for ( size_t I = 0; I < std::size( CPortableStrings::m_siSizes ); ++I ) {
						miSize.vSub.push_back( aItem( CPortableStrings::m_siSizes[I].pcText, uint32_t( LSN_C_SIZE_BASE + I ),
							!m_lwWindow.FullScreen() && m_lwWindow.Scale() == CPortableStrings::m_siSizes[I].dScale ) );
					}
					vRet.push_back( miSize );
					vRet.push_back( aItem( CPortableStrings::m_pcFullScreen, LSN_C_FULL_SCREEN, m_lwWindow.FullScreen() ) );
					LSN_MENU_ITEM miFilter = aItem( CPortableStrings::m_pcVideoFilter, 0 );
					for ( const auto & fiThis : CPortableStrings::m_fiFilters ) {
						if ( fiThis.bSeparatorBefore ) { miFilter.vSub.push_back( miSep ); }
						miFilter.vSub.push_back( aItem( fiThis.pcText, uint32_t( LSN_C_FILTER_BASE ) + uint32_t( fiThis.fFilter ), m_ppeEmu->Filter() == fiThis.fFilter ) );
					}
#ifdef LSN_VULKAN1
					{
						miFilter.vSub.push_back( miSep );
						LSN_MENU_ITEM miVulkan = aItem( CPortableStrings::m_pcVulkan, 0 );
						const bool bAvailable = CPortableEmulator::VulkanAvailable();
						for ( const auto & fiThis : CPortableStrings::m_fiVulkanFilters ) {
							if ( fiThis.bSeparatorBefore ) { miVulkan.vSub.push_back( miSep ); }
							LSN_MENU_ITEM miThis = aItem( fiThis.pcText, uint32_t( LSN_C_FILTER_BASE ) + uint32_t( fiThis.fFilter ), m_ppeEmu->Filter() == fiThis.fFilter );
							miThis.bEnabled = bAvailable;
							miVulkan.vSub.push_back( miThis );
						}
						miFilter.vSub.push_back( miVulkan );
					}
#endif
					vRet.push_back( miFilter );
					LSN_MENU_ITEM miRegion = aItem( CPortableStrings::m_pcRegion, 0 );
					for ( size_t I = 0; I < std::size( CPortableStrings::m_riRegions ); ++I ) {
						miRegion.vSub.push_back( aItem( CPortableStrings::m_riRegions[I].pcText, uint32_t( LSN_C_REGION_BASE + I ),
							m_ppeEmu->Options().pmRegion == CPortableStrings::m_riRegions[I].pmRegion ) );
						if ( I == 0 ) { miRegion.vSub.push_back( miSep ); }
					}
					vRet.push_back( miRegion );
					vRet.push_back( miSep );
					vRet.push_back( aItem( CPortableStrings::m_pcInput, LSN_C_INPUT ) );
					vRet.push_back( aItem( CPortableStrings::m_pcVideo, LSN_C_VIDEO ) );
					vRet.push_back( aItem( CPortableStrings::m_pcAudio, LSN_C_AUDIO ) );
					break;
				}
				case 3 : {
					vRet.push_back( aItem( CPortableStrings::m_pcPatchMenu, LSN_C_PATCH ) );
					vRet.push_back( aItem( CPortableStrings::m_pcWeWavEditor, LSN_C_WAV_EDITOR ) );
					vRet.push_back( aItem( CPortableStrings::m_pcCheatsMenu, LSN_C_CHEATS ) );
					vRet.push_back( miSep );
					LSN_MENU_ITEM miRecord = aItem( CPortableStrings::m_pcVrRecordVideo, 0 );
					const char * pcRecord = m_ppeEmu->IsVideoRecordingPending() ? CPortableStrings::m_pcVrRecordingPending :
						(m_ppeEmu->IsRecordingVideo() ? CPortableStrings::m_pcVrStopRecording : CPortableStrings::m_pcVrRecord);
					miRecord.vSub.push_back( aItem( pcRecord, LSN_C_RECORD, m_ppeEmu->IsRecordingVideo() ) );
					miRecord.vSub.push_back( miSep );
					miRecord.vSub.push_back( aItem( CPortableStrings::m_pcVrRecordingSettings, LSN_C_RECORDING_SETTINGS ) );
					miRecord.vSub.push_back( aItem( CPortableStrings::m_pcOpenMoviesFolder, LSN_C_OPEN_MOVIES_FOLDER ) );
					vRet.push_back( miRecord );
					LSN_MENU_ITEM miScreenshot = aItem( CPortableStrings::m_pcScreenshotMenu, 0 );
					miScreenshot.vSub.push_back( aItem( CPortableStrings::m_pcScreenshot, LSN_C_SCREENSHOT ) );
					miScreenshot.vSub.push_back( miSep );
					miScreenshot.vSub.push_back( aItem( CPortableStrings::m_pcOpenScreenshotsFolder, LSN_C_OPEN_SCREENSHOTS_FOLDER ) );
					vRet.push_back( miScreenshot );
					LSN_MENU_ITEM miSignal = aItem( CPortableStrings::m_pcSignalMenu, 0 );
					miSignal.vSub.push_back( aItem( CPortableStrings::m_pcExportSignal, LSN_C_EXPORT_SIGNAL ) );
					miSignal.vSub.push_back( miSep );
					miSignal.vSub.push_back( aItem( CPortableStrings::m_pcOpenSignalsFolder, LSN_C_OPEN_SIGNALS_FOLDER ) );
					vRet.push_back( miSignal );
					LSN_MENU_ITEM miPlayback = aItem( CPortableStrings::m_pcImInputPlayback, 0 );
					miPlayback.vSub.push_back( aItem( CPortableStrings::m_pcImPlayInputMovie, LSN_C_PLAY_INPUT_MOVIE ) );
					miPlayback.vSub.back().bEnabled = m_ppeEmu->IsRomLoaded();
					miPlayback.vSub.push_back( aItem( CPortableStrings::m_pcImStopPlayback, LSN_C_STOP_INPUT_MOVIE ) );
					miPlayback.vSub.back().bEnabled = m_ppeEmu->IsPlayingInputMovie();
					miPlayback.vSub.push_back( miSep );
					miPlayback.vSub.push_back( aItem( CPortableStrings::m_pcImFindMoviesMenu, LSN_C_FIND_MOVIES ) );
					vRet.push_back( miPlayback );
					vRet.push_back( miSep );
					vRet.push_back( aItem( CPortableStrings::m_pcOpenBeesNesFolder, LSN_C_OPEN_DATA_FOLDER ) );
					break;
				}
				case 4 : {
					vRet.push_back( aItem( CPortableStrings::m_pcAboutMenu, LSN_C_ABOUT ) );
					break;
				}
				default : {}
			}
			return vRet;
		}

		/**
		 * Performs a menu command.
		 *
		 * \param _ui32Cmd The command ID (0 does nothing).
		 */
		void											Command( uint32_t _ui32Cmd ) {
			if ( !_ui32Cmd ) { return; }
			if ( _ui32Cmd >= LSN_C_REGION_BASE ) {
				const size_t sIdx = _ui32Cmd - LSN_C_REGION_BASE;
				if ( sIdx < std::size( CPortableStrings::m_riRegions ) ) {
					m_ppeEmu->Options().pmRegion = CPortableStrings::m_riRegions[sIdx].pmRegion;
					m_ppeEmu->SaveSettings();
				}
				return;
			}
			if ( _ui32Cmd >= LSN_C_RECENT_BASE ) {
				const size_t sIdx = _ui32Cmd - LSN_C_RECENT_BASE;
				if ( sIdx < m_ppeEmu->RecentFiles().size() ) {
					std::filesystem::path pFile;
					std::u16string u16Entry;
					CPortableEmulator::SplitRomPath( m_ppeEmu->RecentFiles()[sIdx], pFile, u16Entry );
					LoadRom( pFile, u16Entry );
				}
				return;
			}
			if ( _ui32Cmd >= LSN_C_FILTER_BASE ) {
				const CFilterBase::LSN_FILTERS fFilter = CFilterBase::LSN_FILTERS( _ui32Cmd - LSN_C_FILTER_BASE );
				if ( CPortableEmulator::IsSoftwareFilter( fFilter ) || (CPortableEmulator::IsVulkanFilter( fFilter ) && CPortableEmulator::VulkanAvailable()) ) {
					m_ppeEmu->SetFilter( fFilter );
					m_ppeEmu->SaveSettings();
				}
				return;
			}
			if ( _ui32Cmd >= LSN_C_SIZE_BASE ) {
				const size_t sIdx = _ui32Cmd - LSN_C_SIZE_BASE;
				if ( sIdx < std::size( CPortableStrings::m_siSizes ) ) {
					m_lwWindow.SetScale( CPortableStrings::m_siSizes[sIdx].dScale );
					m_ppeEmu->SetScale( m_lwWindow.Scale() );
					m_ppeEmu->SaveSettings();
				}
				return;
			}
			switch ( _ui32Cmd ) {
				case LSN_C_OPEN : {
					OpenRom();
					break;
				}
				case LSN_C_CLEAR_RECENT : {
					m_ppeEmu->ClearRecentFiles();
					m_ppeEmu->SaveSettings();
					break;
				}
				case LSN_C_QUIT : {
					m_bQuit = true;
					break;
				}
				case LSN_C_FULL_SCREEN : {
					m_lwWindow.SetFullScreen( !m_lwWindow.FullScreen() );
					break;
				}
				case LSN_C_PAUSE : {
					m_ppeEmu->TogglePause();
					break;
				}
				case LSN_C_RESET : {
					if ( m_ppeEmu->IsRomLoaded() ) { m_ppeEmu->Reset(); }
					break;
				}
				case LSN_C_POWER_CYCLE : {
					if ( m_ppeEmu->IsRomLoaded() ) { m_ppeEmu->PowerCycle(); }
					break;
				}
				case LSN_C_RELOAD_ROM : {
					if ( m_u16LastRom.size() ) {
						std::filesystem::path pFile;
						std::u16string u16Entry;
						CPortableEmulator::SplitRomPath( m_u16LastRom, pFile, u16Entry );
						LoadRom( pFile, u16Entry );
					}
					break;
				}
				case LSN_C_POWER_OFF : {
					m_ppeEmu->PowerOff();
					m_bRunning = false;
					m_vFrame.clear();
					m_ui64Frame = ~0ULL;
					m_lwWindow.SetTitle( CPortableStrings::m_pcBeesNes );
					m_lwWindow.Draw( nullptr, 0, 0 );
					break;
				}
				case LSN_C_INPUT : {
					ShowInput();
					break;
				}
				case LSN_C_AUDIO : {
					ShowAudio();
					break;
				}
				case LSN_C_VIDEO : {
					ShowVideo();
					break;
				}
				case LSN_C_PATCH : {
					ShowPatch();
					break;
				}
				case LSN_C_WAV_EDITOR : {
					if ( m_bWavEditorOpen ) { break; }
					m_bWavEditorOpen = true;
					CLinuxInputDialogs::LSN_CONTEXT cContext = Context();
					cContext.bModeless = true;
					cContext.fAppIdle = [this]() {
						UpdateFocus();
						Idle();
					};
					cContext.fOther = [this]( XEvent &_eOther ) { HandleEvent( _eOther ); };
					cContext.fShouldEnd = [this]() { return m_bQuit; };
					CLinuxInputDialogs::ShowWavEditor( cContext, CBeesNes::PresetsFolder(), m_ppeEmu->Options().wewoWavEditorWindow );
					m_bWavEditorOpen = false;
					m_ppeEmu->SaveSettings();
					break;
				}
				case LSN_C_CHEATS : {
					CLinuxInputDialogs::ShowCheats( Context(), m_ppeEmu->CheatManager() );
					break;
				}
				case LSN_C_RECORD : {
					ToggleVideoRecording();
					break;
				}
				case LSN_C_RECORDING_SETTINGS : {
					ShowVideoRecordingSettings();
					break;
				}
				case LSN_C_PLAY_INPUT_MOVIE : {
					ShowPlayInputMovie();
					break;
				}
				case LSN_C_STOP_INPUT_MOVIE : {
					std::string sError;
					m_ppeEmu->StopInputMovie( sError );
					if ( sError.size() ) { ShowError( CPortableStrings::m_pcVeTitle, sError ); }
					break;
				}
				case LSN_C_FIND_MOVIES : {
					OpenWith( "https://tasvideos.org/Movies-NES" );
					break;
				}
				case LSN_C_SCREENSHOT : {
					m_ppeEmu->TakeScreenshot();
					break;
				}
				case LSN_C_EXPORT_SIGNAL : {
					m_ppeEmu->ExportPpuSignal();
					break;
				}
				case LSN_C_OPEN_MOVIES_FOLDER : {
					OpenOutputFolder( CBeesNes::LSN_OF_MOVIES );
					break;
				}
				case LSN_C_OPEN_SCREENSHOTS_FOLDER : {
					OpenOutputFolder( CBeesNes::LSN_OF_SCREENSHOTS );
					break;
				}
				case LSN_C_OPEN_SIGNALS_FOLDER : {
					OpenOutputFolder( CBeesNes::LSN_OF_SIGNALS );
					break;
				}
				case LSN_C_OPEN_DATA_FOLDER : {
					OpenOutputFolder( CBeesNes::LSN_OF_DATA );
					break;
				}
				case LSN_C_ABOUT : {
					CLinuxAboutWindow::Show( m_lwWindow.Disp(), m_lwWindow.Wnd(), m_lwWindow.Font(), [this]() { Idle(); },
						[this]( XEvent &_eOther ) { OtherEvent( _eOther ); } );
					break;
				}
				default : {}
			}
		}

		/**
		 * Shows the Input dialog and applies and saves the options if OK is pressed.
		 */
		void											ShowInput() {
			CLinuxInputDialogs::LSN_CONTEXT cContext;
			cContext.pdDisplay = m_lwWindow.Disp();
			cContext.wParent = m_lwWindow.Wnd();
			cContext.pfFont = &m_lwWindow.Font();
			cContext.pcmManager = &m_cmControllers;
			cContext.ptpPatterns = &m_ppeEmu->TurboPatterns();
			cContext.fAppIdle = [this]() { Idle(); };
			cContext.fOther = [this]( XEvent &_eOther ) { OtherEvent( _eOther ); };
			LSN_INPUT_OPTIONS ioGlobal = m_ppeEmu->Options().ioGlobalInputOptions;
			LSN_INPUT_OPTIONS ioGame = m_ppeEmu->Options().ioThisGameInputOptions;
			if ( CLinuxInputDialogs::ShowInput( cContext, ioGlobal, ioGame ) ) {
				m_ppeEmu->SetInputOptions( ioGlobal, ioGame );
				m_ppeEmu->SaveSettings();
				m_ppeEmu->SavePerGameInput();
			}
			else {
				m_ppeEmu->UpdatePeripherals( m_cmControllers.Controllers() );
			}
		}

		/**
		 * Shows the Audio dialog and applies and saves the options if OK is pressed.
		 */
		void											ShowAudio() {
			CLinuxInputDialogs::LSN_CONTEXT cContext;
			cContext.pdDisplay = m_lwWindow.Disp();
			cContext.wParent = m_lwWindow.Wnd();
			cContext.pfFont = &m_lwWindow.Font();
			cContext.pcmManager = &m_cmControllers;
			cContext.ptpPatterns = &m_ppeEmu->TurboPatterns();
			cContext.fAppIdle = [this]() { Idle(); };
			cContext.fOther = [this]( XEvent &_eOther ) { OtherEvent( _eOther ); };
			cContext.fSaveWav = []( const std::string &_sFolder ) { return AskForWav( _sFolder ); };
			LSN_OPTIONS oTmp = m_ppeEmu->Options();
			if ( CLinuxInputDialogs::ShowAudio( cContext, oTmp, m_ppeEmu->ApuHz() ) ) {
				m_ppeEmu->Options().ui16AudioOptionsTab = oTmp.ui16AudioOptionsTab;
				m_ppeEmu->SetAudioOptions( oTmp );
				m_ppeEmu->SaveSettings();
				m_ppeEmu->SavePerGameAudio();
			}
		}

		/**
		 * Shows the Video dialog and saves the options if OK is pressed.
		 */
		void											ShowVideo() {
			CLinuxInputDialogs::LSN_CONTEXT cContext;
			cContext.pdDisplay = m_lwWindow.Disp();
			cContext.wParent = m_lwWindow.Wnd();
			cContext.pfFont = &m_lwWindow.Font();
			cContext.pcmManager = &m_cmControllers;
			cContext.ptpPatterns = &m_ppeEmu->TurboPatterns();
			cContext.fAppIdle = [this]() { Idle(); };
			cContext.fOther = [this]( XEvent &_eOther ) { OtherEvent( _eOther ); };
			cContext.fOpenFile = []( const std::string &_sTitle, const std::string &_sFilter, const std::string &_sPatterns, const std::string &_sFolder ) {
				return AskForFile( _sTitle, _sFilter, _sPatterns, _sFolder, std::string(), false );
			};
			if ( CLinuxInputDialogs::ShowVideo( cContext, (*m_ppeEmu) ) ) {
				m_ppeEmu->SaveSettings();
				m_ppeEmu->SavePerGameVideo();
			}
		}

		/**
		 * Shows an error message over the main window.
		 *
		 * \param _pcTitle The UTF-8 title.
		 * \param _sText The UTF-8 message.
		 */
		void											ShowError( const char * _pcTitle, const std::string &_sText ) {
			std::string sText;
			for ( char cThis : _sText ) {
				if ( cThis != '\r' ) { sText.push_back( cThis ); }
			}
			CLinuxDialog::MessageBox( m_lwWindow.Disp(), m_lwWindow.Wnd(), m_lwWindow.Font(), _pcTitle, sText, { CPortableStrings::m_pcOk },
				[this]() { Idle(); }, [this]( XEvent &_eOther ) { OtherEvent( _eOther ); } );
		}

		/**
		 * Starts recording a video if not recording, otherwise stops recording (or cancels a recording that is waiting for its start
		 *	condition).  Any error is shown in a message box.
		 */
		void											ToggleVideoRecording() {
			std::string sError;
			const bool bOk = m_ppeEmu->IsRecordingVideo() ? m_ppeEmu->StopVideoRecording( sError ) : m_ppeEmu->StartVideoRecording( sError );
			if ( !bOk || sError.size() ) { ShowError( CPortableStrings::m_pcVeTitle, sError ); }
		}

		/**
		 * Opens one of the folders into which the emulator saves files in the file manager (xdg-open), creating it first if nothing has been
		 *	saved into it yet.
		 *
		 * \param _ofFolder The folder to open.
		 */
		void											OpenOutputFolder( CBeesNes::LSN_OUTPUT_FOLDER _ofFolder ) {
			std::string sFolder;
			try {
				const std::wstring wsFolder = m_ppeEmu->PrepareOutputFolder( _ofFolder );
				if ( wsFolder.empty() ) { return; }
				const std::u8string u8Folder = std::filesystem::path( wsFolder ).u8string();
				sFolder.assign( u8Folder.begin(), u8Folder.end() );
			}
			catch ( ... ) { return; }
			OpenWith( sFolder );
		}

		/**
		 * Opens a folder or web address with the desktop's default program (xdg-open).
		 *
		 * \param _sTarget The UTF-8 folder or web address.
		 */
		void											OpenWith( std::string _sTarget ) {
			char szProgram[] = "xdg-open";
			char * ppcArgs[] = { szProgram, _sTarget.data(), nullptr };
			pid_t pPid = 0;
			if ( ::posix_spawnp( &pPid, szProgram, nullptr, nullptr, ppcArgs, environ ) != 0 ) { return; }
			try {
				std::thread( [pPid]() {
					int iStatus = 0;
					::waitpid( pPid, &iStatus, 0 );
				} ).detach();
			}
			catch ( ... ) {}
		}

		/**
		 * Shows the Play Input Movie dialog and starts playing the chosen movie (and recording a video of it if asked).  Any error is shown
		 *	in a message box.
		 */
		void											ShowPlayInputMovie() {
			if ( !m_ppeEmu->IsRomLoaded() ) {
				ShowError( CPortableStrings::m_pcImTitle, CPortableStrings::m_pcImNoRom );
				return;
			}
			CLinuxInputDialogs::LSN_CONTEXT cContext;
			cContext.pdDisplay = m_lwWindow.Disp();
			cContext.wParent = m_lwWindow.Wnd();
			cContext.pfFont = &m_lwWindow.Font();
			cContext.pcmManager = &m_cmControllers;
			cContext.ptpPatterns = &m_ppeEmu->TurboPatterns();
			cContext.fAppIdle = [this]() { Idle(); };
			cContext.fOther = [this]( XEvent &_eOther ) { OtherEvent( _eOther ); };
			cContext.fOpenFile = []( const std::string &_sTitle, const std::string &_sFilter, const std::string &_sPatterns, const std::string &_sFolder ) {
				return AskForFile( _sTitle, _sFilter, _sPatterns, _sFolder, std::string(), false );
			};
			CInputMovie imMovie;
			const std::u8string u8Folder = std::filesystem::path( m_ppeEmu->Options().wsInputMovieFolder ).u8string();
			std::string sFolder( u8Folder.begin(), u8Folder.end() );
			const bool bPlay = CLinuxInputDialogs::ShowPlayInputMovie( cContext, m_imoInputMovie, m_sInputMoviePath, sFolder, imMovie );
			m_ppeEmu->Options().wsInputMovieFolder = PathFromUtf8( sFolder ).wstring();
			if ( !bPlay ) { return; }
			std::string sError;
			const bool bOk = m_ppeEmu->StartInputMovie( std::move( imMovie ), m_imoInputMovie, sError );
			if ( sError.size() ) { ShowError( bOk ? CPortableStrings::m_pcVeTitle : CPortableStrings::m_pcImTitle, sError ); }
		}

		/**
		 * Shows the Video Recording Settings dialog and saves the options if OK is pressed.  Changes apply to the next recording.
		 */
		void											ShowVideoRecordingSettings() {
			CLinuxInputDialogs::LSN_CONTEXT cContext;
			cContext.pdDisplay = m_lwWindow.Disp();
			cContext.wParent = m_lwWindow.Wnd();
			cContext.pfFont = &m_lwWindow.Font();
			cContext.pcmManager = &m_cmControllers;
			cContext.ptpPatterns = &m_ppeEmu->TurboPatterns();
			cContext.fAppIdle = [this]() { Idle(); };
			cContext.fOther = [this]( XEvent &_eOther ) { OtherEvent( _eOther ); };
			cContext.fOpenFile = []( const std::string &_sTitle, const std::string &_sFilter, const std::string &_sPatterns, const std::string &_sFolder ) {
				return AskForFile( _sTitle, _sFilter, _sPatterns, _sFolder, std::string(), false );
			};
			cContext.fPickFolder = []( const std::string &_sTitle, const std::string &_sFolder ) { return AskForFolder( _sTitle, _sFolder ); };
			LSN_VIDEO_EXPORT_OPTIONS veoOptions = m_ppeEmu->Options().veoVideoExport;
			if ( CLinuxInputDialogs::ShowVideoRecording( cContext, veoOptions, m_ppeEmu->ConsoleFrameRate(), CFfmpegProcess::ToUtf8( CPortableEmulator::DefaultMoviesFolder() ) ) ) {
				m_ppeEmu->Options().veoVideoExport = veoOptions;
				m_ppeEmu->SaveSettings();
			}
		}

		/**
		 * Gives the Vulkan (GPU) filters the child window of the main window to present into, through a display connection of their own
		 *	(they present from the render thread), then applies the saved filter again (a saved Vulkan filter needs the target).
		 */
		void											StartVulkan() {
#ifdef LSN_VULKAN1
			::XSync( m_lwWindow.Disp(), False );
			m_pdVulkan = ::XOpenDisplay( nullptr );
			if ( m_pdVulkan ) {
				m_xtVulkan.pdDisplay = m_pdVulkan;
				m_xtVulkan.wWindow = m_lwWindow.VideoWnd();
				uint32_t ui32W, ui32H;
				m_lwWindow.ShowVideo( false, ui32W, ui32H );
				if ( !CPortableEmulator::SetVulkanTarget( &m_xtVulkan, ui32W, ui32H ) ) {
					CPortableEmulator::SetVulkanTarget( nullptr, 0, 0 );
					::XCloseDisplay( m_pdVulkan );
					m_pdVulkan = nullptr;
				}
			}
			m_ppeEmu->SetFilter( m_ppeEmu->PreferredFilter() );
#endif
		}

		/**
		 * Releases the target of the Vulkan (GPU) filters and its display connection.
		 */
		void											StopVulkan() {
#ifdef LSN_VULKAN1
			CPortableEmulator::SetVulkanTarget( nullptr, 0, 0 );
			if ( m_pdVulkan ) {
				::XCloseDisplay( m_pdVulkan );
				m_pdVulkan = nullptr;
			}
#endif
		}

		/**
		 * Makes the context that the dialogs need from the main window, with every callback set.
		 *
		 * \return Returns the context.
		 */
		CLinuxInputDialogs::LSN_CONTEXT					Context() {
			CLinuxInputDialogs::LSN_CONTEXT cContext;
			cContext.pdDisplay = m_lwWindow.Disp();
			cContext.wParent = m_lwWindow.Wnd();
			cContext.pfFont = &m_lwWindow.Font();
			cContext.pcmManager = &m_cmControllers;
			cContext.ptpPatterns = &m_ppeEmu->TurboPatterns();
			cContext.fAppIdle = [this]() { Idle(); };
			cContext.fOther = [this]( XEvent &_eOther ) { OtherEvent( _eOther ); };
			cContext.fSaveWav = []( const std::string &_sFolder ) { return AskForWav( _sFolder ); };
			cContext.fOpenFile = []( const std::string &_sTitle, const std::string &_sFilter, const std::string &_sPatterns, const std::string &_sFolder ) {
				return AskForFile( _sTitle, _sFilter, _sPatterns, _sFolder, std::string(), false );
			};
			cContext.fSaveFile = []( const std::string &_sTitle, const std::string &_sFilter, const std::string &_sPatterns, const std::string &_sFolder, const std::string &_sName ) {
				return AskForFile( _sTitle, _sFilter, _sPatterns, _sFolder, _sName, true );
			};
			cContext.fPickFolder = []( const std::string &_sTitle, const std::string &_sFolder ) { return AskForFolder( _sTitle, _sFolder ); };
			cContext.fOpenFiles = []( const std::string &_sTitle, const std::string &_sFilter, const std::string &_sPatterns, const std::string &_sFolder ) {
				return AskForFiles( _sTitle, _sFilter, _sPatterns, _sFolder );
			};
			return cContext;
		}

		/**
		 * Shows the Patch dialog.
		 */
		void											ShowPatch() {
			CLinuxInputDialogs::LSN_CONTEXT cContext;
			cContext.pdDisplay = m_lwWindow.Disp();
			cContext.wParent = m_lwWindow.Wnd();
			cContext.pfFont = &m_lwWindow.Font();
			cContext.pcmManager = &m_cmControllers;
			cContext.ptpPatterns = &m_ppeEmu->TurboPatterns();
			cContext.fAppIdle = [this]() { Idle(); };
			cContext.fOther = [this]( XEvent &_eOther ) { OtherEvent( _eOther ); };
			cContext.fOpenFile = []( const std::string &_sTitle, const std::string &_sFilter, const std::string &_sPatterns, const std::string &_sFolder ) {
				return AskForFile( _sTitle, _sFilter, _sPatterns, _sFolder, std::string(), false );
			};
			cContext.fSaveFile = []( const std::string &_sTitle, const std::string &_sFilter, const std::string &_sPatterns, const std::string &_sFolder, const std::string &_sName ) {
				return AskForFile( _sTitle, _sFilter, _sPatterns, _sFolder, _sName, true );
			};
			cContext.fPickFolder = []( const std::string &_sTitle, const std::string &_sFolder ) { return AskForFolder( _sTitle, _sFolder ); };
			LSN_OPTIONS & oOptions = m_ppeEmu->Options();
			CLinuxInputDialogs::ShowPatch( cContext, oOptions );
			m_ppeEmu->SaveSettings();
		}

		/**
		 * Gets the name of a key from its X key code.
		 *
		 * \param _pdDisplay The display.
		 * \param _ui32Code The X key code.
		 * \return Returns the UTF-8 name of the key, or an empty string if it has none.
		 */
		static std::string								KeyName( Display * _pdDisplay, uint32_t _ui32Code ) {
			using KW = CPortableStrings::LSN_KEY_WORDS;
			const KeySym ksKey = ::XkbKeycodeToKeysym( _pdDisplay, KeyCode( _ui32Code ), 0, 0 );
			if ( ksKey == NoSymbol ) { return std::string(); }
			static const struct { KeySym ksKey; int32_t i32Word; const char * pcSymbol; } sNames[] = {
				{ XK_semicolon, -1, ";" }, { XK_apostrophe, -1, "'" }, { XK_comma, -1, "," }, { XK_period, -1, "." }, { XK_slash, -1, "/" }, { XK_backslash, -1, "\\" },
				{ XK_minus, -1, "-" }, { XK_equal, -1, "=" }, { XK_grave, -1, "`" }, { XK_bracketleft, -1, "[" }, { XK_bracketright, -1, "]" },
				{ XK_space, KW::LSN_KW_SPACE, nullptr }, { XK_Return, KW::LSN_KW_ENTER, nullptr }, { XK_Tab, KW::LSN_KW_TAB, nullptr }, { XK_BackSpace, KW::LSN_KW_DELETE, nullptr },
				{ XK_Delete, KW::LSN_KW_FORWARD_DELETE, nullptr }, { XK_Escape, KW::LSN_KW_ESC, nullptr }, { XK_Insert, KW::LSN_KW_INSERT, nullptr },
				{ XK_Home, KW::LSN_KW_HOME, nullptr }, { XK_End, KW::LSN_KW_END, nullptr }, { XK_Prior, KW::LSN_KW_PAGE_UP, nullptr }, { XK_Next, KW::LSN_KW_PAGE_DOWN, nullptr },
				{ XK_Up, KW::LSN_KW_UP_ARROW, nullptr }, { XK_Down, KW::LSN_KW_DOWN_ARROW, nullptr }, { XK_Left, KW::LSN_KW_LEFT_ARROW, nullptr },
				{ XK_Right, KW::LSN_KW_RIGHT_ARROW, nullptr }, { XK_Shift_L, KW::LSN_KW_LEFT_SHIFT, nullptr }, { XK_Shift_R, KW::LSN_KW_RIGHT_SHIFT, nullptr },
				{ XK_Control_L, KW::LSN_KW_LEFT_CONTROL, nullptr }, { XK_Control_R, KW::LSN_KW_RIGHT_CONTROL, nullptr }, { XK_Alt_L, KW::LSN_KW_LEFT_ALT, nullptr },
				{ XK_Alt_R, KW::LSN_KW_RIGHT_ALT, nullptr }, { XK_Super_L, KW::LSN_KW_LEFT_SUPER, nullptr }, { XK_Super_R, KW::LSN_KW_RIGHT_SUPER, nullptr },
				{ XK_Caps_Lock, KW::LSN_KW_CAPS_LOCK, nullptr }, { XK_Num_Lock, KW::LSN_KW_NUM_LOCK, nullptr }, { XK_Scroll_Lock, KW::LSN_KW_SCROLL_LOCK, nullptr },
				{ XK_Pause, KW::LSN_KW_PAUSE, nullptr }, { XK_Print, KW::LSN_KW_PRINT_SCREEN, nullptr }, { XK_Menu, KW::LSN_KW_MENU, nullptr },
				{ XK_KP_Enter, KW::LSN_KW_KEYPAD, "" }, { XK_KP_Add, KW::LSN_KW_KEYPAD, "+" }, { XK_KP_Subtract, KW::LSN_KW_KEYPAD, "-" },
				{ XK_KP_Multiply, KW::LSN_KW_KEYPAD, "*" }, { XK_KP_Divide, KW::LSN_KW_KEYPAD, "/" }, { XK_KP_Decimal, KW::LSN_KW_KEYPAD, "." },
				{ XK_KP_Delete, KW::LSN_KW_KEYPAD, "." }, { XK_KP_0, KW::LSN_KW_KEYPAD, "0" }, { XK_KP_1, KW::LSN_KW_KEYPAD, "1" }, { XK_KP_2, KW::LSN_KW_KEYPAD, "2" },
				{ XK_KP_3, KW::LSN_KW_KEYPAD, "3" }, { XK_KP_4, KW::LSN_KW_KEYPAD, "4" }, { XK_KP_5, KW::LSN_KW_KEYPAD, "5" }, { XK_KP_6, KW::LSN_KW_KEYPAD, "6" },
				{ XK_KP_7, KW::LSN_KW_KEYPAD, "7" }, { XK_KP_8, KW::LSN_KW_KEYPAD, "8" }, { XK_KP_9, KW::LSN_KW_KEYPAD, "9" }, { XK_KP_Insert, KW::LSN_KW_KEYPAD, "0" },
				{ XK_KP_End, KW::LSN_KW_KEYPAD, "1" }, { XK_KP_Down, KW::LSN_KW_KEYPAD, "2" }, { XK_KP_Next, KW::LSN_KW_KEYPAD, "3" }, { XK_KP_Left, KW::LSN_KW_KEYPAD, "4" },
				{ XK_KP_Begin, KW::LSN_KW_KEYPAD, "5" }, { XK_KP_Right, KW::LSN_KW_KEYPAD, "6" }, { XK_KP_Home, KW::LSN_KW_KEYPAD, "7" }, { XK_KP_Up, KW::LSN_KW_KEYPAD, "8" },
				{ XK_KP_Prior, KW::LSN_KW_KEYPAD, "9" },
			};
			for ( const auto & sThis : sNames ) {
				if ( sThis.ksKey != ksKey ) { continue; }
				if ( sThis.i32Word < 0 ) { return sThis.pcSymbol; }
				if ( sThis.i32Word == KW::LSN_KW_KEYPAD ) {
					try {
						std::string sSuffix = (sThis.pcSymbol && sThis.pcSymbol[0]) ? std::string( sThis.pcSymbol ) : std::string( CPortableStrings::m_pcKeyWords[KW::LSN_KW_ENTER] );
						return std::vformat( std::string_view( CPortableStrings::m_pcKeyWords[KW::LSN_KW_KEYPAD] ), std::make_format_args( sSuffix ) );
					}
					catch ( ... ) { return std::string(); }
				}
				return CPortableStrings::m_pcKeyWords[sThis.i32Word];
			}
			const char * pcName = ::XKeysymToString( ksKey );
			if ( !pcName ) { return std::string(); }
			std::string sRet = pcName;
			if ( sRet.size() == 1 ) { sRet[0] = char( std::toupper( static_cast<unsigned char>(sRet[0]) ) ); }
			return sRet;
		}

		/**
		 * Asks for a ROM and loads it.
		 */
		void											OpenRom() {
			std::string sRom = AskForRom( m_ppeEmu->DefaultRomFolder() );
			if ( sRom.size() ) { LoadRom( PathFromUtf8( sRom ), std::u16string() ); }
		}

		/**
		 * Loads and starts a ROM (or a ROM inside a ZIP file).
		 *
		 * \param _pRom The ROM or ZIP file.
		 * \param _u16Entry The ZIP entry, or empty to ask when the ZIP holds more than 1 ROM.
		 * \return Returns true if the ROM was loaded.
		 */
		bool											LoadRom( const std::filesystem::path &_pRom, std::u16string _u16Entry ) {
			if ( CPortableEmulator::IsZip( _pRom ) && _u16Entry.empty() ) {
				std::vector<std::u16string> vRoms;
				if ( !CPortableEmulator::GatherZipRoms( _pRom, vRoms ) || vRoms.empty() ) {
					std::fprintf( stderr, "\"%s\" contains no .NES ROMs.\n", _pRom.string().c_str() );
					return false;
				}
				_u16Entry = AskForZipEntry( vRoms );
				if ( _u16Entry.empty() ) { return false; }
			}
			std::string sError;
			if ( !m_ppeEmu->LoadRomFile( _pRom, _u16Entry, sError ) ) {
				std::fprintf( stderr, "Failed to load \"%s\": %s\n", _pRom.string().c_str(), sError.c_str() );
				m_bRunning = false;
				return false;
			}
			m_u16LastRom = m_ppeEmu->RomPath();
			{
				std::error_code ecError;
				std::filesystem::path pAbs = std::filesystem::absolute( _pRom, ecError );
				m_ppeEmu->Options().wsDefaultRomPath = (ecError ? _pRom : pAbs).parent_path().wstring();
			}
			m_ppeEmu->SaveSettings();

			std::string sTitle = std::string( CPortableStrings::m_pcBeesNes ) + ": " + ToUtf8( CUtilities::NoExtension( m_ppeEmu->RomName() ) );
			if ( const char * pcNote = m_ppeEmu->SupportNote() ) { sTitle += std::string( " (" ) + pcNote + ")"; }
			m_lwWindow.SetTitle( sTitle );
			m_dShownRatio = m_ppeEmu->Ratio();
			m_lwWindow.SetSource( m_ppeEmu->Height(), m_dShownRatio );
			m_ui64Frame = ~0ULL;
			m_vFrame.clear();
			m_ppeEmu->SetInBackground( !m_lwWindow.Focused() );
			CLinuxInputDialogs::ResolveCheatsFromOtherRom( Context(), m_ppeEmu->CheatManager() );
			m_ppeEmu->Start();
			m_bRunning = true;
			return true;
		}
	};

}	// namespace lsn

/**
 * The program entry point.
 *
 * \param _iArgC The number of arguments.
 * \param _ppcArgV The arguments.
 * \return Returns 0 on success.
 */
int main( int _iArgC, char ** _ppcArgV ) {
	// UTF-8 text in the menus needs a UTF-8 character locale (only LC_CTYPE; numbers stay in the "C" format).
	const char * pcLocale = std::setlocale( LC_CTYPE, "" );
	if ( !pcLocale || std::strcmp( ::nl_langinfo( CODESET ), "UTF-8" ) != 0 || !::XSupportsLocale() ) { std::setlocale( LC_CTYPE, "C.UTF-8" ); }
	::XSetLocaleModifiers( "" );
	std::unique_ptr<lsn::CLinuxApp> plaApp = std::make_unique<lsn::CLinuxApp>();
	return plaApp->Run( _iArgC, _ppcArgV );
}

#endif	// #ifdef __linux__
