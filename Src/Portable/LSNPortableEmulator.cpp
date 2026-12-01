/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: A platform-neutral emulator host (no input or GPU).  Loads a ROM, runs it on its own thread, and renders each finished
 *	frame through the software filters (as CBeesNes does) to 32-bit BGRA pixels that a platform front end can blit.
 */

#include "LSNPortableEmulator.h"
#include "../Audio/LSNAudio.h"
#include "../Database/LSNDatabase.h"
#include "../Display/LSNDisplayClient.h"
#include "../File/LSNZipFile.h"
#include "../Utilities/LSNUtilities.h"
#include "LSNPortableSystems.h"
#include "../Utilities/LSNScopedNoSubnormals.h"
#include "../Utilities/LSNThreadPool.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#ifdef __APPLE__
#include <pthread/qos.h>
#endif	// #ifdef __APPLE__
#include <fstream>
#include <iterator>

namespace lsn {

	/** The built-in palette (2C02G_wiki.pal, no emphasis), used when no palette file can be loaded. */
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
		m_aui64RenderUs( 0 ),
		m_aui64RenderFrames( 0 ),
		m_ui32Width( 256 ),
		m_ui32Height( 240 ),
		m_dRatio( 4.0 / 3.0 ) {
		// The software rows of CBeesNes' filter table.
		CFilterBase * pfbTmp[LSN_SOFTWARE_FILTERS][LSN_PM_CONSOLE_TOTAL] = {
			//LSN_PM_NTSC_M					LSN_PM_NTSC_J					LSN_PM_PAL						LSN_PM_DENDY					LSN_PM_PALM						LSN_PM_PALN
			{ &m_r24fRgb24Filter,			&m_r24fRgb24Filter,				&m_r24fRgb24Filter,				&m_r24fRgb24Filter,				&m_r24fRgb24Filter,				&m_r24fRgb24Filter },				// LSN_F_INDEXED
			{ &m_nbfBlarggNtscFilter,		&m_nbfBlarggNtscFilter,			&m_nbfBlarggNtscFilter,			&m_nbfBlarggNtscFilter,			&m_nbfBlarggNtscFilter,			&m_nbfBlarggNtscFilter },			// LSN_F_NTSC_BLARGG
			{ &m_nbfLSpiroNtscFilter,		&m_nbfLSpiroNtscFilter,			&m_nbfLSpiroNtscFilter,			&m_nbfLSpiroNtscFilter,			&m_nbfLSpiroNtscFilter,			&m_nbfLSpiroNtscFilter },			// LSN_F_NTSC_LSPIRO
			{ &m_nbfLSpiroPalFilter,		&m_nbfLSpiroPalFilter,			&m_nbfLSpiroPalFilter,			&m_nbfLSpiroPalFilter,			&m_nbfLSpiroPalFilter,			&m_nbfLSpiroPalFilter },			// LSN_F_PAL_LSPIRO
			{ &m_nbfLSpiroDendyFilter,		&m_nbfLSpiroDendyFilter,		&m_nbfLSpiroDendyFilter,		&m_nbfLSpiroDendyFilter,		&m_nbfLSpiroDendyFilter,		&m_nbfLSpiroDendyFilter },			// LSN_F_DENDY_LSPIRO
			{ &m_nbfLSpiroPalMFilter,		&m_nbfLSpiroPalMFilter,			&m_nbfLSpiroPalMFilter,			&m_nbfLSpiroPalMFilter,			&m_nbfLSpiroPalMFilter,			&m_nbfLSpiroPalMFilter },			// LSN_F_PALM_LSPIRO
			{ &m_nbfLSpiroPalNFilter,		&m_nbfLSpiroPalNFilter,			&m_nbfLSpiroPalNFilter,			&m_nbfLSpiroPalNFilter,			&m_nbfLSpiroPalNFilter,			&m_nbfLSpiroPalNFilter },			// LSN_F_PALN_LSPIRO
			{ &m_ncfEmmirNtscFullFilter,	&m_ncfEmmirNtscFullFilter,		&m_ncfEmmirNtscFullFilter,		&m_ncfEmmirNtscFullFilter,		&m_ncfEmmirNtscFullFilter,		&m_ncfEmmirNtscFullFilter },		// LSN_F_NTSC_CRT_FULL
			{ &m_ncfEmmirPalFullFilter,		&m_ncfEmmirPalFullFilter,		&m_ncfEmmirPalFullFilter,		&m_ncfEmmirPalFullFilter,		&m_ncfEmmirPalFullFilter,		&m_ncfEmmirPalFullFilter },			// LSN_F_PAL_CRT_FULL
			{ &m_ncfEmmirNtscFullFilter,	&m_ncfEmmirNtscFullFilter,		&m_ncfEmmirPalFullFilter,		&m_ncfEmmirDendyFullFilter,		&m_ncfEmmirPalFullFilter,		&m_ncfEmmirPalFullFilter },			// LSN_F_AUTO_CRT_FULL
			{ &m_nbfLSpiroNtscFilter,		&m_nbfLSpiroNtscFilter,			&m_nbfLSpiroPalFilter,			&m_nbfLSpiroDendyFilter,		&m_nbfLSpiroPalMFilter,			&m_nbfLSpiroPalNFilter },			// LSN_F_AUTO_LSPIRO
			{ &m_ncfEmmirDendyFullFilter,	&m_ncfEmmirDendyFullFilter,		&m_ncfEmmirDendyFullFilter,		&m_ncfEmmirDendyFullFilter,		&m_ncfEmmirDendyFullFilter,		&m_ncfEmmirDendyFullFilter },		// LSN_F_DENDY_CRT_FULL
		};
		static_assert( sizeof( m_pfbFilterTable ) == sizeof( pfbTmp ) );
		std::memcpy( m_pfbFilterTable, pfbTmp, sizeof( pfbTmp ) );

		// FPS settings (these come from the hardware, not the user).
		m_nbfLSpiroNtscFilter.SetFps( 60.098813897440515529533511098629f );
		m_nbfLSpiroPalFilter.SetFps( 50.006978908188585607940446650124f );
		m_nbfLSpiroDendyFilter.SetFps( 50.006978908188585607940446650124f );
		m_nbfLSpiroPalMFilter.SetFps( 60.032435273083568398202053145976f );
		m_nbfLSpiroPalNFilter.SetFps( 50.502710495150011279043537108053f );
		for ( auto * pnfbThis : { &m_nbfLSpiroPalFilter, &m_nbfLSpiroDendyFilter, &m_nbfLSpiroPalMFilter, &m_nbfLSpiroPalNFilter } ) {
			pnfbThis->SetWorkerThreadCount( CThreadPool::DefaultWorkers() );
		}
		m_nbfLSpiroNtscFilter.SetWorkerThreadCount( CThreadPool::DefaultWorkers() );
		if ( !IsSoftwareFilter( m_oOptions.fFilter ) ) { m_oOptions.fFilter = CFilterBase::LSN_F_AUTO_LSPIRO; }
		ApplyFilterOptions( LSN_PM_NTSC_M );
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
		{
			// As CBeesNes::UpdateCurrentSystem().
			std::lock_guard<std::mutex> lgFilter( m_mFilter );
			std::lock_guard<std::mutex> lgLock( m_mRender );
			ApplyFilterOptions( pmRegion );
			if ( m_ui32FiltersW != m_ui32Width || m_ui32FiltersH != m_ui32Height ) {
				constexpr size_t stBuffers = 3;
				for ( auto * pfbThis : { static_cast<CFilterBase *>(&m_r24fRgb24Filter), static_cast<CFilterBase *>(&m_nbfLSpiroNtscFilter),
					static_cast<CFilterBase *>(&m_nbfLSpiroPalFilter), static_cast<CFilterBase *>(&m_nbfLSpiroDendyFilter),
					static_cast<CFilterBase *>(&m_nbfLSpiroPalMFilter), static_cast<CFilterBase *>(&m_nbfLSpiroPalNFilter),
					static_cast<CFilterBase *>(&m_nbfBlarggNtscFilter), static_cast<CFilterBase *>(&m_ncfEmmirNtscFullFilter),
					static_cast<CFilterBase *>(&m_ncfEmmirPalFullFilter), static_cast<CFilterBase *>(&m_ncfEmmirDendyFullFilter) } ) {
					pfbThis->Init( stBuffers, uint16_t( m_ui32Width ), uint16_t( m_ui32Height ) );
				}
				m_ui32FiltersW = m_ui32Width;
				m_ui32FiltersH = m_ui32Height;
			}
			m_pfbCurFilter = m_pfbFilterTable[m_oOptions.fFilter][pmRegion];
			m_pfbCurFilter->Activate();
			m_pfbNextFilter = m_pfbPrevFilter = m_pfbCurFilter;
			m_pui8LastTarget = nullptr;
			m_pui8Filtered = nullptr;
			m_bDirty = false;
			m_bPubNew = false;
			m_ui64Frame = 0;
			m_pfbCurFilter->Swap();
			pdcClient->SetDisplayHost( this );
			pdcClient->SetRenderTarget( m_pfbCurFilter->CurTarget(), m_pfbCurFilter->OutputStride(), m_pfbCurFilter->InputFormat(), m_pfbCurFilter->FlipInput() );
			UpdateNoise();
		}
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
		m_aui64RenderUs = 0;
		m_aui64RenderFrames = 0;
		m_psbSystem->ResetState( false );		// Resets the real-time base so the time spent loading is not "caught up."
		{
			std::lock_guard<std::mutex> lgLock( m_mRender );
			m_bRenderStop = false;
		}
		m_tRenderThread = std::thread( &CPortableEmulator::RenderThread, this );
		m_tThread = std::thread( &CPortableEmulator::EmuThread, this );
	}

