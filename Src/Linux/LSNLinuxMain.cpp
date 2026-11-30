/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The Linux (X11) front end.  Software rendering only; no audio or input yet.
 *
 * Usage: BeesNES [rom.nes]  (without an argument, a zenity file dialog is shown if zenity is installed).
 */

#ifdef __linux__

#include "../Portable/LSNPortableEmulator.h"
#include "../Utilities/LSNUtilities.h"

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>

#include <algorithm>
#include <chrono>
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
	 * Description: An X11 window that shows the emulator's frames, scaled (nearest neighbor) and letterboxed to the window size.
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
		 * \param _ui32Width The initial client width.
		 * \param _ui32Height The initial client height.
		 * \param _sTitle The window title (UTF-8).
		 * \return Returns true if the window was created.
		 */
		bool											Create( uint32_t _ui32Width, uint32_t _ui32Height, const std::string &_sTitle ) {
			m_pdDisplay = ::XOpenDisplay( nullptr );
			if ( !m_pdDisplay ) { return false; }
			int iScreen = DefaultScreen( m_pdDisplay );
			m_pvVisual = DefaultVisual( m_pdDisplay, iScreen );
			m_iDepth = DefaultDepth( m_pdDisplay, iScreen );
			if ( m_pvVisual->c_class != TrueColor || (m_iDepth != 24 && m_iDepth != 32) ) {
				std::fprintf( stderr, "BeesNES needs a 24- or 32-bit TrueColor display.\n" );
				return false;
			}
			m_wWindow = ::XCreateSimpleWindow( m_pdDisplay, RootWindow( m_pdDisplay, iScreen ), 0, 0, _ui32Width, _ui32Height, 0,
				BlackPixel( m_pdDisplay, iScreen ), BlackPixel( m_pdDisplay, iScreen ) );
			::XSelectInput( m_pdDisplay, m_wWindow, ExposureMask | StructureNotifyMask | KeyPressMask );
			m_aDeleteWindow = ::XInternAtom( m_pdDisplay, "WM_DELETE_WINDOW", False );
			::XSetWMProtocols( m_pdDisplay, m_wWindow, &m_aDeleteWindow, 1 );
			SetTitle( _sTitle );
			m_gcGc = DefaultGC( m_pdDisplay, iScreen );
			::XMapWindow( m_pdDisplay, m_wWindow );
			m_ui32ClientW = _ui32Width;
			m_ui32ClientH = _ui32Height;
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
						if ( uint32_t( eEvent.xconfigure.width ) != m_ui32ClientW || uint32_t( eEvent.xconfigure.height ) != m_ui32ClientH ) {
							m_ui32ClientW = uint32_t( std::max( eEvent.xconfigure.width, 1 ) );
							m_ui32ClientH = uint32_t( std::max( eEvent.xconfigure.height, 1 ) );
							m_bDirty = true;
						}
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
		 * Draws a frame, scaled to fit the window at the given aspect ratio.
		 *
		 * \param _pui32Src The BGRA source pixels.
		 * \param _ui32SrcW The source width.
		 * \param _ui32SrcH The source height.
		 * \param _dRatio The display aspect ratio.
		 */
		void											Draw( const uint32_t * _pui32Src, uint32_t _ui32SrcW, uint32_t _ui32SrcH, double _dRatio ) {
			if ( !_ui32SrcW || !_ui32SrcH ) { return; }
			if ( !m_piImage || uint32_t( m_piImage->width ) != m_ui32ClientW || uint32_t( m_piImage->height ) != m_ui32ClientH ) {
				if ( !CreateImage() ) { return; }
			}
			// Letterbox.
			uint32_t ui32DstW = m_ui32ClientW, ui32DstH = uint32_t( m_ui32ClientW / _dRatio );
			if ( ui32DstH > m_ui32ClientH ) {
				ui32DstH = m_ui32ClientH;
				ui32DstW = std::min( m_ui32ClientW, uint32_t( m_ui32ClientH * _dRatio ) );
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
			std::memset( pui32Dst, 0, size_t( m_piImage->bytes_per_line ) * m_ui32ClientH );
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
		/** Destination X to source X. */
		std::vector<uint32_t>							m_vXMap;
		/** The source width m_vXMap was made for. */
		uint32_t										m_ui32MapSrcW = 0;
		/** Set when the window must be redrawn. */
		bool											m_bDirty = true;


		// == Functions.
		/**
		 * Creates the client-sized XImage.
		 *
		 * \return Returns true if the image was created.
		 */
		bool											CreateImage() {
			DestroyImage();
			char * pcData = static_cast<char *>(std::malloc( size_t( m_ui32ClientW ) * m_ui32ClientH * sizeof( uint32_t ) ));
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
	 * Gets the writable data folder ($XDG_DATA_HOME/BeesNES or ~/.local/share/BeesNES).
	 *
	 * \return Returns the data folder.
	 */
	static std::filesystem::path						DataFolder() {
		const char * pcXdg = std::getenv( "XDG_DATA_HOME" );
		if ( pcXdg && (*pcXdg) ) { return std::filesystem::path( pcXdg ) / "BeesNES"; }
		const char * pcHome = std::getenv( "HOME" );
		if ( pcHome && (*pcHome) ) { return std::filesystem::path( pcHome ) / ".local" / "share" / "BeesNES"; }
		return ExeFolder();
	}

	/**
	 * Asks for a ROM with zenity, if it is installed.
	 *
	 * \return Returns the selected path or an empty string.
	 */
	static std::string									AskForRom() {
		FILE * pfPipe = ::popen( "zenity --file-selection --title=\"Open ROM\" --file-filter=\"NES ROMs | *.nes *.NES\" 2>/dev/null", "r" );
		if ( !pfPipe ) { return std::string(); }
		std::string sRet;
		char szBuffer[1024];
		while ( std::fgets( szBuffer, sizeof( szBuffer ), pfPipe ) ) { sRet += szBuffer; }
		::pclose( pfPipe );
		while ( sRet.size() && (sRet.back() == '\n' || sRet.back() == '\r') ) { sRet.pop_back(); }
		return sRet;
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
	std::string sRom = _iArgC > 1 ? std::string( _ppcArgV[1] ) : lsn::AskForRom();
	if ( sRom.empty() ) {
		std::fprintf( stderr, "Usage: %s <rom.nes>\n", _iArgC ? _ppcArgV[0] : "BeesNES" );
		return 1;
	}

	const std::filesystem::path pRes = lsn::ResFolder();
	const std::filesystem::path pData = lsn::DataFolder();
	lsn::CPortableEmulator::LoadDatabase( pRes, pData );
	std::unique_ptr<lsn::CPortableEmulator> ppeEmu = std::make_unique<lsn::CPortableEmulator>();
	std::string sError;
	if ( !ppeEmu->LoadRomFile( std::filesystem::u8path( sRom ), pRes, pData / "Saves", sError ) ) {
		std::fprintf( stderr, "Failed to load \"%s\": %s\n", sRom.c_str(), sError.c_str() );
		return 1;
	}

	lsn::CLinuxWindow lwWindow;
	const uint32_t ui32H = ppeEmu->Height() * 2;
	const uint32_t ui32W = uint32_t( ui32H * ppeEmu->Ratio() + 0.5 );
	std::string sTitle = "BeesNES: " + std::string( reinterpret_cast<const char *>(lsn::CUtilities::Utf16ToUtf8( lsn::CUtilities::NoExtension( ppeEmu->RomName() ).c_str() ).c_str()) );
	if ( !lwWindow.Create( ui32W, ui32H, sTitle ) ) {
		std::fprintf( stderr, "Unable to open an X11 window (is DISPLAY set?).\n" );
		return 1;
	}

	ppeEmu->Start();
	std::vector<uint32_t> vFrame;
	uint64_t ui64Frame = ~0ULL;
	// BEESNES_FPS=1 prints the emulated frame rate once per second.
	const bool bShowFps = std::getenv( "BEESNES_FPS" ) != nullptr;
	auto aFpsTime = std::chrono::steady_clock::now();
	uint64_t ui64FpsFrame = 0;
	while ( lwWindow.PumpEvents() ) {
		const bool bNew = ppeEmu->CopyFrame( vFrame, ui64Frame );
		if ( bShowFps && bNew ) {
			const auto aNow = std::chrono::steady_clock::now();
			const double dSecs = std::chrono::duration<double>( aNow - aFpsTime ).count();
			if ( dSecs >= 1.0 ) {
				std::fprintf( stderr, "FPS: %.2f\n", double( ui64Frame - ui64FpsFrame ) / dSecs );
				aFpsTime = aNow;
				ui64FpsFrame = ui64Frame;
			}
		}
		if ( bNew || lwWindow.Dirty() ) {
			lwWindow.Draw( vFrame.data(), ppeEmu->Width(), ppeEmu->Height(), ppeEmu->Ratio() );
		}
		std::this_thread::sleep_for( std::chrono::milliseconds( 2 ) );
	}
	ppeEmu->Stop();
	return 0;
}

#endif	// #ifdef __linux__
