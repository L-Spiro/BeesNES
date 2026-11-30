/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The Linux (X11) front end.  Software rendering, OpenAL audio, no input yet.
 *
 * Usage: BeesNES [rom.nes|rom.zip]  (without an argument, a zenity file dialog is shown if zenity is installed).
 */

#ifdef __linux__

#include "../Portable/LSNPortableEmulator.h"
#include "../Portable/LSNPortableSettings.h"
#include "../Utilities/LSNUtilities.h"

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

namespace lsn {

	/**
	 * Class CLinuxWindow
	 * \brief An X11 window that shows the emulator's frames.
	 *
	 * Description: An X11 window that shows the emulator's frames, scaled (nearest neighbor).  The window resizes in steps of
	 *	1/8 scale, as on Windows.
	 */
	class CLinuxWindow {
	public :
		CLinuxWindow() {}
		~CLinuxWindow() {
			DestroyImage();
			if ( m_pdDisplay ) {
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
		 * \param _sTitle The window title (UTF-8).
		 * \return Returns true if the window was created.
		 */
		bool											Create( uint32_t _ui32SrcHeight, double _dRatio, double _dScale, const std::string &_sTitle ) {
			m_pdDisplay = ::XOpenDisplay( nullptr );
			if ( !m_pdDisplay ) { return false; }
			int iScreen = DefaultScreen( m_pdDisplay );
			m_pvVisual = DefaultVisual( m_pdDisplay, iScreen );
			m_iDepth = DefaultDepth( m_pdDisplay, iScreen );
			if ( m_pvVisual->c_class != TrueColor || (m_iDepth != 24 && m_iDepth != 32) ) {
				std::fprintf( stderr, "BeesNES needs a 24- or 32-bit TrueColor display.\n" );
				return false;
			}
			m_ui32SrcHeight = std::max( _ui32SrcHeight, 1U );
			m_dRatio = _dRatio > 0.0 ? _dRatio : (4.0 / 3.0);
			m_dScale = CPortableSettings::SnapScale( _dScale );
			m_ui32ClientW = FinalWidth( m_dScale );
			m_ui32ClientH = FinalHeight( m_dScale );

			m_wWindow = ::XCreateSimpleWindow( m_pdDisplay, RootWindow( m_pdDisplay, iScreen ), 0, 0, m_ui32ClientW, m_ui32ClientH, 0,
				BlackPixel( m_pdDisplay, iScreen ), BlackPixel( m_pdDisplay, iScreen ) );
			::XSelectInput( m_pdDisplay, m_wWindow, ExposureMask | StructureNotifyMask | KeyPressMask | FocusChangeMask );
			m_aDeleteWindow = ::XInternAtom( m_pdDisplay, "WM_DELETE_WINDOW", False );
			::XSetWMProtocols( m_pdDisplay, m_wWindow, &m_aDeleteWindow, 1 );
			SetTitle( _sTitle );
			SetSizeHints();
			m_gcGc = DefaultGC( m_pdDisplay, iScreen );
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
		 * Handles pending window events.
		 *
		 * \return Returns false when the window should close.
		 */
		bool											PumpEvents() {
			while ( ::XPending( m_pdDisplay ) ) {
				XEvent eEvent;
				::XNextEvent( m_pdDisplay, &eEvent );
				switch ( eEvent.type ) {
					case Expose : {
						m_bDirty = true;
						break;
					}
					case ConfigureNotify : {
						uint32_t ui32W = uint32_t( std::max( eEvent.xconfigure.width, 1 ) );
						uint32_t ui32H = uint32_t( std::max( eEvent.xconfigure.height, 1 ) );
						if ( ui32W != m_ui32ClientW || ui32H != m_ui32ClientH ) {
							Snap( ui32W, ui32H );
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
					case KeyPress : {
						if ( ::XLookupKeysym( &eEvent.xkey, 0 ) == XK_Escape ) { return false; }
						break;
					}
					case ClientMessage : {
						if ( Atom( eEvent.xclient.data.l[0] ) == m_aDeleteWindow ) { return false; }
						break;
					}
					default : {}
				}
			}
			return true;
		}

		/**
		 * Draws a frame, scaled to fit the window at the window's aspect ratio.
		 *
		 * \param _pui32Src The BGRA source pixels.
		 * \param _ui32SrcW The source width.
		 * \param _ui32SrcH The source height.
		 */
		void											Draw( const uint32_t * _pui32Src, uint32_t _ui32SrcW, uint32_t _ui32SrcH ) {
			if ( !_ui32SrcW || !_ui32SrcH || !_pui32Src ) { return; }
			if ( !m_piImage || uint32_t( m_piImage->width ) != m_ui32ClientW || uint32_t( m_piImage->height ) != m_ui32ClientH ) {
				if ( !CreateImage() ) { return; }
			}
			// Letterbox (only needed while the window manager has not yet applied the snapped size).
			uint32_t ui32DstW = m_ui32ClientW, ui32DstH = uint32_t( std::round( m_ui32ClientW / m_dRatio ) );
			if ( ui32DstH > m_ui32ClientH ) {
				ui32DstH = m_ui32ClientH;
				ui32DstW = std::min( m_ui32ClientW, uint32_t( std::round( m_ui32ClientH * m_dRatio ) ) );
			}
			ui32DstW = std::max( ui32DstW, 1U );
			ui32DstH = std::max( ui32DstH, 1U );
			const uint32_t ui32X0 = (m_ui32ClientW - ui32DstW) / 2, ui32Y0 = (m_ui32ClientH - ui32DstH) / 2;

			if ( m_vXMap.size() != ui32DstW || m_ui32MapSrcW != _ui32SrcW ) {
				m_vXMap.resize( ui32DstW );
				for ( uint32_t X = 0; X < ui32DstW; ++X ) { m_vXMap[X] = uint32_t( uint64_t( X ) * _ui32SrcW / ui32DstW ); }
				m_ui32MapSrcW = _ui32SrcW;
			}

			const size_t sStride = size_t( m_piImage->bytes_per_line ) / sizeof( uint32_t );
			uint32_t * pui32Dst = reinterpret_cast<uint32_t *>(m_piImage->data);
			if ( ui32DstW != m_ui32ClientW || ui32DstH != m_ui32ClientH ) {
				std::memset( pui32Dst, 0, size_t( m_piImage->bytes_per_line ) * m_ui32ClientH );
			}
			const uint32_t * pui32XMap = m_vXMap.data();
			for ( uint32_t Y = 0; Y < ui32DstH; ++Y ) {
				const uint32_t * pui32SrcRow = _pui32Src + size_t( uint64_t( Y ) * _ui32SrcH / ui32DstH ) * _ui32SrcW;
				uint32_t * pui32DstRow = pui32Dst + (ui32Y0 + Y) * sStride + ui32X0;
				for ( uint32_t X = 0; X < ui32DstW; ++X ) {
					pui32DstRow[X] = pui32SrcRow[pui32XMap[X]];
				}
			}
			::XPutImage( m_pdDisplay, m_wWindow, m_gcGc, m_piImage, 0, 0, 0, 0, m_ui32ClientW, m_ui32ClientH );
			::XFlush( m_pdDisplay );
			m_bDirty = false;
		}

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
		 * Gets the current (snapped) scale.
		 *
		 * \return Returns the current scale.
		 */
		inline double									Scale() const { return m_dScale; }

		/**
		 * Gets the client width for a scale (as CMainWindow::FinalWidth() on Windows).
		 *
		 * \param _dScale The scale.
		 * \return Returns the client width.
		 */
		uint32_t										FinalWidth( double _dScale ) const {
			return std::max( uint32_t( std::round( m_ui32SrcHeight * _dScale * m_dRatio ) ), 1U );
		}

		/**
		 * Gets the client height for a scale (as CMainWindow::FinalHeight() on Windows).
		 *
		 * \param _dScale The scale.
		 * \return Returns the client height.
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
		/** The graphics context. */
		GC												m_gcGc = nullptr;
		/** The window-close message atom. */
		Atom											m_aDeleteWindow = 0;
		/** The window-sized back buffer. */
		XImage *										m_piImage = nullptr;
		/** The display depth. */
		int												m_iDepth = 24;
		/** The client width. */
		uint32_t										m_ui32ClientW = 0;
		/** The client height. */
		uint32_t										m_ui32ClientH = 0;
		/** The emulator's frame height. */
		uint32_t										m_ui32SrcHeight = 240;
		/** The display aspect ratio. */
		double											m_dRatio = 4.0 / 3.0;
		/** The current scale. */
		double											m_dScale = 3.0;
		/** Destination X to source X. */
		std::vector<uint32_t>							m_vXMap;
		/** The source width m_vXMap was made for. */
		uint32_t										m_ui32MapSrcW = 0;
		/** Set when the window must be redrawn. */
		bool											m_bDirty = true;
		/** Set while the window has the focus. */
		bool											m_bFocused = true;


		// == Functions.
		/**
		 * Tells the window manager to resize in steps of 1/8 scale at a fixed aspect ratio.
		 */
		void											SetSizeHints() {
			XSizeHints * pshHints = ::XAllocSizeHints();
			if ( !pshHints ) { return; }
			pshHints->flags = PMinSize | PResizeInc | PAspect | PBaseSize;
			pshHints->min_width = int( FinalWidth( 1.0 / CPortableSettings::LSN_PORTABLE_SCALE_STEPS ) );
			pshHints->min_height = int( FinalHeight( 1.0 / CPortableSettings::LSN_PORTABLE_SCALE_STEPS ) );
			pshHints->base_width = 0;
			pshHints->base_height = 0;
			// Window managers want whole-pixel increments; the height step is exact and Snap() corrects the width.
			pshHints->width_inc = std::max( int( std::round( FinalWidth( 1.0 ) / CPortableSettings::LSN_PORTABLE_SCALE_STEPS ) ), 1 );
			pshHints->height_inc = std::max( int( std::round( FinalHeight( 1.0 ) / CPortableSettings::LSN_PORTABLE_SCALE_STEPS ) ), 1 );
			pshHints->min_aspect.x = pshHints->max_aspect.x = int( FinalWidth( 1.0 ) );
			pshHints->min_aspect.y = pshHints->max_aspect.y = int( FinalHeight( 1.0 ) );
			::XSetWMNormalHints( m_pdDisplay, m_wWindow, pshHints );
			::XFree( pshHints );
		}

		/**
		 * Snaps a new client size to the nearest scale step (as CMainWindow::Sizing() on Windows) and resizes the window if needed.
		 *
		 * \param _ui32W The new client width.
		 * \param _ui32H The new client height.
		 */
		void											Snap( uint32_t _ui32W, uint32_t _ui32H ) {
			// Use whichever dimension changed more (dragging a horizontal edge sets the height, a vertical edge the width).
			const double dScaleH = double( _ui32H ) / FinalHeight( 1.0 );
			const double dScaleW = double( _ui32W ) / FinalWidth( 1.0 );
			const double dChangeH = std::fabs( double( _ui32H ) - double( m_ui32ClientH ) ) / FinalHeight( 1.0 );
			const double dChangeW = std::fabs( double( _ui32W ) - double( m_ui32ClientW ) ) / FinalWidth( 1.0 );
			m_dScale = CPortableSettings::SnapScale( dChangeH >= dChangeW ? dScaleH : dScaleW );

			m_ui32ClientW = _ui32W;
			m_ui32ClientH = _ui32H;
			m_bDirty = true;
			const uint32_t ui32W = FinalWidth( m_dScale ), ui32H = FinalHeight( m_dScale );
			if ( ui32W != _ui32W || ui32H != _ui32H ) {
				::XResizeWindow( m_pdDisplay, m_wWindow, ui32W, ui32H );
			}
		}

		/**
		 * Creates the client-sized XImage.
		 *
		 * \return Returns true if the image was created.
		 */
		bool											CreateImage() {
			DestroyImage();
			char * pcData = static_cast<char *>(std::calloc( size_t( m_ui32ClientW ) * m_ui32ClientH, sizeof( uint32_t ) ));
			if ( !pcData ) { return false; }
			m_piImage = ::XCreateImage( m_pdDisplay, m_pvVisual, unsigned( m_iDepth ), ZPixmap, 0, pcData, m_ui32ClientW, m_ui32ClientH, 32, 0 );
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
	 * Asks for a ROM with zenity, if it is installed.
	 *
	 * \param _pStartFolder The folder in which to start.
	 * \return Returns the selected path or an empty string.
	 */
	static std::string									AskForRom( const std::filesystem::path &_pStartFolder ) {
		std::string sCmd = "zenity --file-selection --title=\"Open ROM\" --file-filter=\"NES ROMs | *.nes *.NES *.zip *.ZIP\"";
		if ( !_pStartFolder.empty() ) {
			sCmd += " --filename=" + ShellQuote( (_pStartFolder / "").string() );
		}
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
		std::string sCmd = "zenity --list --title=\"Select ROM\" --text=\"The ZIP file contains more than 1 ROM.\" --column=ROM --hide-header";
		for ( const auto & aThis : _vRoms ) {
			std::u8string u8Name = CUtilities::Utf16ToUtf8( aThis.c_str() );
			sCmd += " " + ShellQuote( std::string( u8Name.begin(), u8Name.end() ) );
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

}	// namespace lsn

/**
 * The program entry point.
 *
 * \param _iArgC The number of arguments.
 * \param _ppcArgV The arguments.
 * \return Returns 0 on success.
 */
int main( int _iArgC, char ** _ppcArgV ) {
	const std::filesystem::path pRes = lsn::ResFolder();
	const std::filesystem::path pData = lsn::XdgFolder( "XDG_DATA_HOME", ".local/share" );
	const std::filesystem::path pSettingsFile = lsn::XdgFolder( "XDG_CONFIG_HOME", ".config" ) / "BeesNES.json";

	lsn::CPortableSettings psSettings;
	psSettings.Load( pSettingsFile );

	std::string sRom = _iArgC > 1 ? std::string( _ppcArgV[1] ) : lsn::AskForRom( std::filesystem::path( psSettings.u16DefaultRomPath ) );
	if ( sRom.empty() ) {
		std::fprintf( stderr, "Usage: %s <rom.nes|rom.zip>\n", _iArgC ? _ppcArgV[0] : "BeesNES" );
		return 1;
	}
	const std::filesystem::path pRom = std::filesystem::u8path( sRom );
	std::u16string u16Entry;
	if ( lsn::CPortableEmulator::IsZip( pRom ) ) {
		std::vector<std::u16string> vRoms;
		if ( !lsn::CPortableEmulator::GatherZipRoms( pRom, vRoms ) || vRoms.empty() ) {
			std::fprintf( stderr, "\"%s\" contains no .NES ROMs.\n", sRom.c_str() );
			return 1;
		}
		u16Entry = lsn::AskForZipEntry( vRoms );
		if ( u16Entry.empty() ) { return 0; }
	}

	lsn::CPortableEmulator::LoadDatabase( pRes, pData );
	if ( !lsn::CPortableEmulator::InitializeAudio() ) {
		std::fprintf( stderr, "Unable to start audio; continuing without it.\n" );
	}
	std::unique_ptr<lsn::CPortableEmulator> ppeEmu = std::make_unique<lsn::CPortableEmulator>();
	ppeEmu->SetAudioOptions( psSettings.aoAudio );
	std::string sError;
	if ( !ppeEmu->LoadRomFile( pRom, u16Entry, pRes, pData / "Saves", sError ) ) {
		std::fprintf( stderr, "Failed to load \"%s\": %s\n", sRom.c_str(), sError.c_str() );
		ppeEmu.reset();
		lsn::CPortableEmulator::ShutdownAudio();
		return 1;
	}
	psSettings.AddRecent( ppeEmu->RomPath() );
	{
		std::error_code ecError;
		std::filesystem::path pAbs = std::filesystem::absolute( pRom, ecError );
		psSettings.u16DefaultRomPath = (ecError ? pRom : pAbs).parent_path().u16string();
	}
	psSettings.Save( pSettingsFile );

	lsn::CLinuxWindow lwWindow;
	std::u8string u8Name = lsn::CUtilities::Utf16ToUtf8( lsn::CUtilities::NoExtension( ppeEmu->RomName() ).c_str() );
	std::string sTitle = "BeesNES: " + std::string( u8Name.begin(), u8Name.end() );
	if ( !lwWindow.Create( ppeEmu->Height(), ppeEmu->Ratio(), psSettings.dScale, sTitle ) ) {
		std::fprintf( stderr, "Unable to open an X11 window (is DISPLAY set?).\n" );
		ppeEmu.reset();
		lsn::CPortableEmulator::ShutdownAudio();
		return 1;
	}

	ppeEmu->Start();
	std::vector<uint32_t> vFrame;
	uint64_t ui64Frame = ~0ULL;
	// BEESNES_FPS=1 prints the emulated frame rate once per second.
	const bool bShowFps = std::getenv( "BEESNES_FPS" ) != nullptr;
	auto aFpsTime = std::chrono::steady_clock::now();
	uint64_t ui64FpsFrame = 0;
	bool bFocused = true;
	while ( lwWindow.PumpEvents() ) {
		if ( bFocused != lwWindow.Focused() ) {
			bFocused = lwWindow.Focused();
			ppeEmu->SetInBackground( !bFocused );
		}
		const bool bNew = ppeEmu->CopyFrame( vFrame, ui64Frame );
		if ( bShowFps && bNew ) {
			const auto aNow = std::chrono::steady_clock::now();
			const double dSecs = std::chrono::duration<double>( aNow - aFpsTime ).count();
			if ( dSecs >= 1.0 ) {
				std::fprintf( stderr, "FPS: %.2f, %llu long gaps, longest gap %.1f ms\n", double( ui64Frame - ui64FpsFrame ) / dSecs,
					static_cast<unsigned long long>(ppeEmu->LongGaps()), ppeEmu->MaxGapMicros() / 1000.0 );
				aFpsTime = aNow;
				ui64FpsFrame = ui64Frame;
			}
		}
		if ( bNew || lwWindow.Dirty() ) {
			lwWindow.Draw( vFrame.data(), ppeEmu->Width(), ppeEmu->Height() );
		}
		std::this_thread::sleep_for( std::chrono::milliseconds( 2 ) );
	}
	ppeEmu->Stop();
	ppeEmu.reset();
	lsn::CPortableEmulator::ShutdownAudio();

	psSettings.dScale = lwWindow.Scale();
	psSettings.Save( pSettingsFile );
	return 0;
}

#endif	// #ifdef __linux__