	/**
	 * Stops the emulation thread.
	 */
	void CPortableEmulator::Stop() {
		m_abStop = true;
		if ( m_tThread.joinable() ) { m_tThread.join(); }
		{
			std::lock_guard<std::mutex> lgLock( m_mRender );
			m_bRenderStop = true;
		}
		m_cvRender.notify_all();
		if ( m_tRenderThread.joinable() ) { m_tRenderThread.join(); }
	}

	/**
	 * Gets the most recent frame, filtered and scaled on the render thread, and sets the size at which later frames are scaled.  Call
	 *	on the UI thread.
	 *
	 * \param _ui32FinalW The width at which the frame will be shown, in pixels.
	 * \param _ui32FinalH The height at which the frame will be shown, in pixels.
	 * \param _vDst Receives _ui32W * _ui32H BGRA pixels (0xAARRGGBB in native endianness), top row first.  Its buffer is exchanged
	 *	with the emulator's.
	 * \param _ui32W Receives the width of the result.
	 * \param _ui32H Receives the height of the result.
	 * \param _ui64Frame Receives the frame number of the result.
	 * \return Returns true if _vDst was updated.
	 */
	bool CPortableEmulator::Render( uint32_t _ui32FinalW, uint32_t _ui32FinalH, std::vector<uint32_t> &_vDst, uint32_t &_ui32W, uint32_t &_ui32H, uint64_t &_ui64Frame ) {
		std::unique_lock<std::mutex> ulLock( m_mRender );
		if LSN_UNLIKELY( m_ui32OutW != _ui32FinalW || m_ui32OutH != _ui32FinalH ) {
			m_ui32OutW = _ui32FinalW;
			m_ui32OutH = _ui32FinalH;
			m_bResized = true;
			m_cvRender.notify_one();
		}
		if ( !m_bPubNew ) { return false; }
		m_bPubNew = false;
		_vDst.swap( m_vPublished );
		_ui32W = m_ui32PubW;
		_ui32H = m_ui32PubH;
		_ui64Frame = m_ui64PubFrame;
		return true;
	}

