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
#include "../Localization/LSNLocalization.h"
#include "../Options/LSNVideoOptionsFields.h"
#include "../Utilities/LSNUtilities.h"
#include "LSNPortableSettings.h"
#include "LSNPortableStrings.h"
#include "LSNPortableSystems.h"
#include "../Peripherals/LSNStdController.h"
#include "../Utilities/LSNScopedNoSubnormals.h"
#include "../Utilities/LSNThreadPool.h"
#include "../Apu/LSNApuBase.h"
#include "../Filters/LSNGpuFilterBase.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <cwchar>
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
		m_abAudioDirty( false ),
		m_abInBackground( false ),
		m_aui64LongGaps( 0 ),
		m_aui64MaxGapUs( 0 ),
		m_aui64RenderUs( 0 ),
		m_aui64RenderFrames( 0 ),
		m_ui32Width( 256 ),
		m_ui32Height( 240 ) {
		m_pPoller.m_ppeEmu = this;
		m_oOptions.dApuHz = 0.0;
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
		std::memset( m_pfbFilterTable, 0, sizeof( m_pfbFilterTable ) );
		std::memcpy( m_pfbFilterTable, pfbTmp, sizeof( pfbTmp ) );
#ifdef LSN_VULKAN1
		auto aRow = [this]( CFilterBase::LSN_FILTERS _fFilter, CFilterBase * _pfbNtsc, CFilterBase * _pfbNtscJ, CFilterBase * _pfbPal, CFilterBase * _pfbDendy, CFilterBase * _pfbPalM, CFilterBase * _pfbPalN ) {
			CFilterBase ** ppfbRow = m_pfbFilterTable[_fFilter];
			ppfbRow[LSN_PM_NTSC_M] = _pfbNtsc;
			ppfbRow[LSN_PM_NTSC_J] = _pfbNtscJ;
			ppfbRow[LSN_PM_PAL] = _pfbPal;
			ppfbRow[LSN_PM_DENDY] = _pfbDendy;
			ppfbRow[LSN_PM_PALM] = _pfbPalM;
			ppfbRow[LSN_PM_PALN] = _pfbPalN;
		};
		auto aAll = [&]( CFilterBase::LSN_FILTERS _fFilter, CFilterBase * _pfbFilter ) { aRow( _fFilter, _pfbFilter, _pfbFilter, _pfbFilter, _pfbFilter, _pfbFilter, _pfbFilter ); };
		aAll( CFilterBase::LSN_F_INDEXED_VULKAN1, &m_vpfVulkanPalette );
		aAll( CFilterBase::LSN_F_NTSC_BLARGG_VULKAN1, &m_vnbfVulkanBlarggNtscFilter );
		aAll( CFilterBase::LSN_F_NTSC_CRT_FULL_VULKAN1, &m_vncfVulkanEmmirNtscFullFilter );
		aAll( CFilterBase::LSN_F_PAL_CRT_FULL_VULKAN1, &m_vncfVulkanEmmirPalFullFilter );
		aAll( CFilterBase::LSN_F_LSPIRONTSC_VULKAN1, &m_vnlsfVulkanLSpiroNtsc );
		aAll( CFilterBase::LSN_F_LSPIROPAL_VULKAN1, &m_vplsfVulkanLSpiroPal );
		aAll( CFilterBase::LSN_F_LSPIRODENDY_VULKAN1, &m_vplsfVulkanLSpiroDendy );
		aAll( CFilterBase::LSN_F_LSPIROPALM_VULKAN1, &m_vplsfVulkanLSpiroPalM );
		aAll( CFilterBase::LSN_F_LSPIROPALN_VULKAN1, &m_vplsfVulkanLSpiroPalN );
		aRow( CFilterBase::LSN_F_AUTO_CRT_FULL_VULKAN1, &m_vncfVulkanEmmirNtscFullFilter, &m_vncfVulkanEmmirNtscJFullFilter, &m_vncfVulkanEmmirPalFullFilter,
			&m_vncfVulkanEmmirDendyFullFilter, &m_vncfVulkanEmmirPalFullFilter, &m_vncfVulkanEmmirPalFullFilter );
		aRow( CFilterBase::LSN_F_LSPIRO_AUTO_VULKAN1, &m_vnlsfVulkanLSpiroNtsc, &m_vnlsfVulkanLSpiroNtscJ, &m_vplsfVulkanLSpiroPal,
			&m_vplsfVulkanLSpiroDendy, &m_vplsfVulkanLSpiroPalM, &m_vplsfVulkanLSpiroPalN );
		aAll( CFilterBase::LSN_F_NTSC_J_BLARGG_VULKAN1, &m_vnbfVulkanBlarggNtscJFilter );
		aAll( CFilterBase::LSN_F_NTSC_J_CRT_FULL_VULKAN1, &m_vncfVulkanEmmirNtscJFullFilter );
		aAll( CFilterBase::LSN_F_LSPIRONTSC_J_VULKAN1, &m_vnlsfVulkanLSpiroNtscJ );
		aAll( CFilterBase::LSN_F_DENDY_CRT_FULL_VULKAN1, &m_vncfVulkanEmmirDendyFullFilter );

		m_vnlsfVulkanLSpiroNtsc.CVulkanFilterBase::SetFps( 60.098813897440515529533511098629f );
		m_vnlsfVulkanLSpiroNtscJ.CVulkanFilterBase::SetFps( 60.098813897440515529533511098629f );
		m_vplsfVulkanLSpiroPal.CVulkanFilterBase::SetFps( 50.006978908188585607940446650124f );
		m_vplsfVulkanLSpiroDendy.CVulkanFilterBase::SetFps( 50.006978908188585607940446650124f );
		m_vplsfVulkanLSpiroPalM.CVulkanFilterBase::SetFps( 60.032435273083568398202053145976f );
		m_vplsfVulkanLSpiroPalN.CVulkanFilterBase::SetFps( 50.502710495150011279043537108053f );
		m_vncfVulkanEmmirPalFullFilter.SetFps( 50.006978908188585607940446650124f );
		m_vncfVulkanEmmirDendyFullFilter.SetFps( 50.006978908188585607940446650124f );
		for ( auto * pnfbThis : { &m_vnlsfVulkanLSpiroNtsc, &m_vnlsfVulkanLSpiroNtscJ } ) {
			pnfbThis->SetWorkerThreadCount( CThreadPool::DefaultWorkers() );
		}
		for ( auto * pnfbThis : { &m_vplsfVulkanLSpiroPal, &m_vplsfVulkanLSpiroDendy, &m_vplsfVulkanLSpiroPalM, &m_vplsfVulkanLSpiroPalN } ) {
			pnfbThis->SetWorkerThreadCount( CThreadPool::DefaultWorkers() );
		}
#endif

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
		if ( !IsSoftwareFilter( m_oOptions.fFilter ) && !IsVulkanFilter( m_oOptions.fFilter ) ) { m_oOptions.fFilter = CFilterBase::LSN_F_AUTO_LSPIRO; }
		ApplyFilterOptions( LSN_PM_NTSC_M );
	}
	CPortableEmulator::~CPortableEmulator() {
		Stop();
		m_cmCheats.RemoveFromBus();
		if ( m_psbSystem ) {
			m_psbSystem->SetRawStream( nullptr );
			m_psbSystem->SetOutStream( nullptr );
		}
		m_wfRawStream.StopStream();
		m_wfOutStream.StopStream();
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

		LSN_ROM rRom;
		if ( !CSystemBase::LoadRom( vFile, rRom, u16Path ) ) {
			_sError = CPortableStrings::m_pcRomInvalid;
			return false;
		}

		LSN_PPU_METRICS pmRegion = m_oOptions.pmRegion;
		if ( size_t( pmRegion ) >= LSN_PM_CONSOLE_TOTAL ) { pmRegion = rRom.riInfo.pmConsoleRegion; }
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
		const uint32_t ui32RomCrc = rRom.riInfo.ui32Crc;

		m_cmCheats.RemoveFromBus();
		m_cmCheats.SetRunningRom( 0, std::u16string() );
		AttachExportApu( false );		// The system (and its APU) is about to be destroyed; the next frame attaches the new one.
		if ( m_psbSystem ) {
			if ( m_psbSystem->GetDisplayClient() ) {
				m_psbSystem->GetDisplayClient()->SetDisplayHost( nullptr );
			}
			m_psbSystem->CloseRom();
			m_psbSystem.reset();
		}
		m_psbSystem = CreateSystem( pmRegion );
		if ( !m_psbSystem || !m_psbSystem->GetDisplayClient() ) {
			_sError = CPortableStrings::m_pcSystemCreateFailed;
			m_psbSystem.reset();
			return false;
		}
		m_oOptions.vfoThisGameFilters = m_oOptions.vfoGlobalFilters;
		for ( auto & froThis : m_oOptions.vfoThisGameFilters.froRegions ) { froThis.bUseGlobal = true; }
		for ( size_t I = 0; I < LSN_PM_CONSOLE_TOTAL; ++I ) {
			m_oOptions.poThisGamePalette[I] = m_oOptions.poGlobalPalettes[I];
			m_oOptions.poThisGamePalette[I].bUseGlobal = true;
		}
		m_pPerGameVideo.clear();
		if ( !m_pGameSettingsFolder.empty() ) {
			try {
				char szCrc[16];
				std::snprintf( szCrc, sizeof( szCrc ), "%08X ", ui32RomCrc );
				std::u16string u16File = CUtilities::Utf8ToUtf16( reinterpret_cast<const char8_t *>(szCrc) ) +
					std::filesystem::path( m_u16RomName ).stem().u16string() + u".bnvideo";
				m_pPerGameVideo = m_pGameSettingsFolder / std::filesystem::path( u16File );
				CPortableSettings::LoadVideo( m_pPerGameVideo, m_oOptions.poThisGamePalette, m_oOptions.vfoThisGameFilters, nullptr );
			}
			catch ( ... ) { m_pPerGameVideo.clear(); }
		}
		LoadPalette( pmRegion, _pResFolder );

		CDisplayClient * pdcClient = m_psbSystem->GetDisplayClient();
		m_ui32Width = pdcClient->DisplayWidth();
		m_ui32Height = pdcClient->DisplayHeight();
		{
			// As CBeesNes::UpdateCurrentSystem().
			std::lock_guard<std::mutex> lgFilter( m_mFilter );
			std::lock_guard<std::mutex> lgLock( m_mRender );
			ApplyFilterOptions( pmRegion );
			if ( m_ui32FiltersW != m_ui32Width || m_ui32FiltersH != m_ui32Height ) {
				constexpr size_t stBuffers = 3;
				for ( auto * pfbThis : AllFilters() ) {
					pfbThis->Init( stBuffers, uint16_t( m_ui32Width ), uint16_t( m_ui32Height ) );
				}
				m_ui32FiltersW = m_ui32Width;
				m_ui32FiltersH = m_ui32Height;
			}
			if ( IsVulkanFilter( m_oOptions.fFilter ) && !VulkanAvailable() ) { m_oOptions.fFilter = SoftwareEquivalent( m_oOptions.fFilter ); }
			CFilterBase * pfbOldGpu = (m_pfbNextFilter && m_pfbNextFilter->IsGpuFilter()) ? m_pfbNextFilter : nullptr;
#ifdef LSN_VULKAN1
			UpdateGpuPalette();
			m_pfbGpuLast = nullptr;
			m_pui8GpuLastSrc = nullptr;
			m_bGpuResized = true;
#endif
			m_pfbCurFilter = m_pfbFilterTable[m_oOptions.fFilter][pmRegion];
			m_pfbCurFilter->Activate();
			if ( pfbOldGpu && pfbOldGpu != m_pfbCurFilter ) { pfbOldGpu->DeActivate(); }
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
		m_psbSystem->SetInputPoller( &m_pPoller );
		m_psbSystem->SetBusMappedCallback( &CCheatManager::BusMapped, &m_cmCheats );
		m_cmCheats.SetRunningRom( ui32RomCrc, rRom.riInfo.s16RomName );

		if ( !m_psbSystem->LoadRom( rRom ) ) {
			_sError = CPortableStrings::m_pcSystemLoadFailed;
			m_cmCheats.RemoveFromBus();
			m_cmCheats.SetRunningRom( 0, std::u16string() );
			m_psbSystem.reset();
			return false;
		}
		if ( m_psbSystem->GetRom() ) { m_cmCheats.AutoSetCheatFilter( m_psbSystem->GetRom()->riInfo.s16RomName ); }
		{
			std::lock_guard<std::mutex> lgAudio( m_mAudio );
			m_oOptions.aoThisGameAudioOptions = m_oOptions.aoGlobalAudioOptions;
			m_oOptions.aoThisGameAudioOptions.bUseGlobal = true;
			m_pPerGameAudio.clear();
			if ( !m_pGameSettingsFolder.empty() ) {
				try {
					char szCrc[16];
					std::snprintf( szCrc, sizeof( szCrc ), "%08X ", ui32RomCrc );
					std::u16string u16File = CUtilities::Utf8ToUtf16( reinterpret_cast<const char8_t *>(szCrc) ) +
						std::filesystem::path( m_u16RomName ).stem().u16string() + u".bnaudio";
					m_pPerGameAudio = m_pGameSettingsFolder / std::filesystem::path( u16File );
					CPortableSettings::LoadAudio( m_pPerGameAudio, m_oOptions.aoThisGameAudioOptions );
				}
				catch ( ... ) { m_pPerGameAudio.clear(); }
			}
			m_oOptions.dApuHz = m_psbSystem->GetApuHz();
			ApplyAudio();
		}
		m_psbSystem->SetInBackground( m_abInBackground );
		m_psbSystem->ResetState( false );
		if ( m_bPaused ) { m_psbSystem->PauseRom(); }
		{
			std::lock_guard<std::mutex> lgInput( m_mInput );
			m_pmSystem = pmRegion;
			m_oOptions.ioThisGameInputOptions = m_oOptions.ioGlobalInputOptions;
			m_oOptions.ioThisGameInputOptions.bUseGlobal = true;
			m_pPerGameInput.clear();
			if ( !m_pGameSettingsFolder.empty() ) {
				try {
					char szCrc[16];
					std::snprintf( szCrc, sizeof( szCrc ), "%08X ", ui32RomCrc );
					std::u16string u16File = CUtilities::Utf8ToUtf16( reinterpret_cast<const char8_t *>(szCrc) ) +
						std::filesystem::path( m_u16RomName ).stem().u16string() + u".bninput";
					m_pPerGameInput = m_pGameSettingsFolder / std::filesystem::path( u16File );
					CPortableSettings::LoadInput( m_pPerGameInput, m_oOptions.ioThisGameInputOptions );
				}
				catch ( ... ) { m_pPerGameInput.clear(); }
			}
			RebuildPeripherals();
		}
		m_trTemperatureReader.StartThread();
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
	 * Sets the global audio options.  They are applied at once if the emulation thread is not running, otherwise by the thread before its
	 *	next frame.
	 *
	 * \param _aoGlobal The global audio options.
	 */
	void CPortableEmulator::SetAudioOptions( const LSN_AUDIO_OPTIONS &_aoGlobal ) {
		std::lock_guard<std::mutex> lgAudio( m_mAudio );
		m_oOptions.aoGlobalAudioOptions = _aoGlobal;
		if ( m_tThread.joinable() ) { m_abAudioDirty = true; }
		else { ApplyAudio(); }
	}

	/**
	 * Sets the global and per-game audio options and the stream-to-file options and histories.  They are applied at once if the emulation
	 *	thread is not running, otherwise by the thread before its next frame.
	 *
	 * \param _oAudio The options from which to copy the audio settings.
	 */
	void CPortableEmulator::SetAudioOptions( const LSN_OPTIONS &_oAudio ) {
		std::lock_guard<std::mutex> lgAudio( m_mAudio );
		m_oOptions.aoGlobalAudioOptions = _oAudio.aoGlobalAudioOptions;
		m_oOptions.aoThisGameAudioOptions = _oAudio.aoThisGameAudioOptions;
		m_oOptions.stfStreamOptionsRaw = _oAudio.stfStreamOptionsRaw;
		m_oOptions.stfStreamOptionsOutCapture = _oAudio.stfStreamOptionsOutCapture;
		m_oOptions.wsRawAudioPath = _oAudio.wsRawAudioPath;
		m_oOptions.wsOutAudioPath = _oAudio.wsOutAudioPath;
		m_oOptions.vRawStartHistory = _oAudio.vRawStartHistory;
		m_oOptions.vRawEndHistory = _oAudio.vRawEndHistory;
		m_oOptions.vOutStartHistory = _oAudio.vOutStartHistory;
		m_oOptions.vOutEndHistory = _oAudio.vOutEndHistory;
		if ( m_tThread.joinable() ) { m_abAudioDirty = true; }
		else { ApplyAudio(); }
	}

	/**
	 * Saves the per-game audio options of the loaded ROM.
	 *
	 * \return Returns true if a ROM is loaded and its audio options were saved.
	 */
	bool CPortableEmulator::SavePerGameAudio() {
		std::lock_guard<std::mutex> lgAudio( m_mAudio );
		if ( m_pPerGameAudio.empty() ) { return false; }
		return CPortableSettings::SaveAudio( m_pPerGameAudio, m_oOptions.aoThisGameAudioOptions );
	}

	/**
	 * Gets the APU clock rate of the loaded system.
	 *
	 * \return Returns the APU clock rate, in Hz.
	 */
	double CPortableEmulator::ApuHz() {
		std::lock_guard<std::mutex> lgAudio( m_mAudio );
		return m_oOptions.dApuHz;
	}

	/**
	 * Applies the audio options in effect (global or per-game) to the audio output and the loaded system, and starts or stops the audio
	 *	streams to files.
	 */
	void CPortableEmulator::ApplyAudio() {
		LSN_AUDIO_OPTIONS & aoOptions = m_oOptions.aoThisGameAudioOptions.bUseGlobal ? m_oOptions.aoGlobalAudioOptions : m_oOptions.aoThisGameAudioOptions;
		CAudio::SetOutputSettings( aoOptions );
		if ( !m_psbSystem ) { return; }
		m_oOptions.stfStreamOptionsOutCapture.ui32Hz = aoOptions.ui32OutputHz;
		m_oOptions.stfStreamOptionsRaw.ui32Hz = uint32_t( std::ceil( m_psbSystem->GetApuHz() ) );
		m_oOptions.stfStreamOptionsOutCapture.wsMetaPath = m_oOptions.stfStreamOptionsOutCapture.wsPath + L".txt";
		m_oOptions.stfStreamOptionsRaw.wsMetaPath = m_oOptions.stfStreamOptionsRaw.wsPath + L".txt";
		auto pfTmp = m_oOptions.stfStreamOptionsOutCapture.pfMetaFunc;
		m_oOptions.stfStreamOptionsOutCapture.pfMetaFunc = nullptr;
		m_oOptions.stfStreamOptionsOutCapture.pfMetaThreadFunc = nullptr;
		m_psbSystem->SetMetaDataStreamParms( m_oOptions.stfStreamOptionsRaw.pvMetaParm, pfTmp, m_oOptions.stfStreamOptionsRaw.pfMetaFunc, m_oOptions.stfStreamOptionsRaw.pfMetaThreadFunc );
		m_psbSystem->SetAudioOptions( aoOptions );
		m_psbSystem->SetInBackground( m_abInBackground );
		ApplyStream<true>( m_oOptions.stfStreamOptionsRaw );
		ApplyStream<false>( m_oOptions.stfStreamOptionsOutCapture );
		m_psbSystem->SetRawStream( m_oOptions.stfStreamOptionsRaw.bEnabled ? &m_wfRawStream : nullptr );
		m_psbSystem->SetOutStream( m_oOptions.stfStreamOptionsOutCapture.bEnabled ? &m_wfOutStream : nullptr );
	}

	/**
	 * Starts, restarts, or stops a stream of audio to a file to match its options.
	 *
	 * \param _stfoOptions The stream options.
	 */
	template <bool _bIsRaw>
	void CPortableEmulator::ApplyStream( const CWavFile::LSN_STREAM_TO_FILE_OPTIONS &_stfoOptions ) {
		const uint32_t ui32Hz = _bIsRaw ? static_cast<uint32_t>(std::ceil( m_psbSystem->GetApuHz() )) : _stfoOptions.ui32Hz;
		constexpr uint32_t ui32BufferSize = _bIsRaw ? 1024 * 1024 : 10 * 1024;
		try {
			CWavFile * pwfFile = _bIsRaw ? &m_wfRawStream : &m_wfOutStream;
			std::filesystem::path pAbsolutePath = _stfoOptions.wsPath.size() ? std::filesystem::absolute( std::filesystem::path( _stfoOptions.wsPath ) ) : std::filesystem::path();
			if ( pwfFile->GetStreamData().bStreaming ) {
				if ( !_stfoOptions.bEnabled ) {
					pwfFile->StopStream();
					return;
				}
				const uint16_t ui16Bits = _stfoOptions.fFormat == CWavFile::LSN_F_IEEE_FLOAT ? 32 : uint16_t( _stfoOptions.ui32Bits );
				if ( pwfFile->GetStreamData().wsPath != pAbsolutePath.generic_wstring() ||
					pwfFile->GetStreamData().ui16Bits != ui16Bits ||
					pwfFile->GetStreamData().ui16Channels != 1 ||
					pwfFile->GetStreamData().fFormat != _stfoOptions.fFormat ||
					pwfFile->GetStreamData().bDither != _stfoOptions.bDither ) {
					if ( !pwfFile->StreamToFile( _stfoOptions, ui32Hz, ui32BufferSize ) ) {
						pwfFile->StopStream();
						return;
					}
				}
			}
			else if ( _stfoOptions.bEnabled ) {
				if ( !pwfFile->StreamToFile( _stfoOptions, ui32Hz, ui32BufferSize ) ) {
					pwfFile->StopStream();
					return;
				}
			}
		}
		catch ( ... ) {}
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
		m_abEmuThreadDone = false;
		m_tThread = std::thread( &CPortableEmulator::EmuThread, this );
	}

	/**
	 * Stops the emulation thread.
	 */
	void CPortableEmulator::Stop() {
		m_abStop = true;
		if ( m_tThread.joinable() ) {
			if ( m_veExporter.IsActive() ) {
				// While a movie is being recorded, the emulation thread can be waiting for the render thread (still running) to render a frame,
				//	or for FFmpeg.  Let them finish so that no frame is lost, but give up on them if they stop making progress.
				auto aLastProgress = std::chrono::steady_clock::now();
				uint64_t ui64LastDone = m_aui64ExportDoneId;
				while ( !m_abEmuThreadDone ) {
					std::this_thread::sleep_for( std::chrono::milliseconds( 1 ) );
					const auto aNow = std::chrono::steady_clock::now();
					if ( m_aui64ExportDoneId != ui64LastDone ) {
						ui64LastDone = m_aui64ExportDoneId;
						aLastProgress = aNow;
					}
					if ( aNow - aLastProgress > std::chrono::seconds( 10 ) ) {
						SetVideoExportAbort( true );
						break;
					}
				}
			}
			m_tThread.join();
			SetVideoExportAbort( false );
		}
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
	 *	frame, or right away while the game is paused (see ShowFilterChange()).  Thread-safe.
	 *
	 * \param _fFilter The filter to use.
	 */
	void CPortableEmulator::SetFilter( CFilterBase::LSN_FILTERS _fFilter ) {
		if ( !IsSoftwareFilter( _fFilter ) && !(IsVulkanFilter( _fFilter ) && VulkanAvailable()) ) { return; }
		std::lock_guard<std::mutex> lgFilter( m_mFilter );
		std::lock_guard<std::mutex> lgLock( m_mRender );
		m_oOptions.fFilter = _fFilter;
		if ( !m_psbSystem ) { return; }
		CFilterBase * pfbNew = m_pfbFilterTable[_fFilter][Region()];
		if ( !pfbNew ) { return; }
		if ( m_pfbNextFilter != pfbNew ) {
			// As CBeesNes::SetCurFilter() (only the CRT filters do anything in Activate()/DeActivate()).
			if ( pfbNew != m_pfbCurFilter || pfbNew->IsGpuFilter() ) { pfbNew->Activate(); }
			CFilterBase * pfbOld = m_pfbNextFilter;
			m_pfbNextFilter = pfbNew;
			if ( pfbOld && pfbOld->IsGpuFilter() ) {
				pfbOld->DeActivate();
			}
#ifdef LSN_VULKAN1
			m_bGpuResized = true;
#endif
			if ( m_psbSystem->RomIsPaused() ) { ShowFilterChange(); }
		}
		UpdateNoise();
	}

	/**
	 * Determines whether a filter is one of the Vulkan (GPU) filters.
	 *
	 * \param _fFilter The filter to check.
	 * \return Returns true if the filter renders with Vulkan.
	 */
	bool CPortableEmulator::IsVulkanFilter( CFilterBase::LSN_FILTERS _fFilter ) {
#ifdef LSN_VULKAN1
		return _fFilter >= CFilterBase::LSN_F_INDEXED_VULKAN1 && _fFilter <= CFilterBase::LSN_F_DENDY_CRT_FULL_VULKAN1;
#else
		(void)_fFilter;
		return false;
#endif
	}

	/**
	 * Gets the software filter that produces the same image as a Vulkan filter (used when Vulkan is not available).
	 *
	 * \param _fFilter The filter.
	 * \return Returns the software equivalent of a Vulkan filter, or _fFilter itself if it is not a Vulkan filter.
	 */
	CFilterBase::LSN_FILTERS CPortableEmulator::SoftwareEquivalent( CFilterBase::LSN_FILTERS _fFilter ) {
		switch ( _fFilter ) {
#ifdef LSN_VULKAN1
			case CFilterBase::LSN_F_INDEXED_VULKAN1 : { return CFilterBase::LSN_F_INDEXED; }
			case CFilterBase::LSN_F_NTSC_BLARGG_VULKAN1 : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_NTSC_J_BLARGG_VULKAN1 : { return CFilterBase::LSN_F_NTSC_BLARGG; }
			case CFilterBase::LSN_F_NTSC_CRT_FULL_VULKAN1 : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_NTSC_J_CRT_FULL_VULKAN1 : { return CFilterBase::LSN_F_NTSC_CRT_FULL; }
			case CFilterBase::LSN_F_PAL_CRT_FULL_VULKAN1 : { return CFilterBase::LSN_F_PAL_CRT_FULL; }
			case CFilterBase::LSN_F_DENDY_CRT_FULL_VULKAN1 : { return CFilterBase::LSN_F_DENDY_CRT_FULL; }
			case CFilterBase::LSN_F_LSPIRONTSC_VULKAN1 : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIRONTSC_J_VULKAN1 : { return CFilterBase::LSN_F_NTSC_LSPIRO; }
			case CFilterBase::LSN_F_LSPIROPAL_VULKAN1 : { return CFilterBase::LSN_F_PAL_LSPIRO; }
			case CFilterBase::LSN_F_LSPIRODENDY_VULKAN1 : { return CFilterBase::LSN_F_DENDY_LSPIRO; }
			case CFilterBase::LSN_F_LSPIROPALM_VULKAN1 : { return CFilterBase::LSN_F_PALM_LSPIRO; }
			case CFilterBase::LSN_F_LSPIROPALN_VULKAN1 : { return CFilterBase::LSN_F_PALN_LSPIRO; }
			case CFilterBase::LSN_F_AUTO_CRT_FULL_VULKAN1 : { return CFilterBase::LSN_F_AUTO_CRT_FULL; }
			case CFilterBase::LSN_F_LSPIRO_AUTO_VULKAN1 : { return CFilterBase::LSN_F_AUTO_LSPIRO; }
#endif
			default : { return IsSoftwareFilter( _fFilter ) ? _fFilter : CFilterBase::LSN_F_AUTO_LSPIRO; }
		}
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
#endif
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
		(void)_pvLayer;
		(void)_ui32W;
		(void)_ui32H;
		return false;
#endif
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
#ifdef LSN_VULKAN1
		std::lock_guard<std::mutex> lgLock( m_mRender );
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
#else
		(void)_ui32TargetW;
		(void)_ui32TargetH;
		(void)_i32Left;
		(void)_i32Top;
		(void)_ui32W;
		(void)_ui32H;
#endif
	}

	/**
	 * Determines whether the current filter renders with the GPU.
	 *
	 * \return Returns true if the current filter is a GPU filter.
	 */
	bool CPortableEmulator::UsingGpuFilter() const {
		const CFilterBase * pfbFilter = m_pfbFilterTable[m_oOptions.fFilter][Region()];
		return pfbFilter && pfbFilter->IsGpuFilter();
	}

	/**
	 * Gets the number of the last frame finished by the emulator.
	 *
	 * \return Returns the frame number.
	 */
	uint64_t CPortableEmulator::FrameCount() {
		std::lock_guard<std::mutex> lgLock( m_mRender );
		return m_ui64Frame;
	}

	/**
	 * Gets the note the window title adds after the name of the loaded ROM when its mapper is only partly supported or not supported
	 *	(as on Windows).
	 *
	 * \return Returns the localized "Partial Support" or "Bad Support", or nullptr if the mapper is supported or no ROM is loaded.
	 */
	const char * CPortableEmulator::SupportNote() const {
		if ( !m_psbSystem || !m_psbSystem->GetRom() ) { return nullptr; }
		const uint16_t ui16Mapper = m_psbSystem->GetRom()->riInfo.ui16Mapper;
		if ( ui16Mapper == 4 || ui16Mapper == 37 || ui16Mapper == 118 || ui16Mapper == 119 ) { return CPortableStrings::m_pcPartialSupport; }
		if ( !m_psbSystem->GetRom()->riInfo.bMapperSupported ) { return CPortableStrings::m_pcBadSupport; }
		return nullptr;
	}

	/**
	 * Pauses or unpauses emulation.  This works whether or not a ROM is loaded, and the state is remembered, so a ROM loaded while paused
	 *	starts paused (as on Windows).
	 */
	void CPortableEmulator::TogglePause() {
		m_bPaused = !m_bPaused;
		if ( m_psbSystem ) {
			if ( m_bPaused ) {
				m_psbSystem->PauseRom();
			}
			else {
				m_psbSystem->UnpauseRom();
			}
		}
	}

	/**
	 * Determines whether emulation is paused.
	 *
	 * \return Returns true if emulation is paused, whether or not a ROM is loaded.
	 */
	bool CPortableEmulator::IsPaused() const {
		return m_bPaused;
	}

	/**
	 * Resets the loaded ROM (the console's Reset button).
	 */
	void CPortableEmulator::Reset() {
		if ( !IsRomLoaded() ) { return; }
		const bool bRunning = IsRunning();
		Stop();
		m_psbSystem->ResetRom();
		if ( bRunning ) {
			const uint64_t ui64Us = m_aui64RenderUs, ui64Frames = m_aui64RenderFrames;
			Start();
			m_aui64RenderUs += ui64Us;
			m_aui64RenderFrames += ui64Frames;
		}
	}

	/**
	 * Turns the console off and on again (a hard reset), keeping the loaded ROM.
	 */
	void CPortableEmulator::PowerCycle() {
		if ( !IsRomLoaded() ) { return; }
		const bool bRunning = IsRunning();
		Stop();
		m_psbSystem->PowerCycle();
		if ( bRunning ) {
			const uint64_t ui64Us = m_aui64RenderUs, ui64Frames = m_aui64RenderFrames;
			Start();
			m_aui64RenderUs += ui64Us;
			m_aui64RenderFrames += ui64Frames;
		}
	}

	/**
	 * Stops emulation and closes the loaded ROM, saving its battery-backed RAM.
	 */
	void CPortableEmulator::PowerOff() {
		Stop();
		m_trTemperatureReader.StopThread();
		{
			std::lock_guard<std::mutex> lgAudio( m_mAudio );
			if ( m_psbSystem ) {
				m_psbSystem->SetRawStream( nullptr );
				m_psbSystem->SetOutStream( nullptr );
			}
			m_wfRawStream.StopStream();
			m_wfOutStream.StopStream();
		}
		std::lock_guard<std::mutex> lgFilter( m_mFilter );
		std::lock_guard<std::mutex> lgLock( m_mRender );
		m_cmCheats.RemoveFromBus();
		m_cmCheats.SetRunningRom( 0, std::u16string() );
		AttachExportApu( false );		// The system (and its APU) is about to be destroyed; the next frame attaches the new one.
		if ( m_psbSystem ) {
			if ( m_psbSystem->GetDisplayClient() ) {
				m_psbSystem->GetDisplayClient()->SetDisplayHost( nullptr );
			}
			m_psbSystem->CloseRom();
			m_psbSystem.reset();
		}
		m_pui8LastTarget = nullptr;
		m_pui8Filtered = nullptr;
		m_bDirty = false;
		m_bPubNew = false;
		m_vPublished.clear();
#ifdef LSN_VULKAN1
		m_pfbGpuLast = nullptr;
		m_pui8GpuLastSrc = nullptr;
#endif
	}

	/**
	 * Loads the built-in cheats and the custom cheats.
	 *
	 * \param _pCheatsZip The path of Cheats.zip (the built-in cheats).
	 * \param _pWritableFolder The folder that holds the custom cheats and the cache of the built-in cheats.
	 */
	void CPortableEmulator::InitializeCheats( const std::filesystem::path &_pCheatsZip, const std::filesystem::path &_pWritableFolder ) {
		m_cmCheats.SetWritableFolder( _pWritableFolder );
		m_cmCheats.InitializeCheatLibrary( _pCheatsZip, nullptr );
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
		m_cmCheats.KeyPressed( kKey );
	}

	/**
	 * Gets every filter object.
	 *
	 * \return Returns pointers to all of the filters.
	 */
	std::vector<CFilterBase *> CPortableEmulator::AllFilters() {
		return {
			&m_r24fRgb24Filter, &m_nbfLSpiroNtscFilter, &m_nbfLSpiroPalFilter, &m_nbfLSpiroDendyFilter, &m_nbfLSpiroPalMFilter, &m_nbfLSpiroPalNFilter,
			&m_nbfBlarggNtscFilter, &m_ncfEmmirNtscFullFilter, &m_ncfEmmirPalFullFilter, &m_ncfEmmirDendyFullFilter,
#ifdef LSN_VULKAN1
			&m_vpfVulkanPalette, &m_vnbfVulkanBlarggNtscFilter, &m_vnbfVulkanBlarggNtscJFilter, &m_vncfVulkanEmmirNtscFullFilter,
			&m_vncfVulkanEmmirNtscJFullFilter, &m_vncfVulkanEmmirPalFullFilter, &m_vncfVulkanEmmirDendyFullFilter, &m_vnlsfVulkanLSpiroNtsc,
			&m_vnlsfVulkanLSpiroNtscJ, &m_vplsfVulkanLSpiroPal, &m_vplsfVulkanLSpiroDendy, &m_vplsfVulkanLSpiroPalM, &m_vplsfVulkanLSpiroPalN,
#endif
		};
	}

	/**
	 * Informs the host that a frame has been rendered.  Swaps the render targets and switches to the next filter (as
	 *	CBeesNes::Swap()).  Called on the emulation thread.
	 */
	void CPortableEmulator::Swap() {
		if LSN_UNLIKELY( m_veExporter.IsActive() ) {
			// Waits for the previous frame to be rendered and exported (and for FFmpeg if it is behind).
			if ( !VideoExportFrameBoundary() ) { m_abExportNeedsStop = true; }
		}
		std::lock_guard<std::mutex> lgLock( m_mRender );
		CDisplayClient * pdcClient = m_psbSystem ? m_psbSystem->GetDisplayClient() : nullptr;
		if LSN_UNLIKELY( !m_pfbCurFilter || !pdcClient ) { return; }
		if LSN_UNLIKELY( m_bCaptureVideo ) { ++m_aui64ExportSwapId; }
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
#ifdef LSN_VULKAN1
			m_cvRender.wait( ulLock, [this]() { return m_bRenderStop || m_bGpuResized || ((m_bDirty || m_bResized) && m_ui32OutW && m_ui32OutH) || (m_bDirty && m_bCaptureVideo); } );
#else
			// While recording, every frame is filtered (and captured) even if there is nowhere to show it.
			m_cvRender.wait( ulLock, [this]() { return m_bRenderStop || ((m_bDirty || m_bResized) && m_ui32OutW && m_ui32OutH) || (m_bDirty && m_bCaptureVideo); } );
#endif
			if LSN_UNLIKELY( m_bRenderStop ) { break; }
			const bool bFilter = m_bDirty && m_pfbPrevFilter && m_pui8LastTarget;
			CFilterBase * pfbFilter = m_pfbPrevFilter;
			uint8_t * pui8Src = m_pui8LastTarget;
			uint32_t ui32W = m_ui32TargetW, ui32H = m_ui32TargetH, ui32Stride = m_ui32TargetStride;
			uint16_t ui16Bits = m_ui16TargetBits;
			const bool bMirrored = m_bMirrored;
			const uint64_t ui64PpuFrame = m_ui64TargetPpuFrame, ui64StartCycle = m_ui64TargetStartCycle, ui64Frame = m_ui64Frame;
			const uint32_t ui32OutW = m_ui32OutW, ui32OutH = m_ui32OutH;
			const bool bSoftResized = m_bResized;
			const bool bCapture = m_bCaptureVideo && bFilter;
			const uint64_t ui64ExportSwapId = m_aui64ExportSwapId;
			m_bDirty = false;
			m_bResized = false;
			if ( bFilter ) { m_pui8Busy = pui8Src; }
#ifdef LSN_VULKAN1
			const bool bGpuResized = m_bGpuResized;
			m_bGpuResized = false;
			CFilterBase * pfbGpuActive = (m_pfbNextFilter && m_pfbNextFilter->IsGpuFilter()) ? m_pfbNextFilter : nullptr;
			const uint32_t ui32GpuTargetW = m_ui32GpuTargetW, ui32GpuTargetH = m_ui32GpuTargetH;
			const int32_t i32GpuLeft = m_i32GpuLeft, i32GpuTop = m_i32GpuTop;
			const uint32_t ui32GpuW = m_ui32GpuW, ui32GpuH = m_ui32GpuH;
#endif
			ulLock.unlock();

			const auto aStart = std::chrono::steady_clock::now();
			bool bDone = false;
			bool bCounted = false;
			{
				std::lock_guard<std::mutex> lgFilter( m_mFilter );
#ifdef LSN_VULKAN1
				if ( bGpuResized ) {
					m_i32GpuDrawLeft = i32GpuLeft;
					m_i32GpuDrawTop = i32GpuTop;
					m_ui32GpuDrawW = ui32GpuW;
					m_ui32GpuDrawH = ui32GpuH;
					if ( ui32GpuTargetW && ui32GpuTargetH ) {
						const bool bTargetChanged = ui32GpuTargetW != m_ui32GpuAppliedW || ui32GpuTargetH != m_ui32GpuAppliedH;
						if ( bTargetChanged ) {
							CVulkanFilterBase::SetRenderTargetSize( ui32GpuTargetW, ui32GpuTargetH );
							m_ui32GpuAppliedW = ui32GpuTargetW;
							m_ui32GpuAppliedH = ui32GpuTargetH;
						}
						if ( pfbGpuActive && (bTargetChanged || pfbGpuActive != m_pfbGpuLast) ) {
							static_cast<CGpuFilterBase *>(pfbGpuActive)->FrameResize();
						}
					}
				}
				if ( bFilter && pfbFilter->IsGpuFilter() ) {
					if ( RenderGpu( pfbFilter, pui8Src, ui32W, ui32H, ui16Bits, ui32Stride, ui64PpuFrame, ui64StartCycle ) ) {
						m_pfbGpuLast = pfbFilter;
						m_pui8GpuLastSrc = pui8Src;
						m_ui32GpuLastW = ui32W;
						m_ui32GpuLastH = ui32H;
						m_ui32GpuLastStride = ui32Stride;
						m_ui16GpuLastBits = ui16Bits;
						m_ui64GpuLastPpuFrame = ui64PpuFrame;
						m_ui64GpuLastStartCycle = ui64StartCycle;
					}
					bCounted = true;
				}
				else if ( bGpuResized && pfbGpuActive && pfbGpuActive == m_pfbGpuLast && m_pui8GpuLastSrc ) {
					RenderGpu( m_pfbGpuLast, m_pui8GpuLastSrc, m_ui32GpuLastW, m_ui32GpuLastH, m_ui16GpuLastBits, m_ui32GpuLastStride,
						m_ui64GpuLastPpuFrame, m_ui64GpuLastStartCycle );
				}
				else
#endif
				if ( bFilter || bSoftResized ) {
					if ( bFilter ) {
						m_pui8Filtered = pfbFilter->ApplyFilter( pui8Src, ui32W, ui32H, ui16Bits, ui32Stride, ui64PpuFrame, ui64StartCycle );
						m_ui32FilteredW = ui32W;
						m_ui32FilteredH = ui32H;
						m_ui32FilteredStride = ui32Stride;
						m_ui16FilteredBits = ui16Bits;
						m_bFilteredMirrored = bMirrored;
						if ( bCapture && m_pui8Filtered ) {
							// Capture the filtered frame (before it is scaled to the window), as CBeesNes::Render() does.
							m_cbVideoCapture.Copy( m_pui8Filtered, ui32W, ui32H, ui32Stride, LSN_CAPTURE_BUFFER::DibFormat( ui16Bits ), bMirrored, ui64PpuFrame );
						}
					}
					if LSN_LIKELY( m_pui8Filtered && ui32OutW && ui32OutH ) {
						bDone = Scale( ui32OutW, ui32OutH, ui32W, ui32H, ui64PpuFrame, ui64StartCycle );
					}
					bCounted = true;
				}
			}
			if ( bCounted ) {
				m_aui64RenderUs += uint64_t( std::chrono::duration_cast<std::chrono::microseconds>( std::chrono::steady_clock::now() - aStart ).count() );
				++m_aui64RenderFrames;
			}
			if ( bCapture ) { FinishRenderedFrame( ui64ExportSwapId ); }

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
	 * Shows the filter set by SetFilter() right away while the game is paused (as CBeesNes::ShowFilterChange() on Windows), since no
	 *	new frame (Swap()) is coming to switch filters.  If the new filter takes the same PPU output (format and size) as the filter
	 *	that rendered the last frame, the last frame is passed to the new filter and rendered again; otherwise the new filter renders
	 *	black.  The PPU moves to the new filter (as Swap() would).  Call with m_mFilter and m_mRender locked.
	 *
	 * \return Returns true if a frame was queued for rendering.
	 */
	bool CPortableEmulator::ShowFilterChange() {
		CDisplayClient * pdcClient = m_psbSystem ? m_psbSystem->GetDisplayClient() : nullptr;
		CFilterBase * pfbOld = m_pfbPrevFilter;
		CFilterBase * pfbNew = m_pfbNextFilter;
		if ( !pdcClient || !pfbOld || !pfbNew || !m_pfbCurFilter || !m_pui8LastTarget ) { return false; }
		if ( pfbOld == pfbNew && m_pfbCurFilter == pfbNew ) { return false; }
		const size_t sStride = pfbNew->OutputStride();
		const size_t sRows = pfbNew->OutputHeight();
		if ( !sStride || !sRows ) { return false; }

		auto aSameInput = []( CFilterBase * _pfbLeft, CFilterBase * _pfbRight ) {
			return _pfbLeft->InputFormat() == _pfbRight->InputFormat() &&
				_pfbLeft->OutputStride() == _pfbRight->OutputStride() && _pfbLeft->OutputHeight() == _pfbRight->OutputHeight();
		};
		auto aCopy = [sStride, sRows]( uint8_t * _pui8Dst, const uint8_t * _pui8Src, bool _bFlip ) {
			if ( !_pui8Dst || !_pui8Src || _pui8Dst == _pui8Src ) { return; }
			if ( !_bFlip ) {
				std::memcpy( _pui8Dst, _pui8Src, sStride * sRows );
				return;
			}
			for ( size_t Y = 0; Y < sRows; ++Y ) {
				std::memcpy( _pui8Dst + Y * sStride, _pui8Src + (sRows - 1 - Y) * sStride, sStride );
			}
		};
		const bool bSame = aSameInput( pfbOld, pfbNew );
		uint8_t * pui8LastFrame = m_pui8LastTarget;

		if ( m_pfbCurFilter != pfbNew ) {
			CFilterBase * pfbPpuFilter = m_pfbCurFilter;
			m_pfbCurFilter = pfbNew;
			for ( size_t I = 0; I < 3; ++I ) {
				pfbNew->Swap();
				const uint8_t * pui8Next = pfbNew->CurTarget();
				if LSN_LIKELY( pui8Next != m_pui8Busy && pui8Next != pui8LastFrame ) { break; }
			}
			if ( aSameInput( pfbPpuFilter, pfbNew ) ) {
				aCopy( pfbNew->CurTarget(), pfbPpuFilter->CurTarget(), pfbPpuFilter->FlipInput() != pfbNew->FlipInput() );
			}
			else {
				CFilterBase::FillPpuBlack( pfbNew->CurTarget(), pfbNew->OutputWidth(), pfbNew->OutputHeight(), uint32_t( sStride ), pfbNew->InputFormat() );
			}
			pdcClient->SetRenderTarget( pfbNew->CurTarget(), pfbNew->OutputStride(), pfbNew->InputFormat(), pfbNew->FlipInput() );
		}

		uint8_t * pui8Dst = pfbNew->NextTarget();
		if ( bSame ) {
			if ( pui8Dst != pui8LastFrame ) { aCopy( pui8Dst, pui8LastFrame, pfbOld->FlipInput() != pfbNew->FlipInput() ); }
		}
		else {
			CFilterBase::FillPpuBlack( pui8Dst, pfbNew->OutputWidth(), pfbNew->OutputHeight(), uint32_t( sStride ), pfbNew->InputFormat() );
		}

		m_pfbPrevFilter = pfbNew;
		m_pui8LastTarget = pui8Dst;
		m_ui16TargetBits = uint16_t( pfbNew->OutputBits() );
		m_ui32TargetW = pfbNew->OutputWidth();
		m_ui32TargetH = pfbNew->OutputHeight();
		m_ui32TargetStride = uint32_t( sStride );
		m_bMirrored = pfbNew->FlipInput();
		m_bDirty = true;
		m_cvRender.notify_one();
		return true;
	}

	/**
	 * Renders a frame with a GPU filter into the GPU render target.
	 *
	 * \param _pfbFilter The GPU filter.
	 * \param _pui8Src The frame to filter.
	 * \param _ui32W The width of the frame.
	 * \param _ui32H The height of the frame.
	 * \param _ui16Bits The number of bits per pixel of the frame.
	 * \param _ui32Stride The number of bytes between rows of the frame.
	 * \param _ui64PpuFrame The PPU frame number of the frame.
	 * \param _ui64StartCycle The PPU cycle at which the frame started rendering.
	 * \return Returns true if the frame was rendered.
	 */
	bool CPortableEmulator::RenderGpu( CFilterBase * _pfbFilter, uint8_t * _pui8Src, uint32_t _ui32W, uint32_t _ui32H, uint16_t _ui16Bits, uint32_t _ui32Stride,
		uint64_t _ui64PpuFrame, uint64_t _ui64StartCycle ) {
#ifdef LSN_VULKAN1
		if LSN_UNLIKELY( !_pfbFilter || !_pfbFilter->IsGpuFilter() || !_pui8Src || !m_ui32GpuDrawW || !m_ui32GpuDrawH ) { return false; }
		CGpuFilterBase * pgfbThis = static_cast<CGpuFilterBase *>(_pfbFilter);
		uint32_t ui32W = _ui32W, ui32H = _ui32H, ui32Stride = _ui32Stride;
		uint16_t ui16Bits = _ui16Bits;
		// GPU filters capture from the GPU while recording (CBeesNes::Render()).
		pgfbThis->SetCaptureTarget( m_bCaptureVideo ? &m_cbVideoCapture : nullptr, _ui64PpuFrame );
		pgfbThis->ApplyFilter( _pui8Src, ui32W, ui32H, ui16Bits, ui32Stride, _ui64PpuFrame, _ui64StartCycle,
			m_i32GpuDrawLeft, m_i32GpuDrawTop, m_ui32GpuDrawW, m_ui32GpuDrawH );
		if ( pgfbThis->GpuApi() == CFilterBase::LSN_GA_VULKAN ) {
			static_cast<CVulkanFilterBase *>(pgfbThis)->Present();
		}
		return true;
#else
		(void)_pfbFilter;
		(void)_pui8Src;
		(void)_ui32W;
		(void)_ui32H;
		(void)_ui16Bits;
		(void)_ui32Stride;
		(void)_ui64PpuFrame;
		(void)_ui64StartCycle;
		return false;
#endif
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
		uint64_t, uint64_t ) {
		const uint32_t ui32W = m_ui32FilteredW, ui32H = m_ui32FilteredH, ui32Stride = m_ui32FilteredStride;
		const uint16_t ui16Bits = m_ui16FilteredBits;
		const bool bMirrored = m_bFilteredMirrored;
		const uint8_t * pui8Src = m_pui8Filtered;
		const uint32_t ui32OutW = (ui16Bits == 32) ? _ui32FinalW : ui32W;
		const uint32_t ui32OutH = (ui16Bits == 32) ? _ui32FinalH : ui32H;
		try {
			m_vWork.resize( size_t( ui32OutW ) * ui32OutH );
		}
		catch ( ... ) { return false; }
		if LSN_LIKELY( ui16Bits == 32 ) {
			ScaleBiLinear( pui8Src, ui32W, ui32H, ui32Stride, bMirrored, ui32OutW, ui32OutH, m_vWork.data() );
		}
		else {
			CThreadPool::Shared().For( ui32H, 32, [&]( size_t _sStart, size_t _sEnd, size_t ) {
				for ( size_t Y = _sStart; Y < _sEnd; ++Y ) {
					const uint8_t * pui8Row = pui8Src + size_t( bMirrored ? (ui32H - 1 - Y) : Y ) * ui32Stride;
					uint32_t * pui32Dst = m_vWork.data() + Y * ui32W;
					for ( uint32_t X = 0; X < ui32W; ++X ) {
						const uint8_t * pui8Pix = pui8Row + X * 3;
						pui32Dst[X] = 0xFF000000 | (uint32_t( pui8Pix[2] ) << 16) | (uint32_t( pui8Pix[1] ) << 8) | uint32_t( pui8Pix[0] );
					}
				}
			} );
		}
		_ui32W = ui32OutW;
		_ui32H = ui32OutH;
		return true;
	}

	/**
	 * Scales a 32-bit image with bilinear filtering (or copies it if the sizes match), using the shared thread pool.
	 *
	 * \param _pui8Src The source image.
	 * \param _ui32SrcW The width of the source image.
	 * \param _ui32SrcH The height of the source image.
	 * \param _ui32SrcStride The number of bytes between rows of the source image.
	 * \param _bMirrored If true, the source image is stored bottom-up.
	 * \param _ui32DstW The width of the destination image.
	 * \param _ui32DstH The height of the destination image.
	 * \param _pui32Dst The destination image, _ui32DstW by _ui32DstH 32-bit pixels.
	 */
	void CPortableEmulator::ScaleBiLinear( const uint8_t * _pui8Src, uint32_t _ui32SrcW, uint32_t _ui32SrcH, uint32_t _ui32SrcStride, bool _bMirrored,
		uint32_t _ui32DstW, uint32_t _ui32DstH, uint32_t * _pui32Dst ) {
		if LSN_UNLIKELY( _ui32SrcW == _ui32DstW && _ui32SrcH == _ui32DstH ) {
			CThreadPool::Shared().For( _ui32DstH, 64, [&]( size_t _sStart, size_t _sEnd, size_t ) {
				for ( size_t Y = _sStart; Y < _sEnd; ++Y ) {
					std::memcpy( _pui32Dst + Y * _ui32DstW, _pui8Src + size_t( _bMirrored ? (_ui32DstH - 1 - Y) : Y ) * _ui32SrcStride, size_t( _ui32DstW ) * sizeof( uint32_t ) );
				}
			} );
			return;
		}
		if LSN_UNLIKELY( m_vScaleFactorsX.size() != _ui32DstW || m_ui32ScaleSrcW != _ui32SrcW ) {
			m_vScaleFactorsX.resize( _ui32DstW );
			for ( uint32_t X = _ui32DstW; X--; ) {
				m_vScaleFactorsX[X] = CUtilities::SamplingFactor_BiLinear( _ui32SrcW, _ui32DstW, X );
			}
			m_ui32ScaleSrcW = _ui32SrcW;
		}
		if LSN_UNLIKELY( m_vScaleFactorsY.size() != _ui32DstH || m_ui32ScaleSrcH != _ui32SrcH ) {
			m_vScaleFactorsY.resize( _ui32DstH );
			for ( uint32_t Y = _ui32DstH; Y--; ) {
				m_vScaleFactorsY[Y] = CUtilities::SamplingFactor_Scanline_Sharp( _ui32SrcH, _ui32DstH, Y );
			}
			m_ui32ScaleSrcH = _ui32SrcH;
		}
		const size_t sRows = size_t( _ui32DstW ) * (_ui32SrcH + 1);
		if LSN_UNLIKELY( m_vScaleRows.size() != sRows ) {
			m_vScaleRows.assign( sRows, 0 );
		}
		uint32_t * pui32Rows = m_vScaleRows.data();
		const uint32_t * pui32FactorsX = m_vScaleFactorsX.data();
		const uint32_t * pui32FactorsY = m_vScaleFactorsY.data();
		CThreadPool::Shared().For( _ui32SrcH, 8, [&]( size_t _sStart, size_t _sEnd, size_t ) {
			for ( size_t Y = _sStart; Y < _sEnd; ++Y ) {
				CUtilities::LinearInterpolateRow_Int( reinterpret_cast<const uint32_t *>(_pui8Src + Y * _ui32SrcStride), pui32Rows + Y * _ui32DstW,
					pui32FactorsX, _ui32SrcW, _ui32DstW );
			}
		} );
		CThreadPool::Shared().For( _ui32DstH, 32, [&]( size_t _sStart, size_t _sEnd, size_t ) {
			for ( size_t Y = _sStart; Y < _sEnd; ++Y ) {
				const uint32_t ui32Factor = pui32FactorsY[_bMirrored ? (_ui32DstH - 1 - Y) : Y];
				const uint32_t * pui32Row0 = pui32Rows + size_t( ui32Factor >> 8 ) * _ui32DstW;
				CUtilities::LinearInterpCombineRows_Int( pui32Row0, pui32Row0 + _ui32DstW, _pui32Dst + Y * _ui32DstW, _ui32DstW, ui32Factor & 0xFF );
			}
		} );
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
			if LSN_UNLIKELY( m_abAudioDirty ) {
				m_abAudioDirty = false;
				std::lock_guard<std::mutex> lgAudio( m_mAudio );
				ApplyAudio();
			}
			if LSN_UNLIKELY( bInBg != m_abInBackground ) {
				bInBg = m_abInBackground;
				m_psbSystem->SetInBackground( bInBg );
			}
			if LSN_UNLIKELY( m_cmCheats.SyncPending() ) { m_cmCheats.ProcessPendingSync(); }
			m_psbSystem->Tick();
			if LSN_LIKELY( std::chrono::steady_clock::now() - aStart < LSN_SLICE ) {
				std::this_thread::sleep_for( LSN_SLICE );
			}
		}
		m_abEmuThreadDone = true;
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
		if ( !_pResFolder.empty() ) { m_pResFolder = _pResFolder; }
		const LSN_PALETTE_OPTIONS & poOptions = PaletteOptions( _pmRegion );
		if ( LoadPaletteFile( m_npPalette, poOptions, _pmRegion ) ) {
			const CNesPalette::PaletteF64 pBaked = BakePalette( m_npPalette, poOptions.gCrtGamma[_pmRegion], FilterOptions( _pmRegion ).gfoPalette, m_oOptions.hdoHostDisplay.dsDisplay, true );
			if ( pBaked.size() == 512 ) {
				for ( size_t I = 0; I < 512; ++I ) {
					ppPal->uVals[I].sRgb.ui8R = uint8_t( std::round( std::clamp( pBaked[I].x[2], 0.0, 1.0 ) * 255.0 ) );
					ppPal->uVals[I].sRgb.ui8G = uint8_t( std::round( std::clamp( pBaked[I].x[1], 0.0, 1.0 ) * 255.0 ) );
					ppPal->uVals[I].sRgb.ui8B = uint8_t( std::round( std::clamp( pBaked[I].x[0], 0.0, 1.0 ) * 255.0 ) );
				}
				return;
			}
		}
		m_npPalette = CNesPalette();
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
		const LSN_FILTER_REGION_OPTIONS & froNtsc = FilterOptions( pmNtsc );
		const LSN_FILTER_REGION_OPTIONS & froPal = FilterOptions( LSN_PM_PAL );
		const LSN_FILTER_REGION_OPTIONS & froDendy = FilterOptions( LSN_PM_DENDY );
		const LSN_FILTER_REGION_OPTIONS & froPalM = FilterOptions( LSN_PM_PALM );
		const LSN_FILTER_REGION_OPTIONS & froPalN = FilterOptions( LSN_PM_PALN );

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
#ifdef LSN_VULKAN1
		ApplyGpuOptions( _pmActive );
#endif
	}

	/**
	 * Applies the filter, palette, and host display options to the GPU filters.
	 *
	 * \param _pmActive The region of the loaded system.
	 */
	void CPortableEmulator::ApplyGpuOptions( LSN_PPU_METRICS _pmActive ) {
#ifdef LSN_VULKAN1
		const LSN_FILTER_REGION_OPTIONS & froActive = FilterOptions( _pmActive );
		const LSN_FILTER_REGION_OPTIONS & froNtscM = FilterOptions( LSN_PM_NTSC_M );
		const LSN_FILTER_REGION_OPTIONS & froNtscJ = FilterOptions( LSN_PM_NTSC_J );
		const LSN_FILTER_REGION_OPTIONS & froPal = FilterOptions( LSN_PM_PAL );
		const LSN_FILTER_REGION_OPTIONS & froDendy = FilterOptions( LSN_PM_DENDY );
		const LSN_FILTER_REGION_OPTIONS & froPalM = FilterOptions( LSN_PM_PALM );
		const LSN_FILTER_REGION_OPTIONS & froPalN = FilterOptions( LSN_PM_PALN );
		const CColorSpace::LSN_DISPLAY_SETTINGS & dsDisplay = m_oOptions.hdoHostDisplay.dsDisplay;
		CGpuFilterBase::SetVSync( m_oOptions.hdoHostDisplay.bVSync );
		auto aGpu = [&]( CGpuFilterBase &_gfbFilter, const LSN_GPU_FILTER_OPTIONS &_gfoOptions ) {
			_gfbFilter.SetDisplaySettings( dsDisplay );
			_gfbFilter.SetColorSpace( _gfoOptions.cspColorSpace );
			_gfbFilter.SetGamma( _gfoOptions.gGamma );
			_gfbFilter.SetCrt1Parms( _gfoOptions.fCrt1White, _gfoOptions.fCrt1Brightness );
			_gfbFilter.SetPhosphorDecayEnable( _gfoOptions.bPhosphorDecay );
			_gfbFilter.SetPhosphorDecayLevel( _gfoOptions.fPhosphorDecayLevel );
			_gfbFilter.SetPhosphorDecayPeriod( _gfoOptions.fPhosphorDecayPeriod );
			_gfbFilter.SetPhosphorDecayMultipliers( _gfoOptions.fPhosphorRedMultiplier, _gfoOptions.fPhosphorBlueMultiplier );
			_gfbFilter.SetVertSharpness( _gfoOptions.ui32VertSharpness );
			_gfbFilter.SetHorSharpness( _gfoOptions.ui32HorSharpness );
			_gfbFilter.SetDynamicScaling( _gfoOptions.bDynamicScaling );
			_gfbFilter.SetUseHighQualityResampler( _gfoOptions.bHighQualityResampler );
			for ( uint32_t I = 0; I < CGpuFilterBase::LSN_CB_TOTAL; ++I ) {
				_gfbFilter.SetConvolutionFilter( CGpuFilterBase::LSN_CONVOLUTION_BAND( I ), _gfoOptions.ffConvolution[I] );
			}
		};
		aGpu( m_vpfVulkanPalette, froActive.gfoPalette );
		m_vpfVulkanPalette.SetColorSpace( dsDisplay.cspColorSpace );
		m_vpfVulkanPalette.SetGamma( CNesPalette::LSN_G_NONE );
		m_vnbfVulkanBlarggNtscFilter.SetSetup( froNtscM.boBlarggNtsc.ToSetup() );
		aGpu( m_vnbfVulkanBlarggNtscFilter, froNtscM.gfoBlargg );
		m_vnbfVulkanBlarggNtscJFilter.SetSetup( froNtscJ.boBlarggNtsc.ToSetup() );
		aGpu( m_vnbfVulkanBlarggNtscJFilter, froNtscJ.gfoBlargg );
		m_vncfVulkanEmmirNtscFullFilter.SetSettings( froNtscM.lsLmpNtscGpu );
		aGpu( m_vncfVulkanEmmirNtscFullFilter, froNtscM.gfoLmpNtsc );
		m_vncfVulkanEmmirNtscJFullFilter.SetSettings( froNtscJ.lsLmpNtscGpu );
		aGpu( m_vncfVulkanEmmirNtscJFullFilter, froNtscJ.gfoLmpNtsc );
		m_vncfVulkanEmmirPalFullFilter.SetSettings( froPal.lsLmpPalGpu );
		aGpu( m_vncfVulkanEmmirPalFullFilter, froPal.gfoLmpPal );
		m_vncfVulkanEmmirDendyFullFilter.SetSettings( froDendy.lsLmpPalGpu );
		aGpu( m_vncfVulkanEmmirDendyFullFilter, froDendy.gfoLmpPal );
		ApplyLSpiroOptions( static_cast<CLSpiroNtscFilterBase &>(m_vnlsfVulkanLSpiroNtsc), froNtscM.lsoLSpiroGpu, false );
		aGpu( static_cast<CGpuFilterBase &>(m_vnlsfVulkanLSpiroNtsc), froNtscM.gfoLSpiro );
		ApplyLSpiroOptions( static_cast<CLSpiroNtscFilterBase &>(m_vnlsfVulkanLSpiroNtscJ), froNtscJ.lsoLSpiroGpu, false );
		aGpu( static_cast<CGpuFilterBase &>(m_vnlsfVulkanLSpiroNtscJ), froNtscJ.gfoLSpiro );
		ApplyLSpiroOptions( static_cast<CLSpiroPalFilterBase &>(m_vplsfVulkanLSpiroPal), froPal.lsoLSpiroGpu, false );
		aGpu( static_cast<CGpuFilterBase &>(m_vplsfVulkanLSpiroPal), froPal.gfoLSpiro );
		ApplyLSpiroOptions( static_cast<CLSpiroPalFilterBase &>(m_vplsfVulkanLSpiroDendy), froDendy.lsoLSpiroGpu, false );
		aGpu( static_cast<CGpuFilterBase &>(m_vplsfVulkanLSpiroDendy), froDendy.gfoLSpiro );
		ApplyLSpiroOptions( static_cast<CLSpiroPalFilterBase &>(m_vplsfVulkanLSpiroPalM), froPalM.lsoLSpiroGpu, false );
		aGpu( static_cast<CGpuFilterBase &>(m_vplsfVulkanLSpiroPalM), froPalM.gfoLSpiro );
		ApplyLSpiroOptions( static_cast<CLSpiroPalFilterBase &>(m_vplsfVulkanLSpiroPalN), froPalN.lsoLSpiroGpu, false );
		aGpu( static_cast<CGpuFilterBase &>(m_vplsfVulkanLSpiroPalN), froPalN.gfoLSpiro );
#else
		(void)_pmActive;
#endif
	}

	/**
	 * Uploads the current palette, converted for the host display, to the GPU filters.
	 */
	void CPortableEmulator::UpdateGpuPalette() {
#ifdef LSN_VULKAN1
		const LSN_PPU_METRICS pmRegion = Region();
		const CNesPalette::PaletteF64 & pSrc = m_npPalette.Palette();
		std::vector<float> vLut( 512 * 4 );
		if ( pSrc.size() ) {
			const LSN_PALETTE_OPTIONS & poOptions = PaletteOptions( pmRegion );
			const LSN_GPU_FILTER_OPTIONS & gfoPalette = FilterOptions( pmRegion ).gfoPalette;
			const CColorSpace::LSN_DISPLAY_SETTINGS & dsDisplay = m_oOptions.hdoHostDisplay.dsDisplay;
			const CColorSpace::LSN_COLOR_MATRIX cmMatrix = CColorSpace::ConversionMatrix( gfoPalette.cspColorSpace, dsDisplay.cspColorSpace, dsDisplay.waWhiteAdaptation );
			float fLuma[3];
			CColorSpace::LuminanceCoefficients( dsDisplay.cspColorSpace, fLuma );
			m_npPalette.SetCrt1Parms( gfoPalette.fCrt1White, gfoPalette.fCrt1Brightness );
			for ( size_t I = 0; I < 512; ++I ) {
				CNesPalette::Float64_3 fColor = m_npPalette.UpdateEntry( pSrc[I%pSrc.size()], poOptions.gCrtGamma[pmRegion], CNesPalette::LSN_G_NONE );
				CColorSpace::ConvertLinear( cmMatrix, fLuma, dsDisplay.gmGamutMapping, fColor.x );
				vLut[I*4+0] = float( fColor.x[0] );
				vLut[I*4+1] = float( fColor.x[1] );
				vLut[I*4+2] = float( fColor.x[2] );
				vLut[I*4+3] = 1.0f;
			}
		}
		else {
			for ( size_t I = 0; I < 512; ++I ) {
				const uint32_t ui32Color = g_ui32BuiltInPalette[I&0x3F];
				for ( size_t J = 0; J < 3; ++J ) {
					const double dVal = double( (ui32Color >> (J * 8)) & 0xFF ) / 255.0;
					vLut[I*4+J] = float( dVal <= 0.04045 ? dVal / 12.92 : std::pow( (dVal + 0.055) / 1.055, 2.4 ) );
				}
				vLut[I*4+3] = 1.0f;
			}
		}
		m_vpfVulkanPalette.SetLut( vLut.data() );
#endif
	}

	/**
	 * Applies L. Spiro settings to an L. Spiro NTSC filter (as CBeesNes::ApplyLSpiroOptions()).
	 *
	 * \param _lsnfbFilter The filter to which to apply the settings.
	 * \param _lsoOptions The settings to apply.
	 */
	void CPortableEmulator::ApplyLSpiroOptions( CLSpiroNtscFilterBase &_lsnfbFilter, const LSN_LSPIRO_OPTIONS &_lsoOptions, bool _bSoftware ) {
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
		if ( _bSoftware ) {
			_lsnfbFilter.SetPhosphorDecayPeriod( _lsoOptions.fPhosphorDecayPeriod );
			_lsnfbFilter.SetPhosphorDecayLevel( _lsoOptions.fPhosphorDecayLevel );
		}
	}

	/**
	 * Applies L. Spiro settings to an L. Spiro PAL filter (as CBeesNes::ApplyLSpiroOptions()).
	 *
	 * \param _lspfbFilter The filter to which to apply the settings.
	 * \param _lsoOptions The settings to apply.
	 */
	void CPortableEmulator::ApplyLSpiroOptions( CLSpiroPalFilterBase &_lspfbFilter, const LSN_LSPIRO_OPTIONS &_lsoOptions, bool _bSoftware ) {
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
		if ( _bSoftware ) {
			_lspfbFilter.SetPhosphorDecayPeriod( _lsoOptions.fPhosphorDecayPeriod );
			_lspfbFilter.SetPhosphorDecayLevel( _lsoOptions.fPhosphorDecayLevel );
		}
	}

	/**
	 * Fills the signal-noise buffers according to the selected filter (as CBeesNes::UpdateNoise()).  Call with m_mFilter and m_mRender locked.
	 */
	void CPortableEmulator::UpdateNoise() {
		const LSN_PPU_METRICS pmRegion = Region();
		const LSN_PPU_METRICS pmNtsc = (pmRegion == LSN_PM_NTSC_J) ? LSN_PM_NTSC_J : LSN_PM_NTSC_M;
		const CFilterBase * pfbFilter = m_pfbFilterTable[m_oOptions.fFilter][pmRegion];
		struct LSN_FILTER_REGION {
			const CFilterBase *							pfbFilter;
			LSN_PPU_METRICS								pmRegion;
			bool										bGpu;
		};
		const LSN_FILTER_REGION frFilters[] = {
			{ &m_nbfLSpiroNtscFilter, pmNtsc, false },
			{ &m_nbfLSpiroPalFilter, LSN_PM_PAL, false },
			{ &m_nbfLSpiroDendyFilter, LSN_PM_DENDY, false },
			{ &m_nbfLSpiroPalMFilter, LSN_PM_PALM, false },
			{ &m_nbfLSpiroPalNFilter, LSN_PM_PALN, false },
#ifdef LSN_VULKAN1
			{ &m_vnlsfVulkanLSpiroNtsc, LSN_PM_NTSC_M, true },
			{ &m_vnlsfVulkanLSpiroNtscJ, LSN_PM_NTSC_J, true },
			{ &m_vplsfVulkanLSpiroPal, LSN_PM_PAL, true },
			{ &m_vplsfVulkanLSpiroDendy, LSN_PM_DENDY, true },
			{ &m_vplsfVulkanLSpiroPalM, LSN_PM_PALM, true },
			{ &m_vplsfVulkanLSpiroPalN, LSN_PM_PALN, true },
#endif
		};
		const LSN_LSPIRO_OPTIONS * plsoFound = nullptr;
		for ( const auto & frThis : frFilters ) {
			if ( frThis.pfbFilter == pfbFilter ) {
				const auto & froRegion = FilterOptions( frThis.pmRegion );
				plsoFound = frThis.bGpu ? &froRegion.lsoLSpiroGpu : &froRegion.lsoLSpiroCpu;
				break;
			}
		}
		if ( !plsoFound ) { return; }
		const LSN_LSPIRO_OPTIONS & lsoOptions = (*plsoFound);
		switch ( lsoOptions.ntNoiseType ) {
			case LSN_NT_CUSTOM : {
				if ( lsoOptions.fNoiseAmount > 0.0f ) { CUtilities::GenGaussianNoise( lsoOptions.fNoiseAmount ); }
				else { CUtilities::ClearNoise(); }
				break;
			}
			case LSN_NT_PHYSICAL : {
				CUtilities::GenThermalNoise( m_trTemperatureReader.FilteredTemperature() );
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

	/**
	 * Sets the folders in which turbo patterns and per-game settings are stored.
	 *
	 * \param _pTurboFolder The folder holding the turbo patterns.
	 * \param _pGameSettingsFolder The folder holding the per-game input, audio, and video settings.
	 */
	void CPortableEmulator::SetInputFolders( const std::filesystem::path &_pTurboFolder, const std::filesystem::path &_pGameSettingsFolder ) {
		std::lock_guard<std::mutex> lgInput( m_mInput );
		m_pGameSettingsFolder = _pGameSettingsFolder;
		try {
			m_tpTurboPatterns.Load( _pTurboFolder );
		}
		catch ( ... ) {}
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
		RebuildPeripherals();
	}

	/**
	 * Sets the global and per-game input options and applies them to the peripherals.
	 *
	 * \param _ioGlobal The global input options.
	 * \param _ioThisGame The input options of the loaded ROM.
	 */
	void CPortableEmulator::SetInputOptions( const LSN_INPUT_OPTIONS &_ioGlobal, const LSN_INPUT_OPTIONS &_ioThisGame ) {
		std::lock_guard<std::mutex> lgInput( m_mInput );
		m_oOptions.ioGlobalInputOptions = _ioGlobal;
		m_oOptions.ioThisGameInputOptions = _ioThisGame;
		RebuildPeripherals();
	}

	/**
	 * Sets the folder holding the bundled resources (palettes and so on).
	 *
	 * \param _pResFolder The resource folder.
	 */
	void CPortableEmulator::SetResourceFolder( const std::filesystem::path &_pResFolder ) {
		m_pResFolder = _pResFolder;
		try {
			CVideoOptionsFields::SetPaletteFolder( (_pResFolder / "Palettes" / "").wstring() );
		}
		catch ( ... ) {}
	}

	/**
	 * Gets the filter options in effect for a region:  the per-game options, or the global ones if the per-game options use the global
	 *	ones.
	 *
	 * \param _pmRegion The region.
	 * \return Returns the filter options of the region.
	 */
	const LSN_FILTER_REGION_OPTIONS & CPortableEmulator::FilterOptions( LSN_PPU_METRICS _pmRegion ) const {
		if ( size_t( _pmRegion ) >= LSN_PM_CONSOLE_TOTAL ) { _pmRegion = LSN_PM_NTSC_M; }
		const LSN_FILTER_REGION_OPTIONS & froGame = m_oOptions.vfoThisGameFilters.froRegions[_pmRegion];
		if ( !m_pPerGameVideo.empty() && !froGame.bUseGlobal ) { return froGame; }
		return m_oOptions.vfoGlobalFilters.froRegions[_pmRegion];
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
		const LSN_PALETTE_OPTIONS & poGame = m_oOptions.poThisGamePalette[_pmRegion];
		if ( !m_pPerGameVideo.empty() && !poGame.bUseGlobal ) { return poGame; }
		return m_oOptions.poGlobalPalettes[_pmRegion];
	}

	/**
	 * Gets the display aspect ratio of the output frame:  the pixel aspect ratio of the host-display settings in the current region
	 *	(CVideoOptionsFields::FrameAspect()) times the width of the frame divided by its height.
	 *
	 * \return Returns the width-to-height ratio at which to display the frame.
	 */
	double CPortableEmulator::Ratio() const {
		return CVideoOptionsFields::FrameAspect( m_oOptions.hdoHostDisplay, Region(), m_ui32Width, m_ui32Height );
	}

	/**
	 * Applies the video options (palette, filter settings, and host display) and redraws the current frame.
	 */
	void CPortableEmulator::ApplyVideoOptions() {
		std::lock_guard<std::mutex> lgFilter( m_mFilter );
		std::lock_guard<std::mutex> lgLock( m_mRender );
		const LSN_PPU_METRICS pmRegion = Region();
		LoadPalette( pmRegion, m_pResFolder );
		ApplyFilterOptions( pmRegion );
#ifdef LSN_VULKAN1
		UpdateGpuPalette();
		m_bGpuResized = true;
#endif
		UpdateNoise();
		if ( m_pfbPrevFilter && m_pui8LastTarget && !m_pfbPrevFilter->IsGpuFilter() ) { m_bDirty = true; }
		m_cvRender.notify_one();
	}

	/**
	 * Saves the per-game video options of the loaded ROM.
	 *
	 * \return Returns true if a ROM is loaded and its video options were saved.
	 */
	bool CPortableEmulator::SavePerGameVideo() {
		if ( m_pPerGameVideo.empty() ) { return false; }
		return CPortableSettings::SaveVideo( m_pPerGameVideo, m_oOptions.poThisGamePalette, m_oOptions.vfoThisGameFilters, nullptr );
	}

	/**
	 * Loads the palette selected in palette options:  the selected file, then a file with the same name in the resource folder, then the
	 *	default palette of the region.
	 *
	 * \param _npPalette The palette into which to load the file.
	 * \param _poOptions The palette options.
	 * \param _pmRegion The region, which selects the default palette.
	 * \return Returns true if a palette was loaded.
	 */
	bool CPortableEmulator::LoadPaletteFile( CNesPalette &_npPalette, const LSN_PALETTE_OPTIONS &_poOptions, LSN_PPU_METRICS _pmRegion ) const {
		try {
			if ( !_poOptions.wsPath.empty() ) {
				const std::filesystem::path pPath( _poOptions.wsPath );
				if ( _npPalette.LoadFromFile( pPath ) ) { return true; }
				if ( !m_pResFolder.empty() && _npPalette.LoadFromFile( m_pResFolder / "Palettes" / pPath.filename() ) ) { return true; }
			}
			if ( m_pResFolder.empty() ) { return false; }
			const bool bNtsc = _pmRegion == LSN_PM_NTSC_M || _pmRegion == LSN_PM_NTSC_J;
			return _npPalette.LoadFromFile( m_pResFolder / "Palettes" / (bNtsc ? "2C02G_wiki.fpal" : "2C07_wiki.fpal") );
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Converts a palette to 512 colors for the host display:  each entry is decoded with the CRT gamma, converted from the color space of
	 *	the palette to that of the display, and optionally encoded with the gamma curve of the display.
	 *
	 * \param _npPalette The palette.
	 * \param _gCrtGamma The CRT gamma curve with which to decode the palette.
	 * \param _gfoPalette The palette filter options (color space and CRT parameters).
	 * \param _dsDisplay The host display settings.
	 * \param _bEncode If true, the colors are encoded with the gamma curve of the display, otherwise they are left linear.
	 * \return Returns the 512 converted colors, or an empty palette on failure.
	 */
	CNesPalette::PaletteF64 CPortableEmulator::BakePalette( CNesPalette &_npPalette, CNesPalette::LSN_GAMMA _gCrtGamma, const LSN_GPU_FILTER_OPTIONS &_gfoPalette,
		const CColorSpace::LSN_DISPLAY_SETTINGS &_dsDisplay, bool _bEncode ) {
		const CNesPalette::PaletteF64 & pSrc = _npPalette.Palette();
		if ( pSrc.empty() ) { return CNesPalette::PaletteF64(); }
		const CColorSpace::LSN_COLOR_MATRIX cmMatrix = CColorSpace::ConversionMatrix( _gfoPalette.cspColorSpace, _dsDisplay.cspColorSpace, _dsDisplay.waWhiteAdaptation );
		float fLuma[3];
		CColorSpace::LuminanceCoefficients( _dsDisplay.cspColorSpace, fLuma );
		const CNesPalette::LSN_GAMMA gMonitor = CColorSpace::IsMonitorGamma( _dsDisplay.gGamma ) ? _dsDisplay.gGamma : CNesPalette::LSN_G_sRGB;
		_npPalette.SetCrt1Parms( _gfoPalette.fCrt1White, _gfoPalette.fCrt1Brightness );
		CNesPalette::PaletteF64 vRet;
		try {
			vRet.resize( 512 );
			for ( size_t I = 0; I < 512; ++I ) {
				CNesPalette::Float64_3 fColor = _npPalette.UpdateEntry( pSrc[I%pSrc.size()], _gCrtGamma, CNesPalette::LSN_G_NONE );
				CColorSpace::ConvertLinear( cmMatrix, fLuma, _dsDisplay.gmGamutMapping, fColor.x );
				if ( _bEncode ) {
					for ( auto & dThis : fColor.x ) { dThis = std::clamp( dThis, 0.0, 1.0 ); }
					fColor = _npPalette.UpdateEntry( fColor, CNesPalette::LSN_G_NONE, gMonitor );
				}
				vRet[I] = fColor;
			}
		}
		catch ( ... ) { return CNesPalette::PaletteF64(); }
		return vRet;
	}

	/**
	 * Saves the per-game input options of the loaded ROM.
	 *
	 * \return Returns true if a ROM is loaded and its input options were saved.
	 */
	bool CPortableEmulator::SavePerGameInput() {
		std::lock_guard<std::mutex> lgInput( m_mInput );
		if ( m_pPerGameInput.empty() ) { return false; }
		return CPortableSettings::SaveInput( m_pPerGameInput, m_oOptions.ioThisGameInputOptions );
	}

	/**
	 * Creates the peripheral selected for each player and applies the inputs to them.
	 *
	 * \return Returns true if the peripherals were created and configured.
	 */
	bool CPortableEmulator::RebuildPeripherals() {
		const LSN_INPUT_OPTIONS & ioInput = m_oOptions.ioThisGameInputOptions.bUseGlobal ? m_oOptions.ioGlobalInputOptions : m_oOptions.ioThisGameInputOptions;
		try {
			m_vPeripherals.clear();
			m_vPeripherals.resize( std::size( ioInput.ui8Player ) );
			for ( size_t I = 0; I < std::size( ioInput.ui8Player ); ++I ) {
				switch ( ioInput.ui8Player[I] ) {
					case LSN_CT_STANDARD : {
						m_vPeripherals[I] = std::make_unique<CStdController>();
						break;
					}
					default : {}
				}
			}
			return ApplyInputs();
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Applies the turbo patterns and button mappings in effect to the peripherals.
	 *
	 * \return Returns true if every peripheral accepted its configuration.
	 */
	bool CPortableEmulator::ApplyInputs() {
		IPeripheralBase::LSN_INPUT_CONFIGURATION_APPLICATION_RECORD icarRecord;
		bool bSuccess = true;
		LSN_INPUT_OPTIONS & ioInput = m_oOptions.ioThisGameInputOptions.bUseGlobal ? m_oOptions.ioGlobalInputOptions : m_oOptions.ioThisGameInputOptions;
		for ( size_t I = 0; I < m_vPeripherals.size() && I < std::size( ioInput.u16TurboPattern ); ++I ) {
			if ( !m_vPeripherals[I].get() ) { continue; }
			LSN_TURBO_PLAYBACK tpPatterns[IPeripheralBase::LSN_IS_INPUT_SETS][IPeripheralBase::LSN_B_TOTAL];
			for ( size_t A = 0; A < IPeripheralBase::LSN_IS_INPUT_SETS; ++A ) {
				for ( size_t B = 0; B < IPeripheralBase::LSN_B_TOTAL; ++B ) {
					try {
						tpPatterns[A][B] = m_tpTurboPatterns.Playback( ioInput.TurboPattern( I, A, B ) );
					}
					catch ( ... ) { tpPatterns[A][B] = LSN_TURBO_PLAYBACK(); }
				}
			}
			m_vPeripherals[I]->SetTurboPatterns( tpPatterns, ioInput.TurboSpeed() );
		}
		for ( size_t P = 0; P < 2; ++P ) {
			for ( size_t I = 0; I < m_vPeripherals.size() && I < std::size( ioInput.ieButtonMap ); ++I ) {
				if ( m_vPeripherals[I].get() ) {
					if ( !m_vPeripherals[I]->ApplyConfiguration( ioInput.ieButtonMap[I], ioInput.ieTurboButtonMap[I], m_vControllers, icarRecord, P == 0 ) ) {
						bSuccess = false;
					}
				}
			}
		}
		return bSuccess;
	}

	/**
	 * Polls the controllers and latches their buttons (a write to $4016).
	 *
	 * \param _ui8Value The value written to $4016.
	 */
	void CPortableEmulator::PollPort( uint8_t _ui8Value ) {
		std::lock_guard<std::mutex> lgInput( m_mInput );
		if ( m_abInBackground ) {
			// No input without the focus.  The strobe must still reach the controllers, though:  if it were ignored, the game would keep
			//	shifting past the 8th button and read 1 (pressed) for every button.
			Write4016( _ui8Value, false );
			return;
		}
		for ( size_t I = 0; I < m_vControllers.size(); ++I ) {
			m_vControllers[I]->Poll();
		}
		Write4016( _ui8Value );
	}

	/**
	 * Reads a controller port.
	 *
	 * \param _ui16Address The address being read ($4016 or $4017).
	 * \return Returns the value read from the port.
	 */
	uint8_t CPortableEmulator::ReadPort( uint16_t _ui16Address ) {
		std::lock_guard<std::mutex> lgInput( m_mInput );
		return _ui16Address == 0x4016 ? Read4016() : Read4017();
	}

	/**
	 * Handles a write to $4016:  latches the peripherals (or lets them shift) and passes the Famicom expansion bits on.
	 *
	 * \param _ui8Value The value written to $4016.
	 * \param _bPoll If false, the peripherals latch no input (the window does not have the focus).
	 */
	void CPortableEmulator::Write4016( uint8_t _ui8Value, bool _bPoll ) {
		const bool bFamicom = m_pmSystem == LSN_PM_NTSC_J;
		if ( _ui8Value & 1 ) {
			const uint64_t ui64Frame = m_psbSystem ? m_psbSystem->GetPpuFrameCount() : 0;
			for ( auto & upThis : m_vPeripherals ) {
				if ( upThis.get() ) { upThis->SetFrame( ui64Frame ); }
			}
		}
		if LSN_LIKELY( m_vPeripherals.size() > 0 && m_vPeripherals[0].get() ) {
			m_vPeripherals[0]->Write( _ui8Value, _bPoll );
		}
		if ( m_vPeripherals.size() > 1 && m_vPeripherals[1].get() ) {
			m_vPeripherals[1]->SetFamicomController2( bFamicom );
			m_vPeripherals[1]->Write( _ui8Value, _bPoll );
		}
		if ( bFamicom ) {
			for ( size_t I = 2; I < m_vPeripherals.size() && I < 4; ++I ) {
				if ( m_vPeripherals[I].get() ) { m_vPeripherals[I]->Write( _ui8Value, _bPoll ); }
			}
		}
	}

	/**
	 * Reads $4016:  player 1, plus the Famicom microphone bit.
	 *
	 * \return Returns the value read from $4016.
	 */
	uint8_t CPortableEmulator::Read4016() {
		uint8_t ui8Ret = 0;
		if LSN_LIKELY( m_vPeripherals.size() > 0 && m_vPeripherals[0].get() ) {
			ui8Ret = m_vPeripherals[0]->Read();
		}
		if ( m_pmSystem == LSN_PM_NTSC_J ) {
			if ( m_vPeripherals.size() > 1 && m_vPeripherals[1].get() && m_vPeripherals[1]->Microphone() ) { ui8Ret |= 0b00000100; }
			if ( m_vPeripherals.size() > 2 && m_vPeripherals[2].get() ) { ui8Ret |= uint8_t( (m_vPeripherals[2]->Read() & 1) << 1 ); }
		}
		return ui8Ret;
	}

	/**
	 * Reads $4017:  player 2, plus player 4 on the Famicom expansion port.
	 *
	 * \return Returns the value read from $4017.
	 */
	uint8_t CPortableEmulator::Read4017() {
		uint8_t ui8Ret = 0;
		if ( m_vPeripherals.size() > 1 && m_vPeripherals[1].get() ) {
			ui8Ret = m_vPeripherals[1]->Read();
		}
		if ( m_pmSystem == LSN_PM_NTSC_J ) {
			if ( m_vPeripherals.size() > 3 && m_vPeripherals[3].get() ) { ui8Ret |= uint8_t( (m_vPeripherals[3]->Read() & 1) << 1 ); }
		}
		return ui8Ret;
	}

	/**
	 * Gets the default folder for movies:  ~/Movies/BeesNES on macOS and ~/Videos/BeesNES elsewhere.
	 *
	 * \return Returns the default movie folder, including the trailing separator.
	 */
	std::wstring CPortableEmulator::DefaultMoviesFolder() {
		try {
			std::filesystem::path pHome;
			if ( const char * pcHome = std::getenv( "HOME" ) ) { pHome = std::filesystem::path( std::u8string( reinterpret_cast<const char8_t *>(pcHome) ) ); }
			if ( pHome.empty() ) { pHome = std::filesystem::temp_directory_path(); }
#ifdef __APPLE__
			std::filesystem::path pRet = pHome / "Movies" / "BeesNES";
#else
			std::filesystem::path pRet = pHome / "Videos" / "BeesNES";
#endif	// #ifdef __APPLE__
			return pRet.wstring() + L"/";
		}
		catch ( ... ) { return std::wstring(); }
	}

	/**
	 * Gets the frame rate of the current console.
	 *
	 * \return Returns the frame rate of the current console as a fraction.
	 */
	CVideoExporter::LSN_RATE CPortableEmulator::ConsoleFrameRate() const {
		return CVideoExporter::RegionFrameRate( m_pmSystem );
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
		if ( m_veExporter.IsActive() ) { return true; }
		const bool bWasRunning = IsRunning();
		Stop();
		std::wstring wsError;
		const bool bRet = StartVideoExport( wsError );
		m_abExportNeedsStop = false;
		if ( bWasRunning ) { Start(); }
		_sError = CFfmpegProcess::ToUtf8( wsError );
		return bRet;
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
		if ( !m_veExporter.IsActive() ) { return true; }
		const bool bWasRunning = IsRunning();
		Stop();
		std::wstring wsError;
		const bool bRet = StopVideoExport( wsError );
		m_abExportNeedsStop = false;
		if ( bWasRunning ) { Start(); }
		_sError = CFfmpegProcess::ToUtf8( wsError );
		return bRet;
	}

	/**
	 * Starts exporting a movie with the current video-export options.  Must be called while the emulation and render threads are
	 *	stopped.
	 *
	 * \param _wsError Receives an error message on failure.
	 * \return Returns true if exporting started.
	 */
	bool CPortableEmulator::StartVideoExport( std::wstring &_wsError ) {
		_wsError.clear();
		if ( m_veExporter.IsActive() ) { return true; }

		// Copy everything needed while exporting so that the options can change meanwhile.
		const LSN_VIDEO_EXPORT_OPTIONS &veoOptions = m_oOptions.veoVideoExport;
		try {
			m_wsExportFolder = MovieFolder();
		}
		catch ( ... ) {
			_wsError = LSN_LSTR( LSN_OUT_OF_MEMORY );
			return false;
		}
		m_vfExportFormat = veoOptions.vfFormat;
		m_scExportStart = veoOptions.scStart < LSN_VIDEO_EXPORT_OPTIONS::LSN_VSC_TOTAL ? veoOptions.scStart : LSN_VIDEO_EXPORT_OPTIONS::LSN_VSC_NONE;
		m_ecExportEnd = veoOptions.ecEnd < LSN_VIDEO_EXPORT_OPTIONS::LSN_VEC_TOTAL ? veoOptions.ecEnd : LSN_VIDEO_EXPORT_OPTIONS::LSN_VEC_NONE;
		m_ui64ExportStartFrame = veoOptions.ui64StartFrame;
		m_ui64ExportEndFrame = veoOptions.ui64EndFrame;
		m_ui64ExportDurationFrames = 0;
		if ( m_ecExportEnd == LSN_VIDEO_EXPORT_OPTIONS::LSN_VEC_DURATION ) {
			// The length is measured in emulated frames:  changing the output frame rate does not change the length of a movie.
			double dFrames = std::round( veoOptions.dEndSeconds * CVideoExporter::RegionFrameRate( m_pmSystem ).Value() );
			m_ui64ExportDurationFrames = dFrames >= 1.0 ? (dFrames < 1.0e18 ? uint64_t( dFrames ) : uint64_t( 1.0e18 )) : 1;
		}
		m_ui64ExportSubmitted = 0;
		m_abExportVideoStarted = false;
		m_abExportStarted = m_scExportStart == LSN_VIDEO_EXPORT_OPTIONS::LSN_VSC_NONE;
		m_abExportEndReached = false;
		m_abExportNeedsStop = false;

		if ( !m_veExporter.Start( veoOptions, CVideoExporter::RegionFrameRate( m_pmSystem ), AudioOutputHz(),
			ExportMoviePath, this, _wsError ) ) { return false; }
		m_aui64ExportSwapId = 0;
		m_aui64ExportDoneId = 0;
		m_ui32ExportMissedCaptures = 0;
		m_ui64ExportDroppedFrames = 0;
		m_ui64ExportFirstDropped = 0;
		m_abExportAbort = false;
		m_cbVideoCapture.Reset();
		m_bCaptureVideo = true;
		m_ui64ExportLastCapture = m_cbVideoCapture.ui64Captures;
		m_ui64ExportLastPpuFrame = ~0ULL;
		AttachExportApu( true );
		return true;
	}

	/**
	 * Stops exporting a movie and waits for FFmpeg to finish the file.  Must be called while the emulation and render threads are
	 *	stopped.
	 *
	 * \param _wsError Receives an error message on failure (including an earlier failure that ended the export).
	 * \return Returns true if every movie file was finished without error.
	 */
	bool CPortableEmulator::StopVideoExport( std::wstring &_wsError ) {
		_wsError.clear();
		if ( !m_veExporter.IsActive() ) { return true; }
		AttachExportApu( false );
		{
			// GPU captures arrive a frame late; get the last rendered frame before capturing stops.
			std::lock_guard<std::mutex> lgFilter( m_mFilter );
			if ( m_pfbPrevFilter && m_pfbPrevFilter->IsGpuFilter() ) {
				static_cast<CGpuFilterBase *>(m_pfbPrevFilter)->FlushCapture();
				ExportLatestCapture();
			}
		}
		m_bCaptureVideo = false;
		bool bRet = m_veExporter.Stop( _wsError );
		if ( bRet && m_ui64ExportDroppedFrames ) {
			// Should never happen; if it does, say so rather than leave a gap in the movie unnoticed.
			try {
				_wsError = std::format( LSN_LSTR( LSN_VE_FRAMES_DROPPED ), m_ui64ExportDroppedFrames, m_ui64ExportFirstDropped );
			}
			catch ( ... ) {}
		}
		return bRet;
	}

	/**
	 * Called on the emulation thread at the end of each frame (before the frame is swapped) while exporting.  Waits until the previous
	 *	frame has been rendered and captured (so that no frame is ever skipped), then passes the captured frames and audio to FFmpeg.
	 *
	 * \return Returns false if the export has failed or its end condition has been met.
	 */
	bool CPortableEmulator::VideoExportFrameBoundary() {
		if ( !m_veExporter.IsActive() ) { return true; }
		if ( m_veExporter.Failed() ) { return false; }

		// Normally the render thread only shows the newest frame, skipping any that were replaced before it got to them.  While
		//	exporting, each frame must be rendered (and captured) before the next one replaces it, so the emulation waits here instead.
		{
			// A frame that cannot be rendered (such as by a GPU filter with no window to draw into) is given up on after a while (the gap
			//	is reported when the recording stops) rather than freezing the emulator.
			constexpr auto aGiveUp = std::chrono::seconds( 10 );		// Long enough for a new filter to compile its shaders.
			auto aStart = std::chrono::steady_clock::now();
			std::unique_lock<std::mutex> ulLock( m_mExportWait );
			while ( m_aui64ExportDoneId < m_aui64ExportSwapId && !m_abExportAbort ) {
				m_cvExportWait.wait_for( ulLock, std::chrono::milliseconds( 10 ) );
				if ( std::chrono::steady_clock::now() - aStart >= aGiveUp ) { break; }
			}
		}

		// The system (and so the APU) changes when a ROM is loaded.
		if ( m_psbSystem && m_psbSystem->GetApu() != m_pabExportApu ) { AttachExportApu( true ); }

		if ( !m_veExporter.FrameBoundary( CVideoExporter::RegionFrameRate( m_pmSystem ), AudioOutputHz() ) ) {
			// Stop collecting samples; the UI thread reports the error and stops the export.
			AttachExportApu( false );
			return false;
		}

		if ( !m_abExportStarted ) {
			// Waiting for the start frame.  The frame that just ended is the one about to be swapped and rendered.
			CDisplayClient * pdcClient = m_psbSystem ? m_psbSystem->GetDisplayClient() : nullptr;
			if ( pdcClient && pdcClient->FrameCount() >= m_ui64ExportStartFrame ) {
				m_abExportStarted = true;
			}
			else {
				// Its audio is not part of the movie.
				m_veExporter.DiscardStagedAudio();
			}
		}
		if ( m_abExportEndReached ) {
			// The end condition was met:  stop collecting samples; the UI thread stops the export.
			AttachExportApu( false );
			return false;
		}
		return true;
	}

	/**
	 * Called on the render thread after each rendered frame while exporting.  Passes the newly captured frame to the exporter and lets
	 *	the emulation thread continue.
	 *
	 * \param _ui64SwapId The m_aui64ExportSwapId of the frame that was rendered.
	 */
	void CPortableEmulator::FinishRenderedFrame( uint64_t _ui64SwapId ) {
		if ( ExportLatestCapture() ) {
			m_ui32ExportMissedCaptures = 0;
		}
		else if ( m_ui32ExportMissedCaptures < 120 ) {
			if ( ++m_ui32ExportMissedCaptures == 120 ) {
				// Frames are being rendered but not captured.  If nothing at all has been captured since the export started then capturing
				//	does not work with this renderer:  report it (with the renderer's reason, if it gave one) rather than silently make nothing.
				if ( m_ui64ExportLastPpuFrame == ~0ULL ) {
					std::wstring wsError = LSN_LSTR( LSN_VE_NO_CAPTURES );
					if ( m_pfbPrevFilter && m_pfbPrevFilter->IsGpuFilter() ) {
						const std::wstring & wsReason = static_cast<CGpuFilterBase *>(m_pfbPrevFilter)->CaptureError();
						if ( !wsReason.empty() ) { wsError += L"\r\n\r\n" + wsReason; }
					}
					m_veExporter.ReportError( wsError );
				}
			}
		}
		{
			std::lock_guard<std::mutex> lgLock( m_mExportWait );
			if ( _ui64SwapId > m_aui64ExportDoneId ) { m_aui64ExportDoneId = _ui64SwapId; }
		}
		m_cvExportWait.notify_all();
	}

	/**
	 * Gives the most recently captured frame to the exporter if it is new, and keeps track of any PPU frames that were never captured.
	 *
	 * \return Returns true if a new capture was found.
	 */
	bool CPortableEmulator::ExportLatestCapture() {
		if ( m_cbVideoCapture.ui64Captures == m_ui64ExportLastCapture ) { return false; }
		m_ui64ExportLastCapture = m_cbVideoCapture.ui64Captures;
		// GPU captures can arrive a frame late and a re-render of the same frame captures it again; each PPU frame is exported once.
		uint64_t ui64Frame = m_cbVideoCapture.ui64PpuFrame;
		if ( ui64Frame != m_ui64ExportLastPpuFrame && ExportFrameWanted( ui64Frame ) ) {
			// Every frame the PPU makes is exported, so frame numbers must be consecutive (they restart from 0 when a ROM is loaded or reset).
			if ( m_ui64ExportLastPpuFrame != ~0ULL && ui64Frame > m_ui64ExportLastPpuFrame + 1 ) {
				if ( !m_ui64ExportDroppedFrames ) { m_ui64ExportFirstDropped = m_ui64ExportLastPpuFrame + 1; }
				m_ui64ExportDroppedFrames += ui64Frame - m_ui64ExportLastPpuFrame - 1;
			}
			m_ui64ExportLastPpuFrame = ui64Frame;
			m_veExporter.SubmitFrame( m_cbVideoCapture );
			m_abExportVideoStarted = true;
			++m_ui64ExportSubmitted;
			if ( m_ecExportEnd == LSN_VIDEO_EXPORT_OPTIONS::LSN_VEC_DURATION && m_ui64ExportSubmitted >= m_ui64ExportDurationFrames ) {
				m_abExportEndReached = true;
			}
		}
		return true;
	}

	/**
	 * Determines whether a captured frame belongs in the movie according to the start and end conditions.
	 *
	 * \param _ui64Frame The PPU frame that was captured.
	 * \return Returns true if the frame is to be exported.
	 */
	bool CPortableEmulator::ExportFrameWanted( uint64_t _ui64Frame ) {
		if ( m_abExportEndReached ) { return false; }
		if ( !m_abExportVideoStarted ) {
			// The emulation thread decides when the start frame has been reached (it discards the audio until then).  A GPU capture
			//	that arrives a frame late can belong to the frame before the start frame, so the frame number is checked too.
			if ( !m_abExportStarted ) { return false; }
			if ( m_scExportStart == LSN_VIDEO_EXPORT_OPTIONS::LSN_VSC_START_AT_FRAME && _ui64Frame < m_ui64ExportStartFrame ) { return false; }
		}
		if ( m_ecExportEnd == LSN_VIDEO_EXPORT_OPTIONS::LSN_VEC_END_AT_FRAME && _ui64Frame >= m_ui64ExportEndFrame ) {
			m_abExportEndReached = true;
			return false;
		}
		return true;
	}

	/**
	 * Makes the waits in VideoExportFrameBoundary() return immediately (true) or restores normal waiting (false).
	 *
	 * \param _bAbort Whether to abort waits.
	 */
	void CPortableEmulator::SetVideoExportAbort( bool _bAbort ) {
		{
			std::lock_guard<std::mutex> lgLock( m_mExportWait );
			m_abExportAbort = _bAbort;
		}
		m_cvExportWait.notify_all();
		m_veExporter.SetAbortWaits( _bAbort );
	}

	/**
	 * Points the current system's APU's sample output at the exporter (or at nothing).
	 *
	 * \param _bAttach If true, the current APU's samples go to the exporter; if false, no APU's samples do.
	 */
	void CPortableEmulator::AttachExportApu( bool _bAttach ) {
		if ( m_pabExportApu ) {
			m_pabExportApu->SetSampleOutFunc( nullptr, nullptr );
			m_pabExportApu = nullptr;
		}
		if ( _bAttach && m_psbSystem ) {
			m_pabExportApu = m_psbSystem->GetApu();
			if ( m_pabExportApu ) { m_pabExportApu->SetSampleOutFunc( CVideoExporter::AddSample, &m_veExporter ); }
		}
	}

	/**
	 * Gets the current audio output rate:  the sample box's output rate, or the audio device's rate if the sample box has not been
	 *	initialized.
	 *
	 * \return Returns the audio output rate in Hz.
	 */
	uint32_t CPortableEmulator::AudioOutputHz() {
		CApuBase * pabApu = m_psbSystem ? m_psbSystem->GetApu() : nullptr;
		uint32_t ui32Hz = pabApu ? pabApu->SampleBox().OutputHz() : 0;
		if ( !ui32Hz ) { ui32Hz = CAudio::GetOutputFrequency(); }
		return ui32Hz ? ui32Hz : 48000;
	}

	/**
	 * Gets the folder into which movies are exported:  the folder set in the video-export options, or DefaultMoviesFolder().
	 *
	 * \return Returns the movie folder, including the trailing separator.
	 */
	std::wstring CPortableEmulator::MovieFolder() const {
		const std::wstring &wsFolder = m_oOptions.veoVideoExport.wsOutputFolder;
		if ( wsFolder.empty() ) { return DefaultMoviesFolder(); }
		if ( wsFolder.back() == L'/' ) { return wsFolder; }
		return wsFolder + L"/";
	}

	/**
	 * Prepares the path to which to export a new movie (as CBeesNes::PrepareMoviePath()).
	 *
	 * \return Returns the full path of the new movie file or an empty string if the output folder could not be created.
	 */
	std::wstring CPortableEmulator::PrepareMoviePath() const {
		try {
			const LSN_VIDEO_FORMAT_DATA * pvfdData = CVideoFormat::Data( m_vfExportFormat );
			if ( !pvfdData ) { pvfdData = CVideoFormat::Data( LSN_VF_H264 ); }
			if ( !pvfdData ) { return std::wstring(); }

			const std::wstring &wsFolder = m_wsExportFolder;
			if ( wsFolder.empty() ) { return std::wstring(); }
			std::error_code ecErr;
			std::filesystem::create_directories( std::filesystem::path( wsFolder ), ecErr );
			if ( !std::filesystem::is_directory( std::filesystem::path( wsFolder ), ecErr ) ) { return std::wstring(); }

			// BeesNES_DD-MM-YYYY_HH-MM-SS, as on Windows.
			std::time_t tNow = std::time( nullptr );
			std::tm tLocal = {};
			::localtime_r( &tNow, &tLocal );
			wchar_t wszName[64];
			std::swprintf( wszName, std::size( wszName ), L"BeesNES_%02d-%02d-%04d_%02d-%02d-%02d",
				tLocal.tm_mday, tLocal.tm_mon + 1, tLocal.tm_year + 1900,
				tLocal.tm_hour, tLocal.tm_min, tLocal.tm_sec );

			// Two recordings started within the same second get a suffix.
			std::wstring wsBase = wsFolder + wszName;
			std::wstring wsPath = wsBase + (*pvfdData).pwcFileExtension;
			for ( uint32_t I = 2; std::filesystem::exists( std::filesystem::path( wsPath ), ecErr ) && I < 1000; ++I ) {
				wsPath = wsBase + L"_" + std::to_wstring( I ) + (*pvfdData).pwcFileExtension;
			}
			return wsPath;
		}
		catch ( ... ) { return std::wstring(); }
	}

	/**
	 * Generates the path of each new movie file for the exporter.
	 *
	 * \param _pvThis A pointer to this object.
	 * \return Returns the path of a new movie file, or an empty string if the movie folder could not be created.
	 */
	std::wstring CPortableEmulator::ExportMoviePath( void * _pvThis ) {
		return static_cast<CPortableEmulator *>(_pvThis)->PrepareMoviePath();
	}

}	// namespace lsn
