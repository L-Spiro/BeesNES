/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: A minimal, platform-neutral emulator host (no audio, input, or GPU).  Loads a ROM, runs it on its own thread, and
 *	converts each finished frame to 32-bit BGRA pixels that a platform front end can blit.
 */

#include "LSNPortableEmulator.h"
#include "../Audio/LSNAudio.h"
#include "../Database/LSNDatabase.h"
#include "../Display/LSNDisplayClient.h"
#include "../File/LSNZipFile.h"
#include "../Utilities/LSNUtilities.h"
#include "LSNPortableSystems.h"
#include "../Utilities/LSNScopedNoSubnormals.h"

#include <chrono>
#ifdef __APPLE__
#include <pthread/qos.h>
#endif	// #ifdef __APPLE__
#include <fstream>
#include <iterator>

namespace lsn {

	/** The built-in palette (2C02G_wiki.pal, no emphasis), used when no palette file can be found. */
	static const uint32_t g_ui32BuiltInPalette[64] = {
		0x626262, 0x001FB2, 0x2404C8, 0x5200B2, 0x730076, 0x800024, 0x730B00, 0x522800,
		0x244400, 0x005700, 0x005C00, 0x005324, 0x003C76, 0x000000, 0x000000, 0x000000,
		0xABABAB, 0x0D57FF, 0x4B30FF, 0x8A13FF, 0xBC08D6, 0xD21269, 0xC72E00, 0x9D5400,
		0x607B00, 0x209800, 0x00A300, 0x009942, 0x007DB4, 0x000000, 0x000000, 0x000000,
		0xFFFFFF, 0x53AEFF, 0x9085FF, 0xD365FF, 0xFF57FF, 0xFF5DCF, 0xFF7757, 0xFA9E00,
		0xBDC700, 0x7AE700, 0x43F611, 0x26EF7E, 0x2CD5F6, 0x4E4E4E, 0x000000, 0x000000,
		0xFFFFFF, 0xB6E1FF, 0xCED1FF, 0xE9C3FF, 0xFFBCFF, 0xFFBDF4, 0xFFC6C3, 0xFFD59A,
		0xE9E681, 0xCEF481, 0xB6FB9A, 0xA9FAC3, 0xA9F0F4, 0xB8B8B8, 0x000000, 0x000000,
	};

	CPortableEmulator::CPortableEmulator() :
		m_ui64Frame( 0 ),
		m_abStop( false ),
		m_abInBackground( false ),
		m_aui64LongGaps( 0 ),
		m_aui64MaxGapUs( 0 ),
		m_ui32Width( 256 ),
		m_ui32Height( 240 ),
		m_dRatio( 4.0 / 3.0 ) {
		for ( size_t I = 0; I < std::size( m_ui32Palette ); ++I ) {
			m_ui32Palette[I] = 0xFF000000 | g_ui32BuiltInPalette[I&0x3F];
		}
	}
	CPortableEmulator::~CPortableEmulator() {
		Stop();
		if ( m_psbSystem ) {
			if ( m_psbSystem->GetDisplayClient() ) {
				m_psbSystem->GetDisplayClient()->SetDisplayHost( nullptr );
			}
			m_psbSystem->CloseRom();
		}
	}