	/**
	 * Sets the video filter (one of the software filters, LSN_F_INDEXED through LSN_F_DENDY_CRT_FULL).  It takes effect at the next
	 *	frame.  Thread-safe.
	 *
	 * \param _fFilter The filter to use.
	 */
	void CPortableEmulator::SetFilter( CFilterBase::LSN_FILTERS _fFilter ) {
		if ( !IsSoftwareFilter( _fFilter ) ) { return; }
		std::lock_guard<std::mutex> lgFilter( m_mFilter );
		std::lock_guard<std::mutex> lgLock( m_mRender );
		m_oOptions.fFilter = _fFilter;
		CFilterBase * pfbNew = m_pfbFilterTable[_fFilter][Region()];
		if ( m_pfbNextFilter != pfbNew ) {
			// As CBeesNes::SetCurFilter() (only the CRT filters do anything in Activate()/DeActivate()).
			if ( pfbNew != m_pfbCurFilter ) { pfbNew->Activate(); }
			m_pfbNextFilter = pfbNew;
		}
		UpdateNoise();
	}

	/**
	 * Informs the host that a frame has been rendered.  Swaps the render targets and switches to the next filter (as
	 *	CBeesNes::Swap()).  Called on the emulation thread.
	 */
	void CPortableEmulator::Swap() {
		std::lock_guard<std::mutex> lgLock( m_mRender );
		CDisplayClient * pdcClient = m_psbSystem ? m_psbSystem->GetDisplayClient() : nullptr;
		if LSN_UNLIKELY( !m_pfbCurFilter || !pdcClient ) { return; }
		m_pfbPrevFilter = m_pfbCurFilter;
		m_pui8LastTarget = m_pfbCurFilter->OutputBuffer();
		m_ui16TargetBits = uint16_t( m_pfbCurFilter->OutputBits() );
		m_ui32TargetW = m_pfbCurFilter->OutputWidth();
		m_ui32TargetH = m_pfbCurFilter->OutputHeight();
		m_ui32TargetStride = uint32_t( m_pfbCurFilter->OutputStride() );
		m_ui64TargetPpuFrame = pdcClient->FrameCount();
		m_ui64TargetStartCycle = pdcClient->GetRenderStartCycle();
		m_bMirrored = m_pfbCurFilter->FlipInput();
		m_bDirty = true;
		++m_ui64Frame;

		m_pfbCurFilter = m_pfbNextFilter;
		// Skip the buffer being filtered and the one waiting to be (3 buffers leave 1 free).
		for ( size_t I = 0; I < 3; ++I ) {
			m_pfbCurFilter->Swap();
			const uint8_t * pui8Next = m_pfbCurFilter->CurTarget();
			if LSN_LIKELY( pui8Next != m_pui8Busy && pui8Next != m_pui8LastTarget ) { break; }
		}
		pdcClient->SetRenderTarget( m_pfbCurFilter->CurTarget(), m_pfbCurFilter->OutputStride(), m_pfbCurFilter->InputFormat(), m_pfbCurFilter->FlipInput() );
		m_cvRender.notify_one();
	}

