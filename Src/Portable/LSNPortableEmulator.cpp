/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The emulator host of the macOS and Linux front ends:  what the main window is on Windows.  It owns the CBeesNes (which
 *	holds the systems, filters, palettes, options, cheats, and video recording on every platform), runs the ROM on an emulation thread,
 *	and renders each finished frame on a render thread, either to 32-bit BGRA pixels that the front end blits or into the Vulkan target.
 */

#include "LSNPortableEmulator.h"
#include "../Audio/LSNAudio.h"
#include "../Database/LSNDatabase.h"
#include "../Display/LSNDisplayClient.h"
#include "../File/LSNZipFile.h"
#include "../Filters/LSNGpuFilterBase.h"
#include "../Options/LSNVideoOptionsFields.h"
#include "../Utilities/LSNScopedNoSubnormals.h"
#include "../Utilities/LSNThreadPool.h"
#include "../Utilities/LSNUtilities.h"
#include "../Video/LSNFfmpegProcess.h"
#include "LSNPortableStrings.h"
#ifdef LSN_VULKAN1
#include "../Filters/LSNVulkanFilterBase.h"
#include "../GPU/Vulkan/LSNVulkan.h"
#endif	// #ifdef LSN_VULKAN1

#include <algorithm>
#include <chrono>
#include <cstring>
#ifdef __APPLE__
#include <pthread/qos.h>
#endif	// #ifdef __APPLE__
#include <fstream>
#include <iterator>

namespace lsn {

	namespace {

		/** The writable data folder given to CPortableEmulator::SetFolders(). */
		std::filesystem::path							g_pDataFolder;

	}

	CPortableEmulator::CPortableEmulator() {
		m_pbnEmu = std::make_unique<CBeesNes>( this, this );
		try {
			if ( !g_pDataFolder.empty() ) {
				const std::wstring wsFolder = (g_pDataFolder / L"").wstring();
				m_pbnEmu->SetFolder( wsFolder.c_str() );
			}
		}
		catch ( ... ) {}
		m_pbnEmu->SetExportRedrawFunc( ExportRedraw, this );
		m_fPreferredFilter = Filter();
		if ( !IsSoftwareFilter( Filter() ) && !(IsVulkanFilter( Filter() ) && VulkanAvailable()) ) {
			m_pbnEmu->SetCurFilter( SoftwareEquivalent( Filter() ) );
		}
		m_bGpuSelected = IsVulkanFilter( Filter() );
	}
	CPortableEmulator::~CPortableEmulator() {
		Stop();
		std::lock_guard<std::mutex> lgLock( m_mRender );
		m_pbnEmu->ShutDown();
		m_pbnEmu.reset();
	}

	// == Functions.
	/**
	 * Sets the folders of the resources, of the writable data and of the caches.  Call once, before creating a CPortableEmulator.
	 *
	 * \param _pResFolder The folder holding the read-only resources (Palettes/, Database/, and Cheats/Cheats.zip).
	 * \param _pDataFolder The writable folder holding the settings (Settings.lsn), the per-game settings (GameSettings/), the presets
	 *	(Presets/), the custom cheats (Cheats/), the save states (Save States/) and the battery saves (Saves/).
	 * \param _pCacheFolder The folder for temporary caches (the converted database and the WAV Editor's disk-backed buffers).
	 */
	void CPortableEmulator::SetFolders( const std::filesystem::path &_pResFolder, const std::filesystem::path &_pDataFolder, const std::filesystem::path &_pCacheFolder ) {
		g_pDataFolder = _pDataFolder;
		try {
			std::error_code ecError;
			std::filesystem::create_directories( _pDataFolder, ecError );
			if ( !_pCacheFolder.empty() ) { std::filesystem::create_directories( _pCacheFolder, ecError ); }
		}
		catch ( ... ) {}
		CBeesNes::SetFolders( _pResFolder, _pDataFolder, _pCacheFolder );
		try {
			CVideoOptionsFields::SetPaletteFolder( CBeesNes::DefaultPaletteFolder() );
		}
		catch ( ... ) {}
	}

	/**
	 * Loads the settings (Settings.lsn in the data folder, as on Windows).  A saved Vulkan filter is kept as the preferred filter
	 *	(PreferredFilter()) but a software filter is used until Vulkan is available.
	 *
	 * \return Returns true if the settings file was loaded.
	 */
	bool CPortableEmulator::LoadSettings() {
		bool bRet;
		{
			std::lock_guard<std::mutex> lgLock( m_mRender );
			std::lock_guard<std::mutex> lgAudio( m_mAudio );
			std::lock_guard<std::mutex> lgInput( m_mInput );
			bRet = m_pbnEmu->LoadSettings();
			if ( bRet ) { m_fPreferredFilter = Filter(); }
			if ( !IsSoftwareFilter( Filter() ) && !(IsVulkanFilter( Filter() ) && VulkanAvailable()) ) {
				m_pbnEmu->SetCurFilter( SoftwareEquivalent( Filter() ) );
			}
			m_pbnEmu->ApplyAudioOptions();
			m_pbnEmu->UpdatePeripherals( m_vControllers );
			m_pbnEmu->UpdateRatioActual();
		}
		std::lock_guard<std::mutex> lgSignal( m_mSignal );
		m_bGpuSelected = IsVulkanFilter( Filter() );
		m_bGpuResized = true;
		return bRet;
	}