	// == Functions.
	/**
	 * Loads a ROM file (.nes, or a .nes inside a .zip) and prepares the matching system.  Stops any running ROM first.
	 *
	 * \param _pRomPath The ROM or ZIP file to load.
	 * \param _u16ZipEntry For a ZIP file, the entry to load (see GatherZipRoms()).  If empty, the ZIP must hold exactly 1 ROM.
	 * \param _pResFolder The folder containing the Palettes/ folder.  The built-in palette is used if it cannot be found.
	 * \param _pSaveFolder The folder in which to store battery saves.
	 * \param _sError Receives a description of any error.
	 * \return Returns true if the ROM was loaded.
	 */
	bool CPortableEmulator::LoadRomFile( const std::filesystem::path &_pRomPath, const std::u16string &_u16ZipEntry, const std::filesystem::path &_pResFolder, const std::filesystem::path &_pSaveFolder, std::string &_sError ) {
		Stop();
		std::vector<uint8_t> vFile;
		std::u16string u16Path = _pRomPath.generic_u16string();
		if ( IsZip( _pRomPath ) ) {
			// As on Windows: the ROM is extracted to memory and its path is "archive.zip{file.nes}".
			std::u16string u16Entry = _u16ZipEntry;
			if ( u16Entry.empty() ) {
				std::vector<std::u16string> vRoms;
				if ( !GatherZipRoms( _pRomPath, vRoms ) ) {
					_sError = "Unable to open the ZIP file.";
					return false;
				}
				if ( vRoms.size() != 1 ) {
					_sError = vRoms.empty() ? "The ZIP file contains no .NES ROMs." : "The ZIP file contains more than 1 ROM; select one.";
					return false;
				}
				u16Entry = vRoms[0];
			}
			CZipFile zfFile;
			if ( !zfFile.Open( _pRomPath ) || !zfFile.ExtractToMemory( u16Entry, vFile ) ) {
				_sError = "Unable to extract the ROM from the ZIP file.";
				return false;
			}
			u16Path += u"{";
			u16Path += u16Entry;
			u16Path += u"}";
		}
		else {
			std::ifstream ifFile( _pRomPath, std::ios::binary );
			if ( !ifFile ) {
				_sError = "Unable to open the ROM file.";
				return false;
			}
			vFile.assign( std::istreambuf_iterator<char>( ifFile ), std::istreambuf_iterator<char>() );
		}

		LSN_ROM rRom;
		if ( !CSystemBase::LoadRom( vFile, rRom, u16Path ) ) {
			_sError = "Not a valid .NES ROM.";
			return false;
		}

		LSN_PPU_METRICS pmRegion = rRom.riInfo.pmConsoleRegion;
		if ( size_t( pmRegion ) >= LSN_PM_CONSOLE_TOTAL ) { pmRegion = LSN_PM_NTSC_M; }

		// Battery saves.
		{
			std::error_code ecError;
			std::filesystem::create_directories( _pSaveFolder, ecError );
			std::filesystem::path pSave = _pSaveFolder / std::filesystem::path( rRom.riInfo.s16RomName ).stem();
			rRom.wsSaveFolder = _pSaveFolder.wstring();
			rRom.u16SaveFilePrefix = pSave.generic_u16string();
		}
		m_u16RomName = rRom.riInfo.s16RomName;
		m_u16RomPath = u16Path;

		if ( m_psbSystem ) {
			if ( m_psbSystem->GetDisplayClient() ) {
				m_psbSystem->GetDisplayClient()->SetDisplayHost( nullptr );
			}
			m_psbSystem->CloseRom();
			m_psbSystem.reset();
		}
		m_psbSystem = CreateSystem( pmRegion );
		if ( !m_psbSystem || !m_psbSystem->GetDisplayClient() ) {
			_sError = "Unable to create the system.";
			m_psbSystem.reset();
			return false;
		}
		LoadPalette( pmRegion, _pResFolder );

		CDisplayClient * pdcClient = m_psbSystem->GetDisplayClient();
		m_ui32Width = pdcClient->DisplayWidth();
		m_ui32Height = pdcClient->DisplayHeight();
		m_dRatio = pdcClient->DisplayRatio();
		m_vRender.assign( size_t( m_ui32Width ) * m_ui32Height, 0x0F );
		{
			std::lock_guard<std::mutex> lgLock( m_mFront );
			m_vFront.assign( m_vRender.size(), m_ui32Palette[0x0F] );
			m_ui64Frame = 0;
		}
		pdcClient->SetDisplayHost( this );
		pdcClient->SetRenderTarget( reinterpret_cast<uint8_t *>(m_vRender.data()), size_t( m_ui32Width ) * sizeof( uint16_t ), CDisplayClient::LSN_POF_9BIT_PALETTE, false );
		m_psbSystem->SetInputPoller( &m_ipPoller );

		if ( !m_psbSystem->LoadRom( rRom ) ) {
			_sError = "The system could not load the ROM.";
			m_psbSystem.reset();
			return false;
		}
		// As CBeesNes::ApplyAudioOptions().
		CAudio::SetOutputSettings( m_aoAudio );
		m_psbSystem->SetAudioOptions( m_aoAudio );
		m_psbSystem->SetInBackground( m_abInBackground );
		m_psbSystem->ResetState( false );
		return true;
	}

	/**
	 * Determines whether a file is a ZIP file (by extension).
	 *
	 * \param _pPath The file path.
	 * \return Returns true if the file has a .zip extension.
	 */
	bool CPortableEmulator::IsZip( const std::filesystem::path &_pPath ) {
		return CUtilities::StringCmpUtf16_IgnoreCase( _pPath.extension().u16string(), u".zip" );
	}

	/**
	 * Gets the ROMs (.nes files) inside a ZIP file.
	 *
	 * \param _pZip The ZIP file.
	 * \param _vRoms Receives the entry names.
	 * \return Returns true if the ZIP file was read.
	 */
	bool CPortableEmulator::GatherZipRoms( const std::filesystem::path &_pZip, std::vector<std::u16string> &_vRoms ) {
		_vRoms.clear();
		CZipFile zfFile;
		if ( !zfFile.Open( _pZip ) ) { return false; }
		std::vector<std::u16string> vFiles;
		if ( !zfFile.GatherArchiveFiles( vFiles ) ) { return false; }
		for ( const auto & aThis : vFiles ) {
			if ( CUtilities::StringCmpUtf16_IgnoreCase( CUtilities::GetFileExtension( aThis ), u"nes" ) ) {
				_vRoms.push_back( aThis );
			}
		}
		return true;
	}