	/**
	 * The render thread:  filters each finished frame and scales it to the output size.
	 */
	void CPortableEmulator::RenderThread() {
#ifdef __APPLE__
		::pthread_set_qos_class_self_np( QOS_CLASS_USER_INTERACTIVE, 0 );
#endif	// #ifdef __APPLE__
		lsn::CScopedNoSubnormals snsNoSubnormals;
		std::unique_lock<std::mutex> ulLock( m_mRender );
		for ( ;; ) {
			m_cvRender.wait( ulLock, [this]() { return m_bRenderStop || ((m_bDirty || m_bResized) && m_ui32OutW && m_ui32OutH); } );
			if LSN_UNLIKELY( m_bRenderStop ) { break; }
			const bool bFilter = m_bDirty && m_pfbPrevFilter && m_pui8LastTarget;
			CFilterBase * pfbFilter = m_pfbPrevFilter;
			uint8_t * pui8Src = m_pui8LastTarget;
			uint32_t ui32W = m_ui32TargetW, ui32H = m_ui32TargetH, ui32Stride = m_ui32TargetStride;
			uint16_t ui16Bits = m_ui16TargetBits;
			const bool bMirrored = m_bMirrored;
			const uint64_t ui64PpuFrame = m_ui64TargetPpuFrame, ui64StartCycle = m_ui64TargetStartCycle, ui64Frame = m_ui64Frame;
			const uint32_t ui32OutW = m_ui32OutW, ui32OutH = m_ui32OutH;
			m_bDirty = false;
			m_bResized = false;
			if ( bFilter ) { m_pui8Busy = pui8Src; }
			ulLock.unlock();

			const auto aStart = std::chrono::steady_clock::now();
			bool bDone = false;
			{
				std::lock_guard<std::mutex> lgFilter( m_mFilter );
				if ( bFilter ) {
					m_pui8Filtered = pfbFilter->ApplyFilter( pui8Src, ui32W, ui32H, ui16Bits, ui32Stride, ui64PpuFrame, ui64StartCycle );
					m_ui32FilteredW = ui32W;
					m_ui32FilteredH = ui32H;
					m_ui32FilteredStride = ui32Stride;
					m_ui16FilteredBits = ui16Bits;
					m_bFilteredMirrored = bMirrored;
				}
				if LSN_LIKELY( m_pui8Filtered ) {
					bDone = Scale( ui32OutW, ui32OutH, ui32W, ui32H, ui64PpuFrame, ui64StartCycle );
				}
			}
			m_aui64RenderUs += uint64_t( std::chrono::duration_cast<std::chrono::microseconds>( std::chrono::steady_clock::now() - aStart ).count() );
			++m_aui64RenderFrames;

			ulLock.lock();
			m_pui8Busy = nullptr;
			if LSN_LIKELY( bDone ) {
				m_vWork.swap( m_vPublished );
				m_ui32PubW = ui32W;
				m_ui32PubH = ui32H;
				m_ui64PubFrame = ui64Frame;
				m_bPubNew = true;
			}
		}
	}