	/**
	 * Saves the settings (Settings.lsn in the data folder), with the preferred filter.
	 *
	 * \return Returns true if the settings file was saved.
	 */
	bool CPortableEmulator::SaveSettings() {
		std::lock_guard<std::mutex> lgLock( m_mRender );
		std::lock_guard<std::mutex> lgAudio( m_mAudio );
		std::lock_guard<std::mutex> lgInput( m_mInput );
		const CFilterBase::LSN_FILTERS fInUse = Options().fFilter;
		Options().fFilter = m_fPreferredFilter;
		const bool bRet = m_pbnEmu->SaveSettings();
		Options().fFilter = fInUse;
		return bRet;
	}

	/**
	 * Loads a ROM file (.nes, or a .nes inside a .zip) and prepares the matching system.  Stops any running ROM first.
	 *
	 * \param _pRomPath The ROM or ZIP file to load.
	 * \param _u16ZipEntry For a ZIP file, the entry to load (see GatherZipRoms()).  If empty, the ZIP must hold exactly 1 ROM.
	 * \param _sError Receives a description of any error.
	 * \return Returns true if the ROM was loaded.
	 */
	bool CPortableEmulator::LoadRomFile( const std::filesystem::path &_pRomPath, const std::u16string &_u16ZipEntry, std::string &_sError ) {
		Stop();
		std::vector<uint8_t> vFile;
		std::u16string u16Path = _pRomPath.generic_u16string();
		if ( IsZip( _pRomPath ) ) {
			std::u16string u16Entry = _u16ZipEntry;
			if ( u16Entry.empty() ) {
				std::vector<std::u16string> vRoms;
				if ( !GatherZipRoms( _pRomPath, vRoms ) ) {
					_sError = CPortableStrings::m_pcZipCantOpen;
					return false;
				}
				if ( vRoms.size() != 1 ) {
					_sError = vRoms.empty() ? CPortableStrings::m_pcZipNoRoms : CPortableStrings::m_pcZipSelectOne;
					return false;
				}
				u16Entry = vRoms[0];
			}
			CZipFile zfFile;
			if ( !zfFile.Open( _pRomPath ) || !zfFile.ExtractToMemory( u16Entry, vFile ) ) {
				_sError = CPortableStrings::m_pcZipCantExtract;
				return false;
			}
			u16Path += u"{";
			u16Path += u16Entry;
			u16Path += u"}";
		}
		else {
			std::ifstream ifFile( _pRomPath, std::ios::binary );
			if ( !ifFile ) {
				_sError = CPortableStrings::m_pcRomCantOpen;
				return false;
			}
			vFile.assign( std::istreambuf_iterator<char>( ifFile ), std::istreambuf_iterator<char>() );
		}

		bool bLoaded = false;
		{
			std::lock_guard<std::mutex> lgLock( m_mRender );
			std::lock_guard<std::mutex> lgAudio( m_mAudio );
			if ( IsVulkanFilter( Filter() ) && !VulkanAvailable() ) { m_pbnEmu->SetCurFilter( SoftwareEquivalent( Filter() ) ); }
			bLoaded = m_pbnEmu->LoadRom( vFile, u16Path, Options().pmRegion );
			if ( bLoaded ) {
				m_pbnEmu->GetSystem()->ResetState( false );
				m_pbnEmu->SetInBackground( m_abInBackground );
				CDisplayClient * pdcClient = m_pbnEmu->GetDisplayClient();
				m_ui32Width = pdcClient->DisplayWidth();
				m_ui32Height = pdcClient->DisplayHeight();
			}
		}
		if ( !bLoaded ) {
			_sError = CPortableStrings::m_pcRomInvalid;
			m_u16RomName.clear();
			m_u16RomPath.clear();
			return false;
		}
		m_u16RomName = m_pbnEmu->GetSystem()->GetRom() ? m_pbnEmu->GetSystem()->GetRom()->riInfo.s16RomName : std::u16string();
		m_u16RomPath = u16Path;
		m_aui64LongGaps = 0;
		m_aui64MaxGapUs = 0;
		m_aui64RenderUs = 0;
		m_aui64RenderFrames = 0;
		{
			std::lock_guard<std::mutex> lgInput( m_mInput );
			m_pbnEmu->UpdatePeripherals( m_vControllers );
		}
		{
			std::lock_guard<std::mutex> lgSignal( m_mSignal );
			m_bDirty = false;
			m_bPubNew = false;
			m_ui64Frame = 0;
			m_bGpuResized = true;
			m_bGpuSelected = IsVulkanFilter( Filter() );
		}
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
	 * Sets the global audio options.  They are applied at once if the emulation thread is not running, otherwise by the thread before its
	 *	next frame.
	 *
	 * \param _aoGlobal The global audio options.
	 */
	void CPortableEmulator::SetAudioOptions( const LSN_AUDIO_OPTIONS &_aoGlobal ) {
		std::lock_guard<std::mutex> lgAudio( m_mAudio );
		Options().aoGlobalAudioOptions = _aoGlobal;
		if ( m_tThread.joinable() ) { m_abAudioDirty = true; }
		else { m_pbnEmu->ApplyAudioOptions(); }
	}

	/**
	 * Sets the global and per-game audio options and the stream-to-file options and histories.  They are applied at once if the emulation
	 *	thread is not running, otherwise by the thread before its next frame.
	 *
	 * \param _oAudio The options from which to copy the audio settings.
	 */
	void CPortableEmulator::SetAudioOptions( const LSN_OPTIONS &_oAudio ) {
		std::lock_guard<std::mutex> lgAudio( m_mAudio );
		LSN_OPTIONS & oOptions = Options();
		oOptions.aoGlobalAudioOptions = _oAudio.aoGlobalAudioOptions;
		oOptions.aoThisGameAudioOptions = _oAudio.aoThisGameAudioOptions;
		oOptions.stfStreamOptionsRaw = _oAudio.stfStreamOptionsRaw;
		oOptions.stfStreamOptionsOutCapture = _oAudio.stfStreamOptionsOutCapture;
		oOptions.wsRawAudioPath = _oAudio.wsRawAudioPath;
		oOptions.wsOutAudioPath = _oAudio.wsOutAudioPath;
		oOptions.vRawStartHistory = _oAudio.vRawStartHistory;
		oOptions.vRawEndHistory = _oAudio.vRawEndHistory;
		oOptions.vOutStartHistory = _oAudio.vOutStartHistory;
		oOptions.vOutEndHistory = _oAudio.vOutEndHistory;
		if ( m_tThread.joinable() ) { m_abAudioDirty = true; }
		else { m_pbnEmu->ApplyAudioOptions(); }
	}

	/**
	 * Gets the APU clock rate of the loaded system.
	 *
	 * \return Returns the APU clock rate, in Hz.
	 */
	double CPortableEmulator::ApuHz() {
		std::lock_guard<std::mutex> lgAudio( m_mAudio );
		return m_pbnEmu->GetSystem() ? m_pbnEmu->GetSystem()->GetApuHz() : 0.0;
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
	 * Loads the ROM database (Database/nes20db.zip), converting it once to a fast .lsdb file in the cache folder.
	 *
	 * \param _pResFolder The folder containing the Database/ folder.
	 * \param _pCacheFolder A writable cache folder for the converted database.
	 * \return Returns the number of database entries loaded.
	 */
	size_t CPortableEmulator::LoadDatabase( const std::filesystem::path &_pResFolder, const std::filesystem::path &_pCacheFolder ) {
		std::error_code ecError;
		std::filesystem::path pFast = _pCacheFolder / "nes20db.lsdb";
		if ( !std::filesystem::exists( pFast, ecError ) ) {
			std::filesystem::path pZip = _pResFolder / "Database" / "nes20db.zip";
			if ( !std::filesystem::exists( pZip, ecError ) ) { return 0; }
			std::filesystem::create_directories( _pCacheFolder, ecError );
			CDatabase::ConvertXmlDatabase( pZip, pFast );
		}
		if ( !std::filesystem::exists( pFast, ecError ) ) { return 0; }
		return CDatabase::LoadDatabase( pFast );
	}

	/**
	 * Starts running the loaded ROM on the emulation thread (and starts the render thread).
	 */
	void CPortableEmulator::Start() {
		if ( !IsRomLoaded() || m_tThread.joinable() ) { return; }
		m_abStop = false;
		{
			std::lock_guard<std::mutex> lgSignal( m_mSignal );
			m_bRenderStop = false;
			m_bGpuResized = true;
		}
		m_tRenderThread = std::thread( &CPortableEmulator::RenderThread, this );
		m_abEmuThreadDone = false;
		m_tThread = std::thread( &CPortableEmulator::EmuThread, this );
	}

	/**
	 * Stops the emulation and render threads.
	 */
	void CPortableEmulator::Stop() {
		m_abStop = true;
		if ( m_tThread.joinable() ) {
			if ( IsRecordingVideo() ) {
				auto aLastProgress = std::chrono::steady_clock::now();
				uint64_t ui64LastFrames = m_aui64RenderFrames;
				bool bAborted = false;
				while ( !m_abEmuThreadDone && !bAborted ) {
					std::this_thread::sleep_for( std::chrono::milliseconds( 1 ) );
					const auto aNow = std::chrono::steady_clock::now();
					if ( m_aui64RenderFrames != ui64LastFrames ) {
						ui64LastFrames = m_aui64RenderFrames;
						aLastProgress = aNow;
					}
					if ( aNow - aLastProgress > std::chrono::seconds( 10 ) ) {
						m_pbnEmu->SetVideoExportAbort( true );
						bAborted = true;
					}
				}
			}
			m_tThread.join();
			m_pbnEmu->SetVideoExportAbort( false );
		}
		{
			std::lock_guard<std::mutex> lgSignal( m_mSignal );
			m_bRenderStop = true;
		}
		m_cvRender.notify_all();
		if ( m_tRenderThread.joinable() ) { m_tRenderThread.join(); }
	}

	/**
	 * Gets the most recent frame rendered by software and sets the size at which later frames are rendered.  Call on the UI thread.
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
		std::unique_lock<std::mutex> ulLock( m_mSignal );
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
	 * Sets the video filter.  It takes effect at the next frame, or right away while the game is paused.  Vulkan filters are accepted
	 *	only while Vulkan is available.
	 *
	 * \param _fFilter The filter to use.
	 */
	void CPortableEmulator::SetFilter( CFilterBase::LSN_FILTERS _fFilter ) {
		if ( !IsSoftwareFilter( _fFilter ) && !(IsVulkanFilter( _fFilter ) && VulkanAvailable()) ) { return; }
		m_fPreferredFilter = _fFilter;
		{
			std::lock_guard<std::mutex> lgLock( m_mRender );
			m_pbnEmu->SetCurFilter( _fFilter );
			if ( !IsRomLoaded() || m_pbnEmu->RomIsPaused() || !IsRunning() ) { m_pbnEmu->ShowFilterChange(); }
		}
		{
			std::lock_guard<std::mutex> lgSignal( m_mSignal );
			m_bGpuSelected = IsVulkanFilter( _fFilter );
			m_bGpuResized = true;
		}
		RequestRender();
	}

	/**
	 * Gets the software filter that produces the same image as a Vulkan filter (used when Vulkan is not available).
	 *
	 * \param _fFilter The filter.
	 * \return Returns the software equivalent of a Vulkan filter, or _fFilter itself if it is a software filter.
	 */
	CFilterBase::LSN_FILTERS CPortableEmulator::SoftwareEquivalent( CFilterBase::LSN_FILTERS _fFilter ) {
		if ( IsVulkanFilter( _fFilter ) ) { return CBeesNes::Vulkan1FilterToSoftware( _fFilter ); }
		return IsSoftwareFilter( _fFilter ) ? _fFilter : CFilterBase::LSN_F_AUTO_LSPIRO;
	}

	/**
	 * Determines whether the Vulkan filters can be used:  a render target has been set and Vulkan is supported.
	 *
	 * \return Returns true if the Vulkan filters can be used.
	 */
	bool CPortableEmulator::VulkanAvailable() {
#ifdef LSN_VULKAN1
		return CVulkanFilterBase::HasTarget() && CVulkan::Supported();
#else
		return false;
#endif	// #ifdef LSN_VULKAN1
	}

	/**
	 * Sets the target (the CAMetalLayer on macOS) into which the Vulkan filters render.  Pass nullptr to clear it once no Vulkan filter
	 *	uses it.
	 *
	 * \param _pvLayer The target, or nullptr.
	 * \param _ui32W The width of the target, in pixels.
	 * \param _ui32H The height of the target, in pixels.
	 * \return Returns true if the target was set.
	 */
	bool CPortableEmulator::SetVulkanTarget( void * _pvLayer, uint32_t _ui32W, uint32_t _ui32H ) {
#ifdef LSN_VULKAN1
		return CVulkanFilterBase::SetRenderTarget( _pvLayer, _ui32W, _ui32H );
#else
		static_cast<void>(_pvLayer);
		static_cast<void>(_ui32W);
		static_cast<void>(_ui32H);
		return false;
#endif	// #ifdef LSN_VULKAN1
	}

	/**
	 * Sets the size of the GPU render target and the rectangle within it in which the image is drawn.  The render thread applies a change
	 *	before its next frame.
	 *
	 * \param _ui32TargetW The width of the render target, in pixels.
	 * \param _ui32TargetH The height of the render target, in pixels.
	 * \param _i32Left The left of the image rectangle, in pixels.
	 * \param _i32Top The top of the image rectangle, in pixels.
	 * \param _ui32W The width of the image rectangle, in pixels.
	 * \param _ui32H The height of the image rectangle, in pixels.
	 */
	void CPortableEmulator::SetGpuViewport( uint32_t _ui32TargetW, uint32_t _ui32TargetH, int32_t _i32Left, int32_t _i32Top, uint32_t _ui32W, uint32_t _ui32H ) {
		std::lock_guard<std::mutex> lgSignal( m_mSignal );
		if ( m_ui32GpuTargetW != _ui32TargetW || m_ui32GpuTargetH != _ui32TargetH || m_i32GpuLeft != _i32Left || m_i32GpuTop != _i32Top ||
			m_ui32GpuW != _ui32W || m_ui32GpuH != _ui32H ) {
			m_ui32GpuTargetW = _ui32TargetW;
			m_ui32GpuTargetH = _ui32TargetH;
			m_i32GpuLeft = _i32Left;
			m_i32GpuTop = _i32Top;
			m_ui32GpuW = _ui32W;
			m_ui32GpuH = _ui32H;
			m_bGpuResized = true;
			m_cvRender.notify_one();
		}
	}

	/**
	 * Gets the number of frames finished since the ROM was loaded.
	 *
	 * \return Returns the frame number.
	 */
	uint64_t CPortableEmulator::FrameCount() {
		std::lock_guard<std::mutex> lgSignal( m_mSignal );
		return m_ui64Frame;
	}

	/**
	 * Pauses or unpauses emulation.  This works whether or not a ROM is loaded.
	 */
	void CPortableEmulator::TogglePause() {
		m_pbnEmu->TogglePauseRom();
	}

	/**
	 * Resets the loaded ROM (the console's Reset button).
	 */
	void CPortableEmulator::Reset() {
		if ( !IsRomLoaded() ) { return; }
		const bool bRunning = IsRunning();
		Stop();
		m_pbnEmu->ResetRom();
		if ( bRunning ) { Start(); }
	}

	/**
	 * Turns the console off and on again (a hard reset), keeping the loaded ROM.
	 */
	void CPortableEmulator::PowerCycle() {
		if ( !IsRomLoaded() ) { return; }
		const bool bRunning = IsRunning();
		Stop();
		m_pbnEmu->PowerCycle();
		if ( bRunning ) { Start(); }
	}

	/**
	 * Stops emulation and closes the loaded ROM, saving its battery-backed RAM.
	 */
	void CPortableEmulator::PowerOff() {
		Stop();
		{
			std::lock_guard<std::mutex> lgLock( m_mRender );
			std::lock_guard<std::mutex> lgAudio( m_mAudio );
			m_pbnEmu->CloseRom();
		}
		m_u16RomName.clear();
		m_u16RomPath.clear();
		std::lock_guard<std::mutex> lgSignal( m_mSignal );
		m_bDirty = false;
		m_bPubNew = false;
		m_vPublished.clear();
	}

	/**
	 * Gets the note the window title adds after the name of the loaded ROM when its mapper is only partly supported or not supported
	 *	(as on Windows).
	 *
	 * \return Returns the localized "Partial Support" or "Bad Support", or nullptr if the mapper is supported or no ROM is loaded.
	 */
	const char * CPortableEmulator::SupportNote() const {
		const CSystemBase * psbSystem = m_pbnEmu->GetSystem();
		if ( !psbSystem || !psbSystem->IsRomLoaded() || !psbSystem->GetRom() ) { return nullptr; }
		const uint16_t ui16Mapper = psbSystem->GetRom()->riInfo.ui16Mapper;
		if ( ui16Mapper == 4 || ui16Mapper == 37 || ui16Mapper == 118 || ui16Mapper == 119 ) { return CPortableStrings::m_pcPartialSupport; }
		if ( !psbSystem->GetRom()->riInfo.bMapperSupported ) { return CPortableStrings::m_pcBadSupport; }
		return nullptr;
	}

	/**
	 * Passes a key press to the cheat hotkeys.  Call from the UI thread for every key press.
	 *
	 * \param _ui32NativeKey The native key code.
	 * \param _ui8Modifiers The CCheatManager::LSN_KEY_MODIFIERS held with the key.
	 */
	void CPortableEmulator::CheatKeyPressed( uint32_t _ui32NativeKey, uint8_t _ui8Modifiers ) {
		CCheatManager::LSN_CHEAT_KEY kKey;
		kKey.ui32Code = _ui32NativeKey + 1;
		kKey.ui8Modifiers = _ui8Modifiers;
		CheatManager().KeyPressed( kKey );
	}

	/**
	 * Sets the USB controllers that are connected and re-applies the input configuration to them.
	 *
	 * \param _vControllers The connected controllers.
	 */
	void CPortableEmulator::UpdatePeripherals( const std::vector<CUsbControllerBase *> &_vControllers ) {
		std::lock_guard<std::mutex> lgInput( m_mInput );
		try {
			m_vControllers = _vControllers;
		}
		catch ( ... ) { m_vControllers.clear(); }
		m_pbnEmu->UpdatePeripherals( m_vControllers );
	}

	/**
	 * Sets the global and per-game input options and applies them to the peripherals.
	 *
	 * \param _ioGlobal The global input options.
	 * \param _ioThisGame The input options of the loaded ROM.
	 */
	void CPortableEmulator::SetInputOptions( const LSN_INPUT_OPTIONS &_ioGlobal, const LSN_INPUT_OPTIONS &_ioThisGame ) {
		std::lock_guard<std::mutex> lgInput( m_mInput );
		Options().ioGlobalInputOptions = _ioGlobal;
		Options().ioThisGameInputOptions = _ioThisGame;
		m_pbnEmu->UpdatePeripherals( m_vControllers );
	}

	/**
	 * Gets the palette options in effect for a region:  the per-game options, or the global ones if the per-game options use the global
	 *	ones.
	 *
	 * \param _pmRegion The region.
	 * \return Returns the palette options of the region.
	 */
	const LSN_PALETTE_OPTIONS & CPortableEmulator::PaletteOptions( LSN_PPU_METRICS _pmRegion ) const {
		if ( size_t( _pmRegion ) >= LSN_PM_CONSOLE_TOTAL ) { _pmRegion = LSN_PM_NTSC_M; }
		const LSN_OPTIONS & oOptions = m_pbnEmu->Options();
		const LSN_PALETTE_OPTIONS & poGame = oOptions.poThisGamePalette[_pmRegion];
		if ( HasPerGame() && !poGame.bUseGlobal ) { return poGame; }
		return oOptions.poGlobalPalettes[_pmRegion];
	}

	/**
	 * Applies the video options (palette, filter settings, and host display) and redraws the current frame.  The emulation thread is
	 *	stopped meanwhile, as on Windows, because some settings reallocate the buffers into which the PPU renders.
	 */
	void CPortableEmulator::ApplyVideoOptions() {
		const bool bRunning = IsRunning();
		Stop();
		{
			std::lock_guard<std::mutex> lgLock( m_mRender );
			m_pbnEmu->ApplyFilterOptions();
			m_pbnEmu->ApplyPaletteOptions();
			m_pbnEmu->UpdateNoise();
			m_pbnEmu->UpdateRatioActual();
			if ( !m_pbnEmu->ShowFilterChange() ) { m_pbnEmu->RefreshFrame(); }
		}
		{
			std::lock_guard<std::mutex> lgSignal( m_mSignal );
			m_bGpuResized = true;
		}
		if ( bRunning ) { Start(); }
		RequestRender();
	}

	/**
	 * Loads the palette selected in palette options:  the selected file, then a file with the same name in the palette folder, then the
	 *	default palette of the region.
	 *
	 * \param _npPalette The palette into which to load the file.
	 * \param _poOptions The palette options.
	 * \param _pmRegion The region, which selects the default palette.
	 * \return Returns true if a palette was loaded.
	 */
	bool CPortableEmulator::LoadPaletteFile( CNesPalette &_npPalette, const LSN_PALETTE_OPTIONS &_poOptions, LSN_PPU_METRICS _pmRegion ) {
		try {
			if ( !_poOptions.wsPath.empty() ) {
				const std::filesystem::path pPath( _poOptions.wsPath );
				if ( _npPalette.LoadFromFile( pPath ) ) { return true; }
				if ( _npPalette.LoadFromFile( std::filesystem::path( CBeesNes::DefaultPaletteFolder() ) / pPath.filename() ) ) { return true; }
			}
			const bool bNtsc = _pmRegion == LSN_PM_NTSC_M || _pmRegion == LSN_PM_NTSC_J;
			return _npPalette.LoadFromFile( std::filesystem::path( bNtsc ? CBeesNes::DefaultNtscPalette() : CBeesNes::DefaultPalPalette() ) );
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Informs the host that a frame has been rendered:  swaps the render targets (CBeesNes::Swap()) and wakes the render thread.  Called
	 *	on the emulation thread.
	 */
	void CPortableEmulator::Swap() {
		m_pbnEmu->InputMovieFrameEnd();
		if LSN_UNLIKELY( m_pbnEmu->IsExportingVideo() ) {
			if ( !m_pbnEmu->VideoExportFrameBoundary() ) { m_abExportNeedsStop = true; }
		}
		{
			std::lock_guard<std::mutex> lgLock( m_mRender );
			m_pbnEmu->Swap( true );
		}
		{
			std::lock_guard<std::mutex> lgSignal( m_mSignal );
			m_bDirty = true;
			++m_ui64Frame;
		}
		m_cvRender.notify_one();
	}

	/**
	 * Polls the controllers and latches their buttons (a write to $4016).  Called on the emulation thread.
	 *
	 * \param _ui8Value The value written to $4016.
	 */
	void CPortableEmulator::PollPort( uint8_t _ui8Value ) {
		std::lock_guard<std::mutex> lgInput( m_mInput );
		if ( m_abInBackground ) {
			m_pbnEmu->Write4016( _ui8Value, false );
			return;
		}
		for ( size_t I = 0; I < m_vControllers.size(); ++I ) {
			m_vControllers[I]->Poll();
		}
		m_pbnEmu->Write4016( _ui8Value );
	}

	/**
	 * Reads a controller port.  Called on the emulation thread.
	 *
	 * \param _ui16Address The address being read ($4016 or $4017).
	 * \return Returns the value read from the port.
	 */
	uint8_t CPortableEmulator::Read( uint16_t _ui16Address ) {
		std::lock_guard<std::mutex> lgInput( m_mInput );
		return _ui16Address == 0x4016 ? m_pbnEmu->Read4016() : m_pbnEmu->Read4017();
	}

	/**
	 * Starts recording a movie with the video-recording options (Options().veoVideoExport).  The emulation is stopped meanwhile so that
	 *	it is not in the middle of a frame.  Call on the UI thread.
	 *
	 * \param _sError Receives a UTF-8 error message on failure.
	 * \return Returns true if recording started.
	 */
	bool CPortableEmulator::StartVideoRecording( std::string &_sError ) {
		_sError.clear();
		if ( IsRecordingVideo() ) { return true; }
		const bool bWasRunning = IsRunning();
		Stop();
		std::wstring wsError;
		bool bRet;
		{
			std::lock_guard<std::mutex> lgLock( m_mRender );
			bRet = m_pbnEmu->StartVideoExport( wsError );
		}
		m_abExportNeedsStop = false;
		if ( bWasRunning ) { Start(); }
		_sError = CFfmpegProcess::ToUtf8( wsError );
		return bRet;
	}

	/**
	 * Takes a screenshot of the next frame that is rendered (the current frame is rendered again if no new frame is coming) and saves
	 *	it in the Screenshots folder (see CBeesNes::DefaultScreenshotsFolder()).  Does nothing if no ROM is loaded.  Call on the UI thread.
	 */
	void CPortableEmulator::TakeScreenshot() {
		if ( !IsRomLoaded() ) { return; }
		m_pbnEmu->RequestScreenshot();
		if ( IsRunning() && !IsPaused() ) { return; }
		{
			std::lock_guard<std::mutex> lgLock( m_mRender );
			m_pbnEmu->RefreshFrame();
		}
		{
			std::lock_guard<std::mutex> lgSignal( m_mSignal );
			m_bDirty = true;
		}
		m_cvRender.notify_one();
	}

	/**
	 * Stops recording a movie (or cancels a recording that is waiting for its start condition) and waits for FFmpeg to finish the
	 *	file.  The emulation is stopped meanwhile.  Call on the UI thread.
	 *
	 * \param _sError Receives a UTF-8 error message on failure (including an earlier failure that ended the recording).
	 * \return Returns true if every movie file was finished without error.
	 */
	bool CPortableEmulator::StopVideoRecording( std::string &_sError ) {
		_sError.clear();
		if ( !IsRecordingVideo() ) { return true; }
		const bool bWasRunning = IsRunning();
		Stop();
		std::wstring wsError;
		bool bRet;
		{
			std::lock_guard<std::mutex> lgLock( m_mRender );
			bRet = m_pbnEmu->StopVideoExport( wsError );
		}
		m_abExportNeedsStop = false;
		if ( bWasRunning ) { Start(); }
		_sError = CFfmpegProcess::ToUtf8( wsError );
		return bRet;
	}

	/**
	 * Starts playing an input-playback file (and recording a video of it if asked; the recording stops by itself when the movie ends).
	 *	The emulation is stopped meanwhile.  Call on the UI thread.
	 *
	 * \param _imMovie The movie to play.  It is moved into the player.
	 * \param _imoOptions How to play it.
	 * \param _sError Receives a UTF-8 error message (on failure, or if only the recording failed to start).
	 * \return Returns true if playback started.
	 */
	bool CPortableEmulator::StartInputMovie( CInputMovie &&_imMovie, const LSN_INPUT_MOVIE_OPTIONS &_imoOptions, std::string &_sError ) {
		_sError.clear();
		const bool bWasRunning = IsRunning();
		Stop();
		std::wstring wsError;
		bool bRet;
		{
			std::lock_guard<std::mutex> lgLock( m_mRender );
			bRet = m_pbnEmu->StartInputMovie( std::move( _imMovie ), _imoOptions, wsError );
		}
		m_abExportNeedsStop = false;
		if ( bWasRunning || bRet ) { Start(); }
		_sError = CFfmpegProcess::ToUtf8( wsError );
		return bRet;
	}

	/**
	 * Stops playing the input-playback file, and stops the video recording that was started with it.  The emulation is stopped
	 *	meanwhile.  Call on the UI thread.
	 *
	 * \param _sError Receives a UTF-8 error message if the recording could not be finished.
	 */
	void CPortableEmulator::StopInputMovie( std::string &_sError ) {
		_sError.clear();
		const bool bWasRunning = IsRunning();
		Stop();
		const bool bStopExport = m_pbnEmu->InputMovieOwnsExport();
		m_pbnEmu->StopInputMovie();
		if ( bStopExport ) {
			std::wstring wsError;
			{
				std::lock_guard<std::mutex> lgLock( m_mRender );
				m_pbnEmu->StopVideoExport( wsError );
			}
			m_abExportNeedsStop = false;
			_sError = CFfmpegProcess::ToUtf8( wsError );
		}
		if ( bWasRunning ) { Start(); }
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
		constexpr auto LSN_LONG_GAP = std::chrono::milliseconds( 250 );
		CCheatManager & cmCheats = CheatManager();
		CSystemBase * psbSystem = m_pbnEmu->GetSystem();
		bool bInBg = !m_abInBackground;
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
			if LSN_UNLIKELY( m_abAudioDirty ) {
				m_abAudioDirty = false;
				std::lock_guard<std::mutex> lgAudio( m_mAudio );
				m_pbnEmu->ApplyAudioOptions();
			}
			if LSN_UNLIKELY( bInBg != m_abInBackground ) {
				bInBg = m_abInBackground;
				m_pbnEmu->SetInBackground( bInBg );
			}
			if LSN_UNLIKELY( cmCheats.SyncPending() ) { cmCheats.ProcessPendingSync(); }
			m_pbnEmu->InputMovieTick();
			psbSystem->Tick();
			if LSN_LIKELY( std::chrono::steady_clock::now() - aStart < LSN_SLICE ) {
				std::this_thread::sleep_for( LSN_SLICE );
			}
		}
		m_abEmuThreadDone = true;
	}

	/**
	 * The render thread:  renders each finished frame (CBeesNes::Render()) and copies software results for the UI thread.
	 */
	void CPortableEmulator::RenderThread() {
#ifdef __APPLE__
		::pthread_set_qos_class_self_np( QOS_CLASS_USER_INTERACTIVE, 0 );
#endif	// #ifdef __APPLE__
		lsn::CScopedNoSubnormals snsNoSubnormals;
		for ( ;; ) {
			bool bDirty, bResized, bGpuResized;
			uint32_t ui32OutW, ui32OutH, ui32GpuTargetW, ui32GpuTargetH, ui32GpuW, ui32GpuH;
			int32_t i32GpuLeft, i32GpuTop;
			uint64_t ui64Frame;
			{
				std::unique_lock<std::mutex> ulLock( m_mSignal );
				m_cvRender.wait( ulLock, [this]() {
					return m_bRenderStop || m_bGpuResized ||
						((m_bDirty || m_bResized) && ((m_ui32OutW && m_ui32OutH) || m_bGpuSelected || m_pbnEmu->IsCapturingVideo()));
				} );
				if LSN_UNLIKELY( m_bRenderStop ) { break; }
				bDirty = m_bDirty;
				bResized = m_bResized;
				bGpuResized = m_bGpuResized;
				ui32OutW = m_ui32OutW;
				ui32OutH = m_ui32OutH;
				ui32GpuTargetW = m_ui32GpuTargetW;
				ui32GpuTargetH = m_ui32GpuTargetH;
				i32GpuLeft = m_i32GpuLeft;
				i32GpuTop = m_i32GpuTop;
				ui32GpuW = m_ui32GpuW;
				ui32GpuH = m_ui32GpuH;
				ui64Frame = m_ui64Frame;
				m_bDirty = false;
				m_bResized = false;
				m_bGpuResized = false;
			}

			const auto aStart = std::chrono::steady_clock::now();
			bool bDone = false;
			bool bCounted = false;
			uint32_t ui32DoneW = 0, ui32DoneH = 0;
			{
				std::lock_guard<std::mutex> lgLock( m_mRender );
				const CBeesNes::LSN_CUR_FILTER_AND_RENDER_TARGET & cfartInfo = m_pbnEmu->RenderInfo();
				const bool bGpu = cfartInfo.pfbPrevFilter && cfartInfo.pfbPrevFilter->IsGpuFilter();
#ifdef LSN_VULKAN1
				if ( bGpuResized && ui32GpuTargetW && ui32GpuTargetH ) {
					if ( ui32GpuTargetW != m_ui32GpuAppliedW || ui32GpuTargetH != m_ui32GpuAppliedH ) {
						CVulkanFilterBase::SetRenderTargetSize( ui32GpuTargetW, ui32GpuTargetH );
						m_ui32GpuAppliedW = ui32GpuTargetW;
						m_ui32GpuAppliedH = ui32GpuTargetH;
					}
					m_pbnEmu->WindowResized();
					if ( bGpu ) { m_pbnEmu->RefreshFrame(); }
				}
#else
				static_cast<void>(bGpuResized);
				static_cast<void>(ui32GpuTargetW);
				static_cast<void>(ui32GpuTargetH);
#endif	// #ifdef LSN_VULKAN1
				if ( bGpu ) {
					if ( ui32GpuW && ui32GpuH ) {
						m_pbnEmu->Render( i32GpuLeft, i32GpuTop, ui32GpuW, ui32GpuH );
#ifdef LSN_VULKAN1
						if ( cfartInfo.pfbPrevFilter && cfartInfo.pfbPrevFilter->IsGpuFilter() &&
							static_cast<CGpuFilterBase *>(cfartInfo.pfbPrevFilter)->GpuApi() == CFilterBase::LSN_GA_VULKAN ) {
							static_cast<CVulkanFilterBase *>(cfartInfo.pfbPrevFilter)->Present();
						}
#endif	// #ifdef LSN_VULKAN1
						bCounted = bDirty;
					}
				}
				else if ( bDirty || bResized ) {
					if ( bResized && !cfartInfo.bDirty ) { m_pbnEmu->RefreshFrame(); }
					const bool bWillRender = cfartInfo.bDirty;
					const uint32_t ui32RenderW = (ui32OutW && ui32OutH) ? ui32OutW : m_ui32Width;
					const uint32_t ui32RenderH = (ui32OutW && ui32OutH) ? ui32OutH : m_ui32Height;
					m_pbnEmu->Render( 0, 0, ui32RenderW, ui32RenderH );
					if ( bWillRender && ui32OutW && ui32OutH ) {
						bDone = CopySoftwareFrame( ui32OutW, ui32OutH );
						ui32DoneW = ui32OutW;
						ui32DoneH = ui32OutH;
					}
					bCounted = bWillRender;
				}
				m_pbnEmu->FinishScreenshot();
			}
			m_pbnEmu->FinishRenderedFrame();
			if ( bCounted ) {
				m_aui64RenderUs += uint64_t( std::chrono::duration_cast<std::chrono::microseconds>( std::chrono::steady_clock::now() - aStart ).count() );
				++m_aui64RenderFrames;
			}
			if LSN_LIKELY( bDone ) {
				std::lock_guard<std::mutex> lgSignal( m_mSignal );
				m_vWork.swap( m_vPublished );
				m_ui32PubW = ui32DoneW;
				m_ui32PubH = ui32DoneH;
				m_ui64PubFrame = ui64Frame;
				m_bPubNew = true;
			}
		}
	}

	/**
	 * Wakes the render thread to render the frame again (after a filter or option change, or while a recording waits for a frame).
	 */
	void CPortableEmulator::RequestRender() {
		{
			std::lock_guard<std::mutex> lgSignal( m_mSignal );
			m_bDirty = true;
		}
		m_cvRender.notify_one();
	}

	/**
	 * Copies the last software result of CBeesNes::Render() into m_vWork as top-down BGRA pixels, scaling it to the given size if it
	 *	is not that size already.  Call on the render thread with m_mRender locked.
	 *
	 * \param _ui32W The width of the result, in pixels.
	 * \param _ui32H The height of the result, in pixels.
	 * \return Returns true if m_vWork was filled.
	 */
	bool CPortableEmulator::CopySoftwareFrame( uint32_t _ui32W, uint32_t _ui32H ) {
		const CBeesNes::LSN_CUR_FILTER_AND_RENDER_TARGET & cfartInfo = m_pbnEmu->RenderInfo();
		const uint8_t * pui8Src = cfartInfo.pui8LastFilteredResult;
		const uint32_t ui32SrcW = cfartInfo.ui32Width, ui32SrcH = cfartInfo.ui32Height;
		const uint32_t ui32Bpp = cfartInfo.ui16Bits == 24 ? 3 : 4;
		const uint32_t ui32Stride = std::max( cfartInfo.ui32Stride, uint32_t( CFilterBase::RowStride( ui32SrcW, ui32Bpp * 8 ) ) );
		const bool bMirrored = cfartInfo.bMirrored;
		if ( !pui8Src || !ui32SrcW || !ui32SrcH || !_ui32W || !_ui32H ) { return false; }
		try {
			m_vWork.resize( size_t( _ui32W ) * _ui32H );
		}
		catch ( ... ) { return false; }
		uint32_t * pui32Dst = m_vWork.data();
		CThreadPool::Shared().For( _ui32H, 32, [&]( size_t _sStart, size_t _sEnd, size_t ) {
			for ( size_t Y = _sStart; Y < _sEnd; ++Y ) {
				const size_t sSrcY = (size_t( Y ) * ui32SrcH) / _ui32H;
				const uint8_t * pui8Row = pui8Src + size_t( bMirrored ? (ui32SrcH - 1 - sSrcY) : sSrcY ) * ui32Stride;
				uint32_t * pui32Row = pui32Dst + Y * _ui32W;
				if ( ui32Bpp == 4 && ui32SrcW == _ui32W ) {
					std::memcpy( pui32Row, pui8Row, size_t( _ui32W ) * sizeof( uint32_t ) );
					continue;
				}
				for ( uint32_t X = 0; X < _ui32W; ++X ) {
					const uint8_t * pui8Pix = pui8Row + size_t( (uint64_t( X ) * ui32SrcW) / _ui32W ) * ui32Bpp;
					pui32Row[X] = 0xFF000000 | (uint32_t( pui8Pix[2] ) << 16) | (uint32_t( pui8Pix[1] ) << 8) | uint32_t( pui8Pix[0] );
				}
			}
		} );
		return true;
	}

	/**
	 * Saves the per-game settings of the loaded ROM.
	 *
	 * \return Returns true if a ROM is loaded and its settings were saved.
	 */
	bool CPortableEmulator::SavePerGame() {
		if ( !HasPerGame() ) { return false; }
		return m_pbnEmu->SavePerGameSettings( m_pbnEmu->PerGameSettingsPath() );
	}

	/**
	 * Called by CBeesNes (on the emulation thread) while it waits for a frame to be rendered for a recording.
	 *
	 * \param _pvParm A pointer to this object.
	 */
	void CPortableEmulator::ExportRedraw( void * _pvParm ) {
		static_cast<CPortableEmulator *>(_pvParm)->RequestRender();
	}

}	// namespace lsn