	/**
	 * Splits a recent-files path ("archive.zip{file.nes}" or a plain path) into the file path and ZIP entry.
	 *
	 * \param _u16Path The path to split.
	 * \param _pFile Receives the file path.
	 * \param _u16Entry Receives the ZIP entry, or an empty string.
	 */
	void CPortableEmulator::SplitRomPath( const std::u16string &_u16Path, std::filesystem::path &_pFile, std::u16string &_u16Entry ) {
		_u16Entry.clear();
		if ( _u16Path.size() && _u16Path.back() == u'}' ) {
			// The entry starts after the "{" that follows ".zip".
			size_t sOpen = _u16Path.size();
			while ( sOpen-- ) {
				if ( _u16Path[sOpen] == u'{' && IsZip( std::filesystem::path( _u16Path.substr( 0, sOpen ) ) ) ) {
					_pFile = std::filesystem::path( _u16Path.substr( 0, sOpen ) );
					_u16Entry = _u16Path.substr( sOpen + 1, _u16Path.size() - sOpen - 2 );
					return;
				}
			}
		}
		_pFile = std::filesystem::path( _u16Path );
	}

	/**
	 * Sets the audio options.  They are applied immediately if no ROM is running, otherwise on the next load.
	 *
	 * \param _aoOptions The audio options.
	 */
	void CPortableEmulator::SetAudioOptions( const LSN_AUDIO_OPTIONS &_aoOptions ) {
		m_aoAudio = _aoOptions;
		if ( !m_tThread.joinable() ) {
			CAudio::SetOutputSettings( m_aoAudio );
			if ( m_psbSystem ) { m_psbSystem->SetAudioOptions( m_aoAudio ); }
		}
	}

	/**
	 * Starts the audio device (call once at start-up).
	 *
	 * \return Returns true if audio was started.
	 */
	bool CPortableEmulator::InitializeAudio() {
		return CAudio::InitializeAudio();
	}

	/**
	 * Stops the audio device (call once before exiting).
	 */
	void CPortableEmulator::ShutdownAudio() {
		CAudio::ShutdownAudio( true );
	}

	/**
	 * Loads the ROM database (Database/nes20db.zip), converting it once to a fast .lsdb file in a writable folder.
	 *
	 * \param _pResFolder The folder containing the Database/ folder.
	 * \param _pDataFolder A writable folder for the converted database.
	 * \return Returns the number of database entries loaded.
	 */
	size_t CPortableEmulator::LoadDatabase( const std::filesystem::path &_pResFolder, const std::filesystem::path &_pDataFolder ) {
		std::error_code ecError;
		std::filesystem::path pFast = _pDataFolder / "nes20db.lsdb";
		if ( !std::filesystem::exists( pFast, ecError ) ) {
			std::filesystem::path pZip = _pResFolder / "Database" / "nes20db.zip";
			if ( !std::filesystem::exists( pZip, ecError ) ) { return 0; }
			std::filesystem::create_directories( _pDataFolder, ecError );
			CDatabase::ConvertXmlDatabase( pZip, pFast );
		}
		if ( !std::filesystem::exists( pFast, ecError ) ) { return 0; }
		return CDatabase::LoadDatabase( pFast );
	}

	/**
	 * Starts running the loaded ROM on the emulation thread.
	 */
	void CPortableEmulator::Start() {
		if ( !m_psbSystem || m_tThread.joinable() ) { return; }
		m_abStop = false;
		m_aui64LongGaps = 0;
		m_aui64MaxGapUs = 0;
		m_psbSystem->ResetState( false );		// Resets the real-time base so the time spent loading is not "caught up."
		m_tThread = std::thread( &CPortableEmulator::EmuThread, this );
	}

	/**
	 * Stops the emulation thread.
	 */
	void CPortableEmulator::Stop() {
		m_abStop = true;
		if ( m_tThread.joinable() ) { m_tThread.join(); }
	}

	/**
	 * Copies the most recent frame if it is newer than the given frame number.
	 *
	 * \param _vDst Receives Width() * Height() BGRA pixels (0xAARRGGBB in native endianness).
	 * \param _ui64Frame On input, the last frame the caller received.  On output, the frame number copied.
	 * \return Returns true if a newer frame was copied.
	 */
	bool CPortableEmulator::CopyFrame( std::vector<uint32_t> &_vDst, uint64_t &_ui64Frame ) {
		std::lock_guard<std::mutex> lgLock( m_mFront );
		if ( m_ui64Frame == _ui64Frame && _vDst.size() == m_vFront.size() ) { return false; }
		_vDst = m_vFront;
		_ui64Frame = m_ui64Frame;
		return true;
	}