	/**
	 * Scales m_pui8Filtered to the given size into m_vWork.  Call on the render thread with m_mFilter locked.
	 *
	 * \param _ui32FinalW The final width.
	 * \param _ui32FinalH The final height.
	 * \param _ui32W Receives the width of the result.
	 * \param _ui32H Receives the height of the result.
	 * \param _ui64PpuFrame The PPU frame.
	 * \param _ui64StartCycle The render-start cycle.
	 * \return Returns true if m_vWork was filled.
	 */
	bool CPortableEmulator::Scale( uint32_t _ui32FinalW, uint32_t _ui32FinalH, uint32_t &_ui32W, uint32_t &_ui32H,
		uint64_t _ui64PpuFrame, uint64_t _ui64StartCycle ) {
		uint32_t ui32W = m_ui32FilteredW, ui32H = m_ui32FilteredH, ui32Stride = m_ui32FilteredStride;
		uint16_t ui16Bits = m_ui16FilteredBits;
		bool bMirrored = m_bFilteredMirrored;
		const uint8_t * pui8Src = m_pui8Filtered;
		if LSN_LIKELY( ui16Bits == 32 ) {
			// The bi-linear post-process (as on Windows) scales to the final size.
			pui8Src = m_blppBiLinearPost.ApplyFilter( m_pui8Filtered, _ui32FinalW, _ui32FinalH, bMirrored, ui32W, ui32H, ui16Bits, ui32Stride,
				_ui64PpuFrame, _ui64StartCycle );
			ui32W = _ui32FinalW;
			ui32H = _ui32FinalH;
			ui32Stride = CFilterBase::RowStride( ui32W, 32 );
		}

		try {
			m_vWork.resize( size_t( ui32W ) * ui32H );
		}
		catch ( ... ) { return false; }
		for ( uint32_t Y = 0; Y < ui32H; ++Y ) {
			const uint8_t * pui8Row = pui8Src + size_t( bMirrored ? (ui32H - 1 - Y) : Y ) * ui32Stride;
			uint32_t * pui32Dst = m_vWork.data() + size_t( Y ) * ui32W;
			if LSN_LIKELY( ui16Bits == 32 ) {
				std::memcpy( pui32Dst, pui8Row, size_t( ui32W ) * sizeof( uint32_t ) );
			}
			else {
				// 24-bit BGR.
				for ( uint32_t X = 0; X < ui32W; ++X ) {
					const uint8_t * pui8Pix = pui8Row + X * 3;
					pui32Dst[X] = 0xFF000000 | (uint32_t( pui8Pix[2] ) << 16) | (uint32_t( pui8Pix[1] ) << 8) | uint32_t( pui8Pix[0] );
				}
			}
		}
		_ui32W = ui32W;
		_ui32H = ui32H;
		return true;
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
	 * Loads the palette for a region (2C02G_wiki.fpal or 2C07_wiki.fpal, as on Windows) and bakes it into the system's palette (as
	 *	CBeesNes::ApplyPaletteOptions()), falling back to the built-in palette.
	 *
	 * \param _pmRegion The region.
	 * \param _pResFolder The folder containing the Palettes/ folder.
	 */
	void CPortableEmulator::LoadPalette( LSN_PPU_METRICS _pmRegion, const std::filesystem::path &_pResFolder ) {
		LSN_PALETTE * ppPal = m_psbSystem ? m_psbSystem->Palette() : nullptr;
		if ( !ppPal ) { return; }
		const bool bNtsc = _pmRegion == LSN_PM_NTSC_M || _pmRegion == LSN_PM_NTSC_J;
		if ( m_npPalette.LoadFromFile( _pResFolder / "Palettes" / (bNtsc ? "2C02G_wiki.fpal" : "2C07_wiki.fpal") ) ) {
			// As CBeesNes::BakePalette():  the CRT gamma curve, the CRT color space, and the monitor gamma curve are baked in.
			const LSN_PALETTE_OPTIONS & poOptions = m_oOptions.poGlobalPalettes[_pmRegion];
			const LSN_GPU_FILTER_OPTIONS & gfoPalette = m_oOptions.vfoGlobalFilters.froRegions[_pmRegion].gfoPalette;
			const CColorSpace::LSN_DISPLAY_SETTINGS & dsDisplay = m_oOptions.hdoHostDisplay.dsDisplay;
			const CNesPalette::PaletteF64 & pSrc = m_npPalette.Palette();
			if ( pSrc.size() ) {
				const CColorSpace::LSN_COLOR_MATRIX cmMatrix = CColorSpace::ConversionMatrix( gfoPalette.cspColorSpace, dsDisplay.cspColorSpace, dsDisplay.waWhiteAdaptation );
				float fLuma[3];
				CColorSpace::LuminanceCoefficients( dsDisplay.cspColorSpace, fLuma );
				const CNesPalette::LSN_GAMMA gMonitor = CColorSpace::IsMonitorGamma( dsDisplay.gGamma ) ? dsDisplay.gGamma : CNesPalette::LSN_G_sRGB;
				m_npPalette.SetCrt1Parms( gfoPalette.fCrt1White, gfoPalette.fCrt1Brightness );
				for ( size_t I = 0; I < 512; ++I ) {
					CNesPalette::Float64_3 fColor = m_npPalette.UpdateEntry( pSrc[I%pSrc.size()], poOptions.gCrtGamma[_pmRegion], CNesPalette::LSN_G_NONE );
					CColorSpace::ConvertLinear( cmMatrix, fLuma, dsDisplay.gmGamutMapping, fColor.x );
					for ( auto & dThis : fColor.x ) { dThis = std::clamp( dThis, 0.0, 1.0 ); }
					fColor = m_npPalette.UpdateEntry( fColor, CNesPalette::LSN_G_NONE, gMonitor );
					// Stored B, G, R (the PPU writes them in this order for 32-bit output).
					ppPal->uVals[I].sRgb.ui8R = uint8_t( std::round( std::clamp( fColor.x[2], 0.0, 1.0 ) * 255.0 ) );
					ppPal->uVals[I].sRgb.ui8G = uint8_t( std::round( std::clamp( fColor.x[1], 0.0, 1.0 ) * 255.0 ) );
					ppPal->uVals[I].sRgb.ui8B = uint8_t( std::round( std::clamp( fColor.x[0], 0.0, 1.0 ) * 255.0 ) );
				}
				return;
			}
		}
		for ( size_t I = 0; I < 512; ++I ) {
			const uint32_t ui32Color = g_ui32BuiltInPalette[I&0x3F];
			ppPal->uVals[I].sRgb.ui8R = uint8_t( ui32Color );
			ppPal->uVals[I].sRgb.ui8G = uint8_t( ui32Color >> 8 );
			ppPal->uVals[I].sRgb.ui8B = uint8_t( ui32Color >> 16 );
		}
	}

	/**
	 * Applies the filter options to every filter (as CBeesNes::ApplyFilterOptions()).
	 *
	 * \param _pmActive The active region.
	 */
	void CPortableEmulator::ApplyFilterOptions( LSN_PPU_METRICS _pmActive ) {
		if ( size_t( _pmActive ) >= LSN_PM_CONSOLE_TOTAL ) { _pmActive = LSN_PM_NTSC_M; }
		const LSN_PPU_METRICS pmNtsc = (_pmActive == LSN_PM_NTSC_J) ? LSN_PM_NTSC_J : LSN_PM_NTSC_M;
		const LSN_FILTER_REGION_OPTIONS * pfroRegions = m_oOptions.vfoGlobalFilters.froRegions;
		const LSN_FILTER_REGION_OPTIONS & froNtsc = pfroRegions[pmNtsc];
		const LSN_FILTER_REGION_OPTIONS & froPal = pfroRegions[LSN_PM_PAL];
		const LSN_FILTER_REGION_OPTIONS & froDendy = pfroRegions[LSN_PM_DENDY];
		const LSN_FILTER_REGION_OPTIONS & froPalM = pfroRegions[LSN_PM_PALM];
		const LSN_FILTER_REGION_OPTIONS & froPalN = pfroRegions[LSN_PM_PALN];

		m_nbfBlarggNtscFilter.SetSetup( froNtsc.boBlarggNtsc.ToSetup() );
		m_ncfEmmirNtscFullFilter.SetSettings( froNtsc.lsLmpNtscCpu );
		m_ncfEmmirPalFullFilter.SetSettings( froPal.lsLmpPalCpu );
		m_ncfEmmirDendyFullFilter.SetSettings( froDendy.lsLmpPalCpu );
		ApplyLSpiroOptions( m_nbfLSpiroNtscFilter, froNtsc.lsoLSpiroCpu );
		ApplyLSpiroOptions( m_nbfLSpiroPalFilter, froPal.lsoLSpiroCpu );
		ApplyLSpiroOptions( m_nbfLSpiroDendyFilter, froDendy.lsoLSpiroCpu );
		ApplyLSpiroOptions( m_nbfLSpiroPalMFilter, froPalM.lsoLSpiroCpu );
		ApplyLSpiroOptions( m_nbfLSpiroPalNFilter, froPalN.lsoLSpiroCpu );
		m_nbfLSpiroNtscFilter.SetSoftwarePhosphorDecay( froNtsc.gfoLSpiro.bPhosphorDecay );
		m_nbfLSpiroPalFilter.SetSoftwarePhosphorDecay( froPal.gfoLSpiro.bPhosphorDecay );
		m_nbfLSpiroDendyFilter.SetSoftwarePhosphorDecay( froDendy.gfoLSpiro.bPhosphorDecay );
		m_nbfLSpiroPalMFilter.SetSoftwarePhosphorDecay( froPalM.gfoLSpiro.bPhosphorDecay );
		m_nbfLSpiroPalNFilter.SetSoftwarePhosphorDecay( froPalN.gfoLSpiro.bPhosphorDecay );
	}