	/**
	 * Informs the host that a frame has been rendered.  Converts it to BGRA.  Called on the emulation thread.
	 */
	void CPortableEmulator::Swap() {
		std::lock_guard<std::mutex> lgLock( m_mFront );
		if LSN_UNLIKELY( m_vFront.size() != m_vRender.size() ) { return; }
		const uint16_t * pui16Src = m_vRender.data();
		uint32_t * pui32Dst = m_vFront.data();
		const size_t sTotal = m_vRender.size();
		for ( size_t I = 0; I < sTotal; ++I ) {
			pui32Dst[I] = m_ui32Palette[pui16Src[I]&0x1FF];
		}
		++m_ui64Frame;
	}

	/**
	 * The emulation thread.
	 */
	void CPortableEmulator::EmuThread() {
#ifdef __APPLE__
		::pthread_set_qos_class_self_np( QOS_CLASS_USER_INTERACTIVE, 0 );
#endif	// #ifdef __APPLE__
		lsn::CScopedNoSubnormals snsNoSubnormals;
		constexpr auto LSN_SLICE = std::chrono::microseconds( 1000 );
		constexpr auto LSN_LONG_GAP = std::chrono::milliseconds( 250 );		// CSystem::Tick() skips time beyond this.
		bool bInBg = m_abInBackground;
		auto aLast = std::chrono::steady_clock::now();
		while ( !m_abStop ) {
			const auto aStart = std::chrono::steady_clock::now();
			{
				const auto aGap = aStart - aLast;
				const uint64_t ui64GapUs = uint64_t( std::chrono::duration_cast<std::chrono::microseconds>( aGap ).count() );
				if LSN_UNLIKELY( ui64GapUs > m_aui64MaxGapUs.load( std::memory_order_relaxed ) ) { m_aui64MaxGapUs = ui64GapUs; }
				if LSN_UNLIKELY( aGap >= LSN_LONG_GAP ) { ++m_aui64LongGaps; }
				aLast = aStart;
			}
			if LSN_UNLIKELY( bInBg != m_abInBackground ) {
				bInBg = m_abInBackground;
				m_psbSystem->SetInBackground( bInBg );
			}
			m_psbSystem->Tick();
			if LSN_LIKELY( std::chrono::steady_clock::now() - aStart < LSN_SLICE ) {
				std::this_thread::sleep_for( LSN_SLICE );
			}
		}
	}

	/**
	 * Loads the palette for a region, falling back to the built-in palette.
	 *
	 * \param _pmRegion The region.
	 * \param _pResFolder The folder containing the Palettes/ folder.
	 */
	void CPortableEmulator::LoadPalette( LSN_PPU_METRICS /*_pmRegion*/, const std::filesystem::path &_pResFolder ) {
		for ( size_t I = 0; I < std::size( m_ui32Palette ); ++I ) {
			m_ui32Palette[I] = 0xFF000000 | g_ui32BuiltInPalette[I&0x3F];
		}
		// 8-bit RGB, 64 or 512 entries.  The same palette is used for all regions for now.
		std::ifstream ifFile( _pResFolder / "Palettes" / "2C02G_wiki.pal", std::ios::binary );
		if ( !ifFile ) { return; }
		std::vector<uint8_t> vPal( (std::istreambuf_iterator<char>( ifFile )), std::istreambuf_iterator<char>() );
		if ( vPal.size() != 64 * 3 && vPal.size() != 512 * 3 ) { return; }
		for ( size_t I = 0; I < std::size( m_ui32Palette ); ++I ) {
			const uint8_t * pui8Src = &vPal[(I*3)%vPal.size()];
			m_ui32Palette[I] = 0xFF000000 | (uint32_t( pui8Src[0] ) << 16) | (uint32_t( pui8Src[1] ) << 8) | uint32_t( pui8Src[2] );
		}
	}

	/**
	 * Creates the system for the given region.
	 *
	 * \param _pmRegion The region.
	 * \return Returns the new system, or nullptr on failure.
	 */
	std::unique_ptr<CSystemBase> CPortableEmulator::CreateSystem( LSN_PPU_METRICS _pmRegion ) {
		try {
			switch ( _pmRegion ) {
				case LSN_PM_NTSC_J : { return CreatePortableNtscJSystem(); }
				case LSN_PM_PAL : { return CreatePortablePalSystem(); }
				case LSN_PM_DENDY : { return CreatePortableDendySystem(); }
				case LSN_PM_PALM : { return CreatePortablePalMSystem(); }
				case LSN_PM_PALN : { return CreatePortablePalNSystem(); }
				default : { return CreatePortableNtscSystem(); }
			}
		}
		catch ( ... ) { return nullptr; }
	}

}	// namespace lsn