	/**
	 * Applies L. Spiro settings to an L. Spiro NTSC filter (as CBeesNes::ApplyLSpiroOptions()).
	 *
	 * \param _lsnfbFilter The filter to which to apply the settings.
	 * \param _lsoOptions The settings to apply.
	 */
	void CPortableEmulator::ApplyLSpiroOptions( CLSpiroNtscFilterBase &_lsnfbFilter, const LSN_LSPIRO_OPTIONS &_lsoOptions ) {
		_lsnfbFilter.SetWidthScale( _lsoOptions.ui16WidthScale );
		_lsnfbFilter.SetKernelSizeY( _lsoOptions.ui32KernelSizeY );
		_lsnfbFilter.SetKernelSizeChroma( _lsoOptions.ui32KernelSizeChroma );
		_lsnfbFilter.SetCombFilter( _lsoOptions.cfNtscCombFilter );
		_lsnfbFilter.SetBleed( _lsoOptions.fBleed );
		_lsnfbFilter.SetFilterFuncY( _lsoOptions.ffFilterY, _lsoOptions.fFilterYParms[0], _lsoOptions.fFilterYParms[1] );
		_lsnfbFilter.SetFilterFuncChroma( _lsoOptions.ffFilterChroma, _lsoOptions.fFilterChromaParms[0], _lsoOptions.fFilterChromaParms[1] );
		_lsnfbFilter.SetGamma( _lsoOptions.fGamma );
		_lsnfbFilter.SetHue( _lsoOptions.fHue );
		_lsnfbFilter.SetBrightness( _lsoOptions.fBrightness );
		_lsnfbFilter.SetSaturation( _lsoOptions.fSaturation );
		{
			float fDemod[6];
			CColorSpace::DemodulatorMatrix( _lsoOptions.dmDemodulator, fDemod );
			_lsnfbFilter.SetDemodulatorMatrix( fDemod );
		}
		_lsnfbFilter.SetContrast( _lsoOptions.fContrast );
		_lsnfbFilter.SetBlackLevel( _lsoOptions.fBlackLevel );
		_lsnfbFilter.SetWhiteLevel( _lsoOptions.fWhiteLevel );
		_lsnfbFilter.SetPhosphorDecayPeriod( _lsoOptions.fPhosphorDecayPeriod );
		_lsnfbFilter.SetPhosphorDecayLevel( _lsoOptions.fPhosphorDecayLevel );
	}

	/**
	 * Applies L. Spiro settings to an L. Spiro PAL filter (as CBeesNes::ApplyLSpiroOptions()).
	 *
	 * \param _lspfbFilter The filter to which to apply the settings.
	 * \param _lsoOptions The settings to apply.
	 */
	void CPortableEmulator::ApplyLSpiroOptions( CLSpiroPalFilterBase &_lspfbFilter, const LSN_LSPIRO_OPTIONS &_lsoOptions ) {
		_lspfbFilter.SetPixelToSignal( _lsoOptions.ui16PixelToSignal );
		_lspfbFilter.SetWidthScale( _lsoOptions.ui16WidthScale );
		_lspfbFilter.SetKernelSizeY( _lsoOptions.ui32KernelSizeY );
		_lspfbFilter.SetKernelSizeChroma( _lsoOptions.ui32KernelSizeChroma );
		_lspfbFilter.SetCombFilter( _lsoOptions.cfCombFilter );
		_lspfbFilter.SetCombWeight( _lsoOptions.fCombWeight );
		_lspfbFilter.SetBleed( _lsoOptions.fBleed );
		_lspfbFilter.SetFilterFuncY( _lsoOptions.ffFilterY, _lsoOptions.fFilterYParms[0], _lsoOptions.fFilterYParms[1] );
		_lspfbFilter.SetFilterFuncChroma( _lsoOptions.ffFilterChroma, _lsoOptions.fFilterChromaParms[0], _lsoOptions.fFilterChromaParms[1] );
		_lspfbFilter.SetGamma( _lsoOptions.fGamma );
		_lspfbFilter.SetHue( _lsoOptions.fHue );
		_lspfbFilter.SetBrightness( _lsoOptions.fBrightness );
		_lspfbFilter.SetSaturation( _lsoOptions.fSaturation );
		{
			float fDemod[6];
			CColorSpace::DemodulatorMatrix( _lsoOptions.dmDemodulator, fDemod );
			_lspfbFilter.SetDemodulatorMatrix( fDemod );
		}
		_lspfbFilter.SetContrast( _lsoOptions.fContrast );
		_lspfbFilter.SetBlackLevel( _lsoOptions.fBlackLevel );
		_lspfbFilter.SetWhiteLevel( _lsoOptions.fWhiteLevel );
		_lspfbFilter.SetPhosphorDecayPeriod( _lsoOptions.fPhosphorDecayPeriod );
		_lspfbFilter.SetPhosphorDecayLevel( _lsoOptions.fPhosphorDecayLevel );
	}

	/**
	 * Fills the signal-noise buffers according to the selected filter (as CBeesNes::UpdateNoise()).  Call with m_mFilter and m_mRender locked.
	 */
	void CPortableEmulator::UpdateNoise() {
		const LSN_PPU_METRICS pmRegion = Region();
		const LSN_PPU_METRICS pmNtsc = (pmRegion == LSN_PM_NTSC_J) ? LSN_PM_NTSC_J : LSN_PM_NTSC_M;
		const CFilterBase * pfbFilter = m_pfbFilterTable[m_oOptions.fFilter][pmRegion];
		LSN_PPU_METRICS pmOptions;
		if ( pfbFilter == &m_nbfLSpiroNtscFilter ) { pmOptions = pmNtsc; }
		else if ( pfbFilter == &m_nbfLSpiroPalFilter ) { pmOptions = LSN_PM_PAL; }
		else if ( pfbFilter == &m_nbfLSpiroDendyFilter ) { pmOptions = LSN_PM_DENDY; }
		else if ( pfbFilter == &m_nbfLSpiroPalMFilter ) { pmOptions = LSN_PM_PALM; }
		else if ( pfbFilter == &m_nbfLSpiroPalNFilter ) { pmOptions = LSN_PM_PALN; }
		else { return; }
		const LSN_LSPIRO_OPTIONS & lsoOptions = m_oOptions.vfoGlobalFilters.froRegions[pmOptions].lsoLSpiroCpu;
		switch ( lsoOptions.ntNoiseType ) {
			case LSN_NT_CUSTOM : {
				if ( lsoOptions.fNoiseAmount > 0.0f ) { CUtilities::GenGaussianNoise( lsoOptions.fNoiseAmount ); }
				else { CUtilities::ClearNoise(); }
				break;
			}
			case LSN_NT_PHYSICAL : {
				// No CPU-temperature reader here; room temperature.
				CUtilities::GenThermalNoise();
				break;
			}
			default : {
				CUtilities::ClearNoise();
			}
		}
	}

	/**
	 * Gets the region of the loaded system.
	 *
	 * \return Returns the region of the loaded system, or LSN_PM_NTSC_M.
	 */
	LSN_PPU_METRICS CPortableEmulator::Region() const {
		if ( m_psbSystem && m_psbSystem->GetDisplayClient() ) {
			const LSN_PPU_METRICS pmRegion = m_psbSystem->GetDisplayClient()->PpuRegion();
			if ( size_t( pmRegion ) < LSN_PM_CONSOLE_TOTAL ) { return pmRegion; }
		}
		return LSN_PM_NTSC_M;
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
