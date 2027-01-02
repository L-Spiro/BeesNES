/**
 * Copyright L. Spiro 2022
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Handles all emulator functionality.
 */

#include "LSNBeesNes.h"
#include "../Cheats/LSNCheatManager.h"
#include "../File/LSNStdFile.h"
#include "../Filters/LSNGpuFilterBase.h"
#include "../MhsX/LSNMhsXExports.h"
#include "../Options/LSNVideoOptionsFields.h"
#include "../Peripherals/LSNStdController.h"
#include "../Utilities/LSNLargeVector.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <cwchar>
#include <filesystem>
#include <format>
#ifndef _WIN32
#include <climits>
#include <unistd.h>
#endif	// #ifndef _WIN32
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif	// #ifdef __APPLE__


namespace lsn {

	/** The raw WAV stream. */
	CWavFile CBeesNes::m_wfRawStream;
	
	/** The output-capture WAV stream. */
	CWavFile CBeesNes::m_wfOutStream;

	/** The folder of the read-only resources, or empty for the executable's folder. */
	std::filesystem::path CBeesNes::m_pResourceFolder;

	/** The writable folder of the configuration, presets, cheats and saves, or empty for the executable's folder. */
	std::filesystem::path CBeesNes::m_pDataFolder;

	/** The folder for temporary caches, or empty for the system's temporary folder. */
	std::filesystem::path CBeesNes::m_pCacheFolder;

	CBeesNes::CBeesNes( CDisplayHost * _pdhDisplayHost, CInputPoller * _pipPoller ) :
		m_dScale( 3.0 ),
		m_dRatio( 4.0 / 3.0 ),
		m_dRatioActual( 4.0 / 3.0 ),
		m_pdhDisplayHost( _pdhDisplayHost ),
		m_pipPoller( _pipPoller ),
		m_ui32RecentLimit( 13 * 4 ),
		m_hmHotkeyManager( 0x1000 ) {
		
#ifndef LSN_USE_WINDOWS
		if ( !m_pDataFolder.empty() ) { m_cmCheatManager.SetWritableFolder( m_pDataFolder / "Cheats" ); }
#endif	// #ifndef LSN_USE_WINDOWS
		m_cmCheatManager.InitializeCheatLibrary( DefaultCheatsFolder() + L"Cheats.zip", &m_hmHotkeyManager );
		try {
			m_tpTurboPatterns.Load( std::filesystem::path( DefaultTurboFolder() ) );
		}
		catch ( ... ) {}

		//CUtilities::GenGaussianNoise( 0.0225f );
		//m_trTemperatureReader.SetBuffer( reinterpret_cast<float *>(CUtilities::m_fNoiseBuffers), std::size( CUtilities::m_fNoiseBuffers ) );
		CAudio::SetOutputSettings( Options().aoGlobalAudioOptions );
		
		//m_pfbFilterTable
		CFilterBase * pfbTmp[CFilterBase::LSN_F_TOTAL][LSN_PM_CONSOLE_TOTAL] = {
			//LSN_PM_NTSC_M							LSN_PM_NTSC_J							LSN_PM_PAL								LSN_PM_DENDY							LSN_PM_PALM								LSN_PM_PALN
			{ &m_r24fRgb24Filter,					&m_r24fRgb24Filter,						&m_r24fRgb24Filter,						&m_r24fRgb24Filter,						&m_r24fRgb24Filter,						&m_r24fRgb24Filter },					// LSN_F_INDEXED
			{ &m_nbfBlarggNtscFilter,				&m_nbfBlarggNtscFilter,					&m_nbfBlarggNtscFilter,					&m_nbfBlarggNtscFilter,					&m_nbfBlarggNtscFilter,					&m_nbfBlarggNtscFilter },				// LSN_F_NTSC_BLARGG
			{ &m_nbfLSpiroNtscFilter,				&m_nbfLSpiroNtscFilter,					&m_nbfLSpiroNtscFilter,					&m_nbfLSpiroNtscFilter,					&m_nbfLSpiroNtscFilter,					&m_nbfLSpiroNtscFilter },				// LSN_F_NTSC_LSPIRO
			{ &m_nbfLSpiroPalFilter,				&m_nbfLSpiroPalFilter,					&m_nbfLSpiroPalFilter,					&m_nbfLSpiroPalFilter,					&m_nbfLSpiroPalFilter,					&m_nbfLSpiroPalFilter },				// LSN_F_PAL_LSPIRO
			{ &m_nbfLSpiroDendyFilter,				&m_nbfLSpiroDendyFilter,				&m_nbfLSpiroDendyFilter,				&m_nbfLSpiroDendyFilter,				&m_nbfLSpiroDendyFilter,				&m_nbfLSpiroDendyFilter },				// LSN_F_DENDY_LSPIRO
			{ &m_nbfLSpiroPalMFilter,				&m_nbfLSpiroPalMFilter,					&m_nbfLSpiroPalMFilter,					&m_nbfLSpiroPalMFilter,					&m_nbfLSpiroPalMFilter,					&m_nbfLSpiroPalMFilter },				// LSN_F_PALM_LSPIRO
			{ &m_nbfLSpiroPalNFilter,				&m_nbfLSpiroPalNFilter,					&m_nbfLSpiroPalNFilter,					&m_nbfLSpiroPalNFilter,					&m_nbfLSpiroPalNFilter,					&m_nbfLSpiroPalNFilter },				// LSN_F_PALN_LSPIRO
			{ &m_ncfEmmirNtscFullFilter,			&m_ncfEmmirNtscFullFilter,				&m_ncfEmmirNtscFullFilter,				&m_ncfEmmirNtscFullFilter,				&m_ncfEmmirNtscFullFilter,				&m_ncfEmmirNtscFullFilter },			// LSN_F_NTSC_CRT_FULL
			{ &m_ncfEmmirPalFullFilter,				&m_ncfEmmirPalFullFilter,				&m_ncfEmmirPalFullFilter,				&m_ncfEmmirPalFullFilter,				&m_ncfEmmirPalFullFilter,				&m_ncfEmmirPalFullFilter },				// LSN_F_PAL_CRT_FULL
			{ &m_ncfEmmirNtscFullFilter,			&m_ncfEmmirNtscFullFilter,				&m_ncfEmmirPalFullFilter,				&m_ncfEmmirDendyFullFilter,				&m_ncfEmmirPalFullFilter,				&m_ncfEmmirPalFullFilter },				// LSN_F_AUTO_CRT_FULL
			{ &m_nbfLSpiroNtscFilter,				&m_nbfLSpiroNtscFilter,					&m_nbfLSpiroPalFilter,					&m_nbfLSpiroDendyFilter,				&m_nbfLSpiroPalMFilter,					&m_nbfLSpiroPalNFilter },				// LSN_F_AUTO_LSPIRO
			{ &m_ncfEmmirDendyFullFilter,			&m_ncfEmmirDendyFullFilter,			&m_ncfEmmirDendyFullFilter,			&m_ncfEmmirDendyFullFilter,			&m_ncfEmmirDendyFullFilter,			&m_ncfEmmirDendyFullFilter },		// LSN_F_DENDY_CRT_FULL
#ifdef LSN_DX9
			{ &m_d9pfDx9Palette,					&m_d9pfDx9Palette,						&m_d9pfDx9Palette,						&m_d9pfDx9Palette,						&m_d9pfDx9Palette,						&m_d9pfDx9Palette },					// LSN_F_INDEXED_DX9
			{ &m_d9nbfDx9BlarggNtscFilter,			&m_d9nbfDx9BlarggNtscFilter,			&m_d9nbfDx9BlarggNtscFilter,			&m_d9nbfDx9BlarggNtscFilter,			&m_d9nbfDx9BlarggNtscFilter,			&m_d9nbfDx9BlarggNtscFilter },			// LSN_F_NTSC_BLARGG_DX9
			{ &m_d9ncfDx9EmmirNtscFullFilter,		&m_d9ncfDx9EmmirNtscFullFilter,			&m_d9ncfDx9EmmirNtscFullFilter,			&m_d9ncfDx9EmmirNtscFullFilter,			&m_d9ncfDx9EmmirNtscFullFilter,			&m_d9ncfDx9EmmirNtscFullFilter },		// LSN_F_NTSC_CRT_FULL_DX9
			{ &m_d9ncfDx9EmmirPalFullFilter,		&m_d9ncfDx9EmmirPalFullFilter,			&m_d9ncfDx9EmmirPalFullFilter,			&m_d9ncfDx9EmmirPalFullFilter,			&m_d9ncfDx9EmmirPalFullFilter,			&m_d9ncfDx9EmmirPalFullFilter },		// LSN_F_PAL_CRT_FULL_DX9

			{ &m_d9nlsfDx9LSpiroNtsc,				&m_d9nlsfDx9LSpiroNtsc,					&m_d9nlsfDx9LSpiroNtsc,					&m_d9nlsfDx9LSpiroNtsc,					&m_d9nlsfDx9LSpiroNtsc,					&m_d9nlsfDx9LSpiroNtsc },				// LSN_F_LSPIRONTSC_DX9

			{ &m_d9plsfDx9LSpiroPal,				&m_d9plsfDx9LSpiroPal,					&m_d9plsfDx9LSpiroPal,					&m_d9plsfDx9LSpiroPal,					&m_d9plsfDx9LSpiroPal,					&m_d9plsfDx9LSpiroPal },				// LSN_F_LSPIROPAL_DX9
			{ &m_d9plsfDx9LSpiroDendy,				&m_d9plsfDx9LSpiroDendy,				&m_d9plsfDx9LSpiroDendy,				&m_d9plsfDx9LSpiroDendy,				&m_d9plsfDx9LSpiroDendy,				&m_d9plsfDx9LSpiroDendy },				// LSN_F_LSPIRODENDY_DX9
			{ &m_d9plsfDx9LSpiroPalM,				&m_d9plsfDx9LSpiroPalM,					&m_d9plsfDx9LSpiroPalM,					&m_d9plsfDx9LSpiroPalM,					&m_d9plsfDx9LSpiroPalM,					&m_d9plsfDx9LSpiroPalM },				// LSN_F_LSPIROPALM_DX9
			{ &m_d9plsfDx9LSpiroPalN,				&m_d9plsfDx9LSpiroPalN,					&m_d9plsfDx9LSpiroPalN,					&m_d9plsfDx9LSpiroPalN,					&m_d9plsfDx9LSpiroPalN,					&m_d9plsfDx9LSpiroPalN },				// LSN_F_LSPIROPALN_DX9
			
			{ &m_d9ncfDx9EmmirNtscFullFilter,		&m_d9ncfDx9EmmirNtscJFullFilter,		&m_d9ncfDx9EmmirPalFullFilter,			&m_d9ncfDx9EmmirDendyFullFilter,			&m_d9ncfDx9EmmirPalFullFilter,			&m_d9ncfDx9EmmirPalFullFilter },		// LSN_F_AUTO_CRT_FULL_DX9
			{ &m_d9nlsfDx9LSpiroNtsc,				&m_d9nlsfDx9LSpiroNtscJ,				&m_d9plsfDx9LSpiroPal,					&m_d9plsfDx9LSpiroDendy,				&m_d9plsfDx9LSpiroPalM,					&m_d9plsfDx9LSpiroPalN },				// LSN_F_LSPIRO_AUTO_DX9

			{ &m_d9nbfDx9BlarggNtscJFilter,			&m_d9nbfDx9BlarggNtscJFilter,			&m_d9nbfDx9BlarggNtscJFilter,			&m_d9nbfDx9BlarggNtscJFilter,			&m_d9nbfDx9BlarggNtscJFilter,			&m_d9nbfDx9BlarggNtscJFilter },			// LSN_F_NTSC_J_BLARGG_DX9
			{ &m_d9ncfDx9EmmirNtscJFullFilter,		&m_d9ncfDx9EmmirNtscJFullFilter,		&m_d9ncfDx9EmmirNtscJFullFilter,		&m_d9ncfDx9EmmirNtscJFullFilter,		&m_d9ncfDx9EmmirNtscJFullFilter,		&m_d9ncfDx9EmmirNtscJFullFilter },		// LSN_F_NTSC_J_CRT_FULL_DX9
			{ &m_d9nlsfDx9LSpiroNtscJ,				&m_d9nlsfDx9LSpiroNtscJ,				&m_d9nlsfDx9LSpiroNtscJ,				&m_d9nlsfDx9LSpiroNtscJ,				&m_d9nlsfDx9LSpiroNtscJ,				&m_d9nlsfDx9LSpiroNtscJ },				// LSN_F_LSPIRONTSC_J_DX9
			{ &m_d9ncfDx9EmmirDendyFullFilter,	&m_d9ncfDx9EmmirDendyFullFilter,	&m_d9ncfDx9EmmirDendyFullFilter,	&m_d9ncfDx9EmmirDendyFullFilter,	&m_d9ncfDx9EmmirDendyFullFilter,	&m_d9ncfDx9EmmirDendyFullFilter },	// LSN_F_DENDY_CRT_FULL_DX9
#endif	// #ifdef LSN_DX9
#ifdef LSN_DX12
			{ &m_d12pfDx12Palette,					&m_d12pfDx12Palette,					&m_d12pfDx12Palette,					&m_d12pfDx12Palette,					&m_d12pfDx12Palette,					&m_d12pfDx12Palette },					// LSN_F_INDEXED_DX12
			{ &m_d12nbfDx12BlarggNtscFilter,		&m_d12nbfDx12BlarggNtscFilter,			&m_d12nbfDx12BlarggNtscFilter,			&m_d12nbfDx12BlarggNtscFilter,			&m_d12nbfDx12BlarggNtscFilter,			&m_d12nbfDx12BlarggNtscFilter },		// LSN_F_NTSC_BLARGG_DX12
			{ &m_d12ncfDx12EmmirNtscFullFilter,		&m_d12ncfDx12EmmirNtscFullFilter,		&m_d12ncfDx12EmmirNtscFullFilter,		&m_d12ncfDx12EmmirNtscFullFilter,		&m_d12ncfDx12EmmirNtscFullFilter,		&m_d12ncfDx12EmmirNtscFullFilter },		// LSN_F_NTSC_CRT_FULL_DX12
			{ &m_d12ncfDx12EmmirPalFullFilter,		&m_d12ncfDx12EmmirPalFullFilter,		&m_d12ncfDx12EmmirPalFullFilter,		&m_d12ncfDx12EmmirPalFullFilter,		&m_d12ncfDx12EmmirPalFullFilter,		&m_d12ncfDx12EmmirPalFullFilter },		// LSN_F_PAL_CRT_FULL_DX12

			{ &m_d12nlsfDx12LSpiroNtsc,				&m_d12nlsfDx12LSpiroNtsc,				&m_d12nlsfDx12LSpiroNtsc,				&m_d12nlsfDx12LSpiroNtsc,				&m_d12nlsfDx12LSpiroNtsc,				&m_d12nlsfDx12LSpiroNtsc },				// LSN_F_LSPIRONTSC_DX12

			{ &m_d12plsfDx12LSpiroPal,				&m_d12plsfDx12LSpiroPal,				&m_d12plsfDx12LSpiroPal,				&m_d12plsfDx12LSpiroPal,				&m_d12plsfDx12LSpiroPal,				&m_d12plsfDx12LSpiroPal },				// LSN_F_LSPIROPAL_DX12
			{ &m_d12plsfDx12LSpiroDendy,			&m_d12plsfDx12LSpiroDendy,				&m_d12plsfDx12LSpiroDendy,				&m_d12plsfDx12LSpiroDendy,				&m_d12plsfDx12LSpiroDendy,				&m_d12plsfDx12LSpiroDendy },			// LSN_F_LSPIRODENDY_DX12
			{ &m_d12plsfDx12LSpiroPalM,				&m_d12plsfDx12LSpiroPalM,				&m_d12plsfDx12LSpiroPalM,				&m_d12plsfDx12LSpiroPalM,				&m_d12plsfDx12LSpiroPalM,				&m_d12plsfDx12LSpiroPalM },				// LSN_F_LSPIROPALM_DX12
			{ &m_d12plsfDx12LSpiroPalN,				&m_d12plsfDx12LSpiroPalN,				&m_d12plsfDx12LSpiroPalN,				&m_d12plsfDx12LSpiroPalN,				&m_d12plsfDx12LSpiroPalN,				&m_d12plsfDx12LSpiroPalN },				// LSN_F_LSPIROPALN_DX12

			{ &m_d12ncfDx12EmmirNtscFullFilter,		&m_d12ncfDx12EmmirNtscJFullFilter,		&m_d12ncfDx12EmmirPalFullFilter,		&m_d12ncfDx12EmmirDendyFullFilter,		&m_d12ncfDx12EmmirPalFullFilter,		&m_d12ncfDx12EmmirPalFullFilter },		// LSN_F_AUTO_CRT_FULL_DX12
			{ &m_d12nlsfDx12LSpiroNtsc,				&m_d12nlsfDx12LSpiroNtscJ,				&m_d12plsfDx12LSpiroPal,				&m_d12plsfDx12LSpiroDendy,				&m_d12plsfDx12LSpiroPalM,				&m_d12plsfDx12LSpiroPalN },				// LSN_F_LSPIRO_AUTO_DX12

			{ &m_d12nbfDx12BlarggNtscJFilter,		&m_d12nbfDx12BlarggNtscJFilter,			&m_d12nbfDx12BlarggNtscJFilter,			&m_d12nbfDx12BlarggNtscJFilter,			&m_d12nbfDx12BlarggNtscJFilter,			&m_d12nbfDx12BlarggNtscJFilter },		// LSN_F_NTSC_J_BLARGG_DX12
			{ &m_d12ncfDx12EmmirNtscJFullFilter,	&m_d12ncfDx12EmmirNtscJFullFilter,		&m_d12ncfDx12EmmirNtscJFullFilter,		&m_d12ncfDx12EmmirNtscJFullFilter,		&m_d12ncfDx12EmmirNtscJFullFilter,		&m_d12ncfDx12EmmirNtscJFullFilter },	// LSN_F_NTSC_J_CRT_FULL_DX12
			{ &m_d12nlsfDx12LSpiroNtscJ,			&m_d12nlsfDx12LSpiroNtscJ,				&m_d12nlsfDx12LSpiroNtscJ,				&m_d12nlsfDx12LSpiroNtscJ,				&m_d12nlsfDx12LSpiroNtscJ,				&m_d12nlsfDx12LSpiroNtscJ },			// LSN_F_LSPIRONTSC_J_DX12
			{ &m_d12ncfDx12EmmirDendyFullFilter,	&m_d12ncfDx12EmmirDendyFullFilter,	&m_d12ncfDx12EmmirDendyFullFilter,	&m_d12ncfDx12EmmirDendyFullFilter,	&m_d12ncfDx12EmmirDendyFullFilter,	&m_d12ncfDx12EmmirDendyFullFilter },	// LSN_F_DENDY_CRT_FULL_DX12
#endif	// #ifdef LSN_DX12
#ifdef LSN_VULKAN1
			{ &m_vpfVulkanPalette,					&m_vpfVulkanPalette,					&m_vpfVulkanPalette,					&m_vpfVulkanPalette,					&m_vpfVulkanPalette,					&m_vpfVulkanPalette },					// LSN_F_INDEXED_VULKAN1
			{ &m_vnbfVulkanBlarggNtscFilter,		&m_vnbfVulkanBlarggNtscFilter,			&m_vnbfVulkanBlarggNtscFilter,			&m_vnbfVulkanBlarggNtscFilter,			&m_vnbfVulkanBlarggNtscFilter,			&m_vnbfVulkanBlarggNtscFilter },		// LSN_F_NTSC_BLARGG_VULKAN1
			{ &m_vncfVulkanEmmirNtscFullFilter,		&m_vncfVulkanEmmirNtscFullFilter,		&m_vncfVulkanEmmirNtscFullFilter,		&m_vncfVulkanEmmirNtscFullFilter,		&m_vncfVulkanEmmirNtscFullFilter,		&m_vncfVulkanEmmirNtscFullFilter },		// LSN_F_NTSC_CRT_FULL_VULKAN1
			{ &m_vncfVulkanEmmirPalFullFilter,		&m_vncfVulkanEmmirPalFullFilter,		&m_vncfVulkanEmmirPalFullFilter,		&m_vncfVulkanEmmirPalFullFilter,		&m_vncfVulkanEmmirPalFullFilter,		&m_vncfVulkanEmmirPalFullFilter },		// LSN_F_PAL_CRT_FULL_VULKAN1

			{ &m_vnlsfVulkanLSpiroNtsc,				&m_vnlsfVulkanLSpiroNtsc,				&m_vnlsfVulkanLSpiroNtsc,				&m_vnlsfVulkanLSpiroNtsc,				&m_vnlsfVulkanLSpiroNtsc,				&m_vnlsfVulkanLSpiroNtsc },				// LSN_F_LSPIRONTSC_VULKAN1

			{ &m_vplsfVulkanLSpiroPal,				&m_vplsfVulkanLSpiroPal,				&m_vplsfVulkanLSpiroPal,				&m_vplsfVulkanLSpiroPal,				&m_vplsfVulkanLSpiroPal,				&m_vplsfVulkanLSpiroPal },				// LSN_F_LSPIROPAL_VULKAN1
			{ &m_vplsfVulkanLSpiroDendy,			&m_vplsfVulkanLSpiroDendy,				&m_vplsfVulkanLSpiroDendy,				&m_vplsfVulkanLSpiroDendy,				&m_vplsfVulkanLSpiroDendy,				&m_vplsfVulkanLSpiroDendy },			// LSN_F_LSPIRODENDY_VULKAN1
			{ &m_vplsfVulkanLSpiroPalM,				&m_vplsfVulkanLSpiroPalM,				&m_vplsfVulkanLSpiroPalM,				&m_vplsfVulkanLSpiroPalM,				&m_vplsfVulkanLSpiroPalM,				&m_vplsfVulkanLSpiroPalM },				// LSN_F_LSPIROPALM_VULKAN1
			{ &m_vplsfVulkanLSpiroPalN,				&m_vplsfVulkanLSpiroPalN,				&m_vplsfVulkanLSpiroPalN,				&m_vplsfVulkanLSpiroPalN,				&m_vplsfVulkanLSpiroPalN,				&m_vplsfVulkanLSpiroPalN },				// LSN_F_LSPIROPALN_VULKAN1

			{ &m_vncfVulkanEmmirNtscFullFilter,		&m_vncfVulkanEmmirNtscJFullFilter,		&m_vncfVulkanEmmirPalFullFilter,		&m_vncfVulkanEmmirDendyFullFilter,		&m_vncfVulkanEmmirPalFullFilter,		&m_vncfVulkanEmmirPalFullFilter },		// LSN_F_AUTO_CRT_FULL_VULKAN1
			{ &m_vnlsfVulkanLSpiroNtsc,				&m_vnlsfVulkanLSpiroNtscJ,				&m_vplsfVulkanLSpiroPal,				&m_vplsfVulkanLSpiroDendy,				&m_vplsfVulkanLSpiroPalM,				&m_vplsfVulkanLSpiroPalN },				// LSN_F_LSPIRO_AUTO_VULKAN1

			{ &m_vnbfVulkanBlarggNtscJFilter,		&m_vnbfVulkanBlarggNtscJFilter,			&m_vnbfVulkanBlarggNtscJFilter,			&m_vnbfVulkanBlarggNtscJFilter,			&m_vnbfVulkanBlarggNtscJFilter,			&m_vnbfVulkanBlarggNtscJFilter },		// LSN_F_NTSC_J_BLARGG_VULKAN1
			{ &m_vncfVulkanEmmirNtscJFullFilter,	&m_vncfVulkanEmmirNtscJFullFilter,		&m_vncfVulkanEmmirNtscJFullFilter,		&m_vncfVulkanEmmirNtscJFullFilter,		&m_vncfVulkanEmmirNtscJFullFilter,		&m_vncfVulkanEmmirNtscJFullFilter },	// LSN_F_NTSC_J_CRT_FULL_VULKAN1
			{ &m_vnlsfVulkanLSpiroNtscJ,			&m_vnlsfVulkanLSpiroNtscJ,				&m_vnlsfVulkanLSpiroNtscJ,				&m_vnlsfVulkanLSpiroNtscJ,				&m_vnlsfVulkanLSpiroNtscJ,				&m_vnlsfVulkanLSpiroNtscJ },			// LSN_F_LSPIRONTSC_J_VULKAN1
			{ &m_vncfVulkanEmmirDendyFullFilter,	&m_vncfVulkanEmmirDendyFullFilter,	&m_vncfVulkanEmmirDendyFullFilter,	&m_vncfVulkanEmmirDendyFullFilter,	&m_vncfVulkanEmmirDendyFullFilter,	&m_vncfVulkanEmmirDendyFullFilter },	// LSN_F_DENDY_CRT_FULL_VULKAN1
#endif	// #ifdef LSN_VULKAN1
		};
		// FPS settings (these come from the hardware, not the user).
#ifdef LSN_DX9
		m_d9nlsfDx9LSpiroNtsc.CDx9FilterBase::SetFps( 60.098813897440515529533511098629f );
		m_d9nlsfDx9LSpiroNtscJ.CDx9FilterBase::SetFps( 60.098813897440515529533511098629f );
		m_d9plsfDx9LSpiroPal.CDx9FilterBase::SetFps( 50.006978908188585607940446650124f );
		m_d9plsfDx9LSpiroDendy.CDx9FilterBase::SetFps( 50.006978908188585607940446650124f );
		m_d9plsfDx9LSpiroPalM.CDx9FilterBase::SetFps( 60.032435273083568398202053145976f );
		m_d9plsfDx9LSpiroPalN.CDx9FilterBase::SetFps( 50.502710495150011279043537108053f );
		m_d9ncfDx9EmmirPalFullFilter.SetFps( 50.006978908188585607940446650124f );
		m_d9ncfDx9EmmirDendyFullFilter.SetFps( 50.006978908188585607940446650124f );
#endif	// #ifdef LSN_DX9
#ifdef LSN_DX12
		m_d12nlsfDx12LSpiroNtsc.CDx12FilterBase::SetFps( 60.098813897440515529533511098629f );
		m_d12nlsfDx12LSpiroNtscJ.CDx12FilterBase::SetFps( 60.098813897440515529533511098629f );
		m_d12plsfDx12LSpiroPal.CDx12FilterBase::SetFps( 50.006978908188585607940446650124f );
		m_d12plsfDx12LSpiroDendy.CDx12FilterBase::SetFps( 50.006978908188585607940446650124f );
		m_d12plsfDx12LSpiroPalM.CDx12FilterBase::SetFps( 60.032435273083568398202053145976f );
		m_d12plsfDx12LSpiroPalN.CDx12FilterBase::SetFps( 50.502710495150011279043537108053f );
		m_d12ncfDx12EmmirPalFullFilter.SetFps( 50.006978908188585607940446650124f );
		m_d12ncfDx12EmmirDendyFullFilter.SetFps( 50.006978908188585607940446650124f );
#endif	// #ifdef LSN_DX12
#ifdef LSN_VULKAN1
		m_vnlsfVulkanLSpiroNtsc.CVulkanFilterBase::SetFps( 60.098813897440515529533511098629f );
		m_vnlsfVulkanLSpiroNtscJ.CVulkanFilterBase::SetFps( 60.098813897440515529533511098629f );
		m_vplsfVulkanLSpiroPal.CVulkanFilterBase::SetFps( 50.006978908188585607940446650124f );
		m_vplsfVulkanLSpiroDendy.CVulkanFilterBase::SetFps( 50.006978908188585607940446650124f );
		m_vplsfVulkanLSpiroPalM.CVulkanFilterBase::SetFps( 60.032435273083568398202053145976f );
		m_vplsfVulkanLSpiroPalN.CVulkanFilterBase::SetFps( 50.502710495150011279043537108053f );
		m_vncfVulkanEmmirPalFullFilter.SetFps( 50.006978908188585607940446650124f );
		m_vncfVulkanEmmirDendyFullFilter.SetFps( 50.006978908188585607940446650124f );
#endif	// #ifdef LSN_VULKAN1
		m_nbfLSpiroNtscFilter.SetFps( 60.098813897440515529533511098629f );
		m_nbfLSpiroPalFilter.SetFps( 50.006978908188585607940446650124f );
		m_nbfLSpiroDendyFilter.SetFps( 50.006978908188585607940446650124f );
		m_nbfLSpiroPalMFilter.SetFps( 60.032435273083568398202053145976f );
		m_nbfLSpiroPalNFilter.SetFps( 50.502710495150011279043537108053f );

		// Everything else the user can adjust comes from the options (LSN_VIDEO_FILTER_OPTIONS), whose defaults are the settings that used to
		//	be hard-coded here.
		ApplyFilterOptions();

		static_assert( sizeof( m_pfbFilterTable ) == sizeof( pfbTmp ) );
		std::memcpy( m_pfbFilterTable, pfbTmp, sizeof( pfbTmp ) );

		m_pppbPostTable[CPostProcessBase::LSN_PP_NONE] = &m_ppbNoPostProcessing;
		m_pppbPostTable[CPostProcessBase::LSN_PP_BLEED] = &m_bppBleedPostProcessing;
		m_pppbPostTable[CPostProcessBase::LSN_PP_BILINEAR] = &m_blppBiLinearPost;
		m_pppbPostTable[CPostProcessBase::LSN_PP_SRGB] = &m_sppLinearTosRGBPost;
		//m_vPostProcesses.push_back( CPostProcessBase::LSN_PP_BLEED );
		m_vPostProcesses.push_back( CPostProcessBase::LSN_PP_BILINEAR );
		//m_vPostProcesses.push_back( CPostProcessBase::LSN_PP_SRGB );


		m_psbSystems[LSN_PM_NTSC_M] = &m_nsNtscSystem;
		m_psbSystems[LSN_PM_NTSC_J] = &m_nsNtscJSystem;
		m_psbSystems[LSN_PM_PAL] = &m_nsPalSystem;
		m_psbSystems[LSN_PM_DENDY] = &m_nsDendySystem;
		m_psbSystems[LSN_PM_PALM] = &m_nsPalMSystem;
		m_psbSystems[LSN_PM_PALN] = &m_nsPalNSystem;
		// Cheats are trampolines on the CPU bus; every remap of the bus removes them, so they are inserted again afterwards.
		for ( auto I = std::size( m_psbSystems ); I--; ) {
			if ( m_psbSystems[I] ) {
				m_psbSystems[I]->SetBusMappedCallback( &CCheatManager::BusMapped, &m_cmCheatManager );
			}
		}

		//CNesPalette								m_npPalettes[LSN_PM_CONSOLE_TOTAL]


		m_psbSystem = m_psbSystems[m_pmSystem];


		const size_t stBuffers = 3;
		m_r24fRgb24Filter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_nbfLSpiroNtscFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_nbfLSpiroPalFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_nbfLSpiroDendyFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_nbfLSpiroPalMFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_nbfLSpiroPalNFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_nbfBlarggNtscFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_ncfEmmirNtscFullFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_ncfEmmirPalFullFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_ncfEmmirDendyFullFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );

#ifdef LSN_DX9
		m_d9pfDx9Palette.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_d9nbfDx9BlarggNtscFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_d9nbfDx9BlarggNtscJFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_d9ncfDx9EmmirNtscFullFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_d9ncfDx9EmmirNtscJFullFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_d9ncfDx9EmmirPalFullFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_d9ncfDx9EmmirDendyFullFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_d9nlsfDx9LSpiroNtsc.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_d9nlsfDx9LSpiroNtscJ.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );

		m_d9plsfDx9LSpiroPal.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_d9plsfDx9LSpiroDendy.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_d9plsfDx9LSpiroPalM.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_d9plsfDx9LSpiroPalN.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
#endif	// #ifdef LSN_DX9

#ifdef LSN_DX12
		m_d12pfDx12Palette.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_d12nbfDx12BlarggNtscFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_d12nbfDx12BlarggNtscJFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_d12ncfDx12EmmirNtscFullFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_d12ncfDx12EmmirNtscJFullFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_d12ncfDx12EmmirPalFullFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_d12ncfDx12EmmirDendyFullFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_d12nlsfDx12LSpiroNtsc.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_d12nlsfDx12LSpiroNtscJ.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );

		m_d12plsfDx12LSpiroPal.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_d12plsfDx12LSpiroDendy.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_d12plsfDx12LSpiroPalM.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_d12plsfDx12LSpiroPalN.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
#endif	// #ifdef LSN_DX12

#ifdef LSN_VULKAN1
		m_vpfVulkanPalette.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_vnbfVulkanBlarggNtscFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_vnbfVulkanBlarggNtscJFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_vncfVulkanEmmirNtscFullFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_vncfVulkanEmmirNtscJFullFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_vncfVulkanEmmirPalFullFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_vncfVulkanEmmirDendyFullFilter.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_vnlsfVulkanLSpiroNtsc.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_vnlsfVulkanLSpiroNtscJ.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );

		m_vplsfVulkanLSpiroPal.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_vplsfVulkanLSpiroDendy.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_vplsfVulkanLSpiroPalM.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
		m_vplsfVulkanLSpiroPalN.Init( stBuffers, uint16_t( RenderTargetWidth() ), uint16_t( RenderTargetHeight() ) );
#endif	// #ifdef LSN_VULKAN1

		// The NTSC-J (Famicom) GPU filters get the color space of a television from their default options
		//	(see LSN_FILTER_REGION_OPTIONS::Defaults()), which ApplyFilterOptions() applied above.

		UpdateCurrentSystem();
	}
	CBeesNes::~CBeesNes() {
		if ( m_tScreenshot.joinable() ) { m_tScreenshot.join(); }
		{
			std::lock_guard<std::mutex> lgLock( m_mSignalExport );
			if ( m_tSignalExport.joinable() ) { m_tSignalExport.join(); }
		}
		m_cmCheatManager.DestroyCheatLibrary();
	}

	// == Functions.
	/**
	 * Sets the folders used in place of the executable's folder (call before creating a CBeesNes).  Front ends whose resources and
	 *	writable data are not next to the executable (an application bundle, an installed program) set them; if a folder is empty,
	 *	the folder of the executable is used.
	 *
	 * When a data folder is given, it is laid out as follows (on macOS it is ~/Library/Application Support/BeesNES/):
	 *	Settings.lsn and GameSettings/ (configuration), Presets/ (turbo patterns and WAV Editor characteristics), Cheats/ (user
	 *	cheats), Save States/, and Saves/ (battery-backed saves).  Files from older layouts (Turbo/, WAVEditor/, battery saves in
	 *	GameSettings/) are moved into place, and the folders are created so that they can be found before anything is saved in them.
	 *
	 * \param _pResources The folder holding the read-only resources (Palettes/ and Cheats/Cheats.zip).
	 * \param _pData The writable folder holding the configuration, presets, cheats and saves.
	 * \param _pCache The folder for temporary caches that can be deleted at any time (the converted game database and the
	 *	disk-backed buffers of the WAV Editor), or empty for the system's temporary folder.
	 */
	void CBeesNes::SetFolders( const std::filesystem::path &_pResources, const std::filesystem::path &_pData, const std::filesystem::path &_pCache ) {
		m_pResourceFolder = _pResources;
		m_pDataFolder = _pData;
		m_pCacheFolder = _pCache;
		LargeVectorCacheFolder() = _pCache;
		MoveLegacyDataFiles();
		if ( !m_pDataFolder.empty() ) {
			try {
				std::error_code ecErr;
				for ( const auto & pThis : { PresetsFolder(), m_pDataFolder / "Cheats", SaveStatesFolder(), SavesFolder() } ) {
					std::filesystem::create_directories( pThis, ecErr );
				}
			}
			catch ( ... ) {}
		}
	}

	/**
	 * Moves files from older layouts of the data folder into the standard folders:  Turbo/ to Presets/Turbo/, WAVEditor/ to
	 *	Presets/WAVEditor/, and battery saves (.bat) in GameSettings/ to Saves/.  The old converted database (nes20db.lsdb), now
	 *	kept in the cache folder, is deleted.  Nothing that already exists at the destination is replaced.
	 */
	void CBeesNes::MoveLegacyDataFiles() {
		if ( m_pDataFolder.empty() ) { return; }
		try {
			std::error_code ecErr;
			auto aMoveFolder = [&]( const std::filesystem::path &_pFrom, const std::filesystem::path &_pTo ) {
				if ( !std::filesystem::is_directory( _pFrom, ecErr ) || std::filesystem::exists( _pTo, ecErr ) ) { return; }
				std::filesystem::create_directories( _pTo.parent_path(), ecErr );
				std::filesystem::rename( _pFrom, _pTo, ecErr );
			};
			aMoveFolder( m_pDataFolder / "Turbo", PresetsFolder() / "Turbo" );
			aMoveFolder( m_pDataFolder / "WAVEditor", PresetsFolder() / "WAVEditor" );

			const std::filesystem::path pGameSettings = m_pDataFolder / "GameSettings";
			if ( std::filesystem::is_directory( pGameSettings, ecErr ) ) {
				for ( const auto & deEntry : std::filesystem::directory_iterator( pGameSettings, ecErr ) ) {
					if ( !deEntry.is_regular_file( ecErr ) || deEntry.path().extension() != ".bat" ) { continue; }
					const std::filesystem::path pTo = SavesFolder() / deEntry.path().filename();
					if ( std::filesystem::exists( pTo, ecErr ) ) { continue; }
					std::filesystem::create_directories( SavesFolder(), ecErr );
					std::filesystem::rename( deEntry.path(), pTo, ecErr );
				}
			}
			if ( !m_pCacheFolder.empty() ) { std::filesystem::remove( m_pDataFolder / "nes20db.lsdb", ecErr ); }
		}
		catch ( ... ) {}
	}

	/**
	 * Loads the settings file.
	 *
	 * \return Returns true if the settings file was loaded.
	 */
	bool CBeesNes::LoadSettings() {
		std::wstring wsPath = m_wsFolder + L"Settings.lsn";
		CStdFile sfFile;
		if ( sfFile.Open( std::filesystem::path( wsPath ) ) ) {
			std::vector<uint8_t> vFile;
			if ( sfFile.LoadToMemory( vFile ) ) {
				sfFile.Close();
				CStream sStream( vFile );
				bool bRet = LoadSettings( sStream );
				ApplyFilterOptions();
				return bRet;
			}
		}
		return false;
	}

	/**
	 * Saves the settings file.
	 *
	 * \return Returns true if the settings file was created.
	 */
	bool CBeesNes::SaveSettings() {
		std::vector<uint8_t> vFile;
		CStream sStream( vFile );
		if ( !SaveSettings( sStream ) ) { return false; }
		std::wstring wsPath = m_wsFolder + L"Settings.lsn";
		CStdFile sfFile;
		if ( !sfFile.Create( std::filesystem::path( wsPath ) ) ) { return false; }
		return sfFile.WriteToFile( vFile );
	}

	/**
	 * Loads the per-game settings from the given path.
	 * 
	 * \param _u16Path The path from which to load per-game settings.
	 * \return Returns true if the file was found and the settings were loaded from it.
	 **/
	bool CBeesNes::LoadPerGameSettings( const std::u16string &_u16Path ) {
		Options().aoThisGameAudioOptions = Options().aoGlobalAudioOptions;
		Options().aoThisGameAudioOptions.bUseGlobal = true;
		Options().ioThisGameInputOptions = Options().ioGlobalInputOptions;
		Options().ioThisGameInputOptions.bUseGlobal = true;

		Options().ioThisGameInputOptions = Options().ioGlobalInputOptions;
		Options().ioThisGameInputOptions.bUseGlobal = true;
		Options().vfoThisGameFilters = Options().vfoGlobalFilters;
		for ( auto & froThis : Options().vfoThisGameFilters.froRegions ) {
			froThis.bUseGlobal = true;
		}
		if ( _u16Path.size() ) {
			CStdFile sfFile;
			if ( sfFile.Open( _u16Path.c_str() ) ) {
				std::vector<uint8_t> vFile;
				if ( sfFile.LoadToMemory( vFile ) ) {
					sfFile.Close();
					CStream sStream( vFile );
					uint32_t ui32Version = 0;
					if ( !sStream.Read( ui32Version ) ) { return false; }
					if ( !LoadAudioSettings( ui32Version, sStream, Options().aoThisGameAudioOptions ) ) { return false; }

					// Per-game files were always version 0 before NTSC-J was added (so version 0 has 5 regions).
					if ( !CVideoSettingsIo::LoadRegionPaletteSettings( ui32Version, sStream, Options().poThisGamePalette, Options().poGlobalPalettes ) ) { return false; }
					
					if ( !LoadInputSettings( ui32Version, sStream, m_oOptions.ioThisGameInputOptions ) ) { return false; }
					if ( ui32Version >= 3 ) {
						if ( !CVideoSettingsIo::LoadVideoFilterSettings( ui32Version, sStream, m_oOptions.vfoThisGameFilters ) ) { return false; }
					}
					return true;
				}
			}
		}
		return false;
	}

	/**
	 * Saves the per-game settings to a given path.
	 * 
	 * \param _u16Path The path to which to save per-game settings.
	 * \return Returns true if the file was created and fully written.
	 **/
	bool CBeesNes::SavePerGameSettings( const std::u16string &_u16Path ) {
		std::vector<uint8_t> vFile;
		CStream sStream( vFile );
		uint32_t ui32Version = LSN_BEESNES_SETTINGS_VERSION;
		if ( !sStream.Write( ui32Version ) ) { return false; }
		if ( !SaveAudioSettings( sStream, Options().aoThisGameAudioOptions ) ) { return false; }

		for ( size_t I = 0; I < std::size( m_oOptions.poThisGamePalette ); ++I ) {
			if ( !CVideoSettingsIo::SavePaletteSettings( sStream, Options().poThisGamePalette[I] ) ) { return false; }
		}

		if ( !SaveInputSettings( sStream, m_oOptions.ioThisGameInputOptions ) ) { return false; }
		if ( !CVideoSettingsIo::SaveVideoFilterSettings( sStream, m_oOptions.vfoThisGameFilters ) ) { return false; }

		CStdFile sfFile;
		if ( !sfFile.Create( _u16Path.c_str() ) ) { return false; }
		return sfFile.WriteToFile( vFile );
	}

	/**
	 * Gets the filter options that apply to a given region:  the per-game options if a game is loaded and its options for that region
	 *	are not set to use the global options, otherwise the global options.
	 *
	 * \param _pmRegion The region whose options are to be returned.
	 * \return Returns the filter options that apply to the given region.
	 */
	const LSN_FILTER_REGION_OPTIONS & CBeesNes::FilterOptions( LSN_PPU_METRICS _pmRegion ) const {
		if ( size_t( _pmRegion ) >= LSN_PM_CONSOLE_TOTAL ) { _pmRegion = LSN_PM_NTSC_M; }
		const LSN_FILTER_REGION_OPTIONS & froGame = m_oOptions.vfoThisGameFilters.froRegions[_pmRegion];
		if ( m_u16PerGameSettings.size() && !froGame.bUseGlobal ) { return froGame; }
		return m_oOptions.vfoGlobalFilters.froRegions[_pmRegion];
	}

	/**
	 * Applies the filter options (see FilterOptions()) and the host-display options to every filter.  A filter object made for one region
	 *	(the L. Spiro filters and the NTSC-J GPU filters) receives the settings of that region.  A filter object shared by several regions
	 *	receives the preset nearest the active region (m_pmSystem; see LSN_FILTER_REGION_OPTIONS).  Some settings reallocate buffers or
	 *	regenerate tables, so this should not be called while a frame is being filtered or rendered.  The palette's color space and CRT1
	 *	parameters and the host-display settings are baked into the palettes, which ApplyPaletteOptions() rebuilds.
	 */
	void CBeesNes::ApplyFilterOptions() {
		const LSN_PPU_METRICS pmActive = size_t( m_pmSystem ) < LSN_PM_CONSOLE_TOTAL ? m_pmSystem : LSN_PM_NTSC_M;
		const LSN_PPU_METRICS pmNtsc = (pmActive == LSN_PM_NTSC_J) ? LSN_PM_NTSC_J : LSN_PM_NTSC_M;
		const LSN_FILTER_REGION_OPTIONS & froActive = FilterOptions( pmActive );
		const LSN_FILTER_REGION_OPTIONS & froNtsc = FilterOptions( pmNtsc );
		const LSN_FILTER_REGION_OPTIONS & froNtscM = FilterOptions( LSN_PM_NTSC_M );
		const LSN_FILTER_REGION_OPTIONS & froNtscJ = FilterOptions( LSN_PM_NTSC_J );
		const LSN_FILTER_REGION_OPTIONS & froPal = FilterOptions( LSN_PM_PAL );
		const LSN_FILTER_REGION_OPTIONS & froDendy = FilterOptions( LSN_PM_DENDY );
		const LSN_FILTER_REGION_OPTIONS & froPalM = FilterOptions( LSN_PM_PALM );
		const LSN_FILTER_REGION_OPTIONS & froPalN = FilterOptions( LSN_PM_PALN );
		const CColorSpace::LSN_DISPLAY_SETTINGS & dsDisplay = m_oOptions.hdoHostDisplay.dsDisplay;
		CGpuFilterBase::SetVSync( m_oOptions.hdoHostDisplay.bVSync );

		// == Software filters.
		m_nbfBlarggNtscFilter.SetSetup( froNtsc.boBlarggNtsc.ToSetup() );
		m_ncfEmmirNtscFullFilter.SetSettings( froNtsc.lsLmpNtscCpu );
		m_ncfEmmirPalFullFilter.SetSettings( froPal.lsLmpPalCpu );
		m_ncfEmmirDendyFullFilter.SetSettings( froDendy.lsLmpPalCpu );
		ApplyLSpiroOptions( m_nbfLSpiroNtscFilter, froNtsc.lsoLSpiroCpu, true );
		ApplyLSpiroOptions( m_nbfLSpiroPalFilter, froPal.lsoLSpiroCpu, true );
		ApplyLSpiroOptions( m_nbfLSpiroDendyFilter, froDendy.lsoLSpiroCpu, true );
		ApplyLSpiroOptions( m_nbfLSpiroPalMFilter, froPalM.lsoLSpiroCpu, true );
		ApplyLSpiroOptions( m_nbfLSpiroPalNFilter, froPalN.lsoLSpiroCpu, true );
		m_nbfLSpiroNtscFilter.SetSoftwarePhosphorDecay( froNtsc.gfoLSpiro.bPhosphorDecay );
		m_nbfLSpiroPalFilter.SetSoftwarePhosphorDecay( froPal.gfoLSpiro.bPhosphorDecay );
		m_nbfLSpiroDendyFilter.SetSoftwarePhosphorDecay( froDendy.gfoLSpiro.bPhosphorDecay );
		m_nbfLSpiroPalMFilter.SetSoftwarePhosphorDecay( froPalM.gfoLSpiro.bPhosphorDecay );
		m_nbfLSpiroPalNFilter.SetSoftwarePhosphorDecay( froPalN.gfoLSpiro.bPhosphorDecay );

		// == GPU filters.  My filters are called through their bases because they inherit two sets of similarly named functions.
		//	The palette has its CRT gamma curve and color space baked in (see BakedPalette()), so the palette filters get the monitor's color
		//	space and no gamma curve, which skips their gamma passes.
#define LSN_APPLY_GPU_FILTERS( PALETTE, BLARGG_NTSC, BLARGG_NTSC_J, LMP_NTSC, LMP_NTSC_J, LMP_PAL, LMP_DENDY, LSPIRO_NTSC, LSPIRO_NTSC_J, LSPIRO_PAL, LSPIRO_DENDY, LSPIRO_PALM, LSPIRO_PALN )		\
		ApplyGpuFilterOptions( PALETTE, froActive.gfoPalette, dsDisplay );																												\
		PALETTE.SetColorSpace( dsDisplay.cspColorSpace );																																\
		PALETTE.SetGamma( CNesPalette::LSN_G_NONE );																																	\
		BLARGG_NTSC.SetSetup( froNtscM.boBlarggNtsc.ToSetup() );																														\
		ApplyGpuFilterOptions( BLARGG_NTSC, froNtscM.gfoBlargg, dsDisplay );																											\
		BLARGG_NTSC_J.SetSetup( froNtscJ.boBlarggNtsc.ToSetup() );																														\
		ApplyGpuFilterOptions( BLARGG_NTSC_J, froNtscJ.gfoBlargg, dsDisplay );																											\
		LMP_NTSC.SetSettings( froNtscM.lsLmpNtscGpu );																																	\
		ApplyGpuFilterOptions( LMP_NTSC, froNtscM.gfoLmpNtsc, dsDisplay );																												\
		LMP_NTSC_J.SetSettings( froNtscJ.lsLmpNtscGpu );																																\
		ApplyGpuFilterOptions( LMP_NTSC_J, froNtscJ.gfoLmpNtsc, dsDisplay );																											\
		LMP_PAL.SetSettings( froPal.lsLmpPalGpu );																																		\
		ApplyGpuFilterOptions( LMP_PAL, froPal.gfoLmpPal, dsDisplay );																													\
		LMP_DENDY.SetSettings( froDendy.lsLmpPalGpu );																																	\
		ApplyGpuFilterOptions( LMP_DENDY, froDendy.gfoLmpPal, dsDisplay );																												\
		ApplyLSpiroOptions( static_cast<CLSpiroNtscFilterBase &>(LSPIRO_NTSC), froNtscM.lsoLSpiroGpu, false );																			\
		ApplyGpuFilterOptions( static_cast<CGpuFilterBase &>(LSPIRO_NTSC), froNtscM.gfoLSpiro, dsDisplay );																				\
		ApplyLSpiroOptions( static_cast<CLSpiroNtscFilterBase &>(LSPIRO_NTSC_J), froNtscJ.lsoLSpiroGpu, false );																		\
		ApplyGpuFilterOptions( static_cast<CGpuFilterBase &>(LSPIRO_NTSC_J), froNtscJ.gfoLSpiro, dsDisplay );																			\
		ApplyLSpiroOptions( static_cast<CLSpiroPalFilterBase &>(LSPIRO_PAL), froPal.lsoLSpiroGpu, false );																				\
		ApplyGpuFilterOptions( static_cast<CGpuFilterBase &>(LSPIRO_PAL), froPal.gfoLSpiro, dsDisplay );																				\
		ApplyLSpiroOptions( static_cast<CLSpiroPalFilterBase &>(LSPIRO_DENDY), froDendy.lsoLSpiroGpu, false );																			\
		ApplyGpuFilterOptions( static_cast<CGpuFilterBase &>(LSPIRO_DENDY), froDendy.gfoLSpiro, dsDisplay );																			\
		ApplyLSpiroOptions( static_cast<CLSpiroPalFilterBase &>(LSPIRO_PALM), froPalM.lsoLSpiroGpu, false );																			\
		ApplyGpuFilterOptions( static_cast<CGpuFilterBase &>(LSPIRO_PALM), froPalM.gfoLSpiro, dsDisplay );																				\
		ApplyLSpiroOptions( static_cast<CLSpiroPalFilterBase &>(LSPIRO_PALN), froPalN.lsoLSpiroGpu, false );																			\
		ApplyGpuFilterOptions( static_cast<CGpuFilterBase &>(LSPIRO_PALN), froPalN.gfoLSpiro, dsDisplay );

#ifdef LSN_DX9
		LSN_APPLY_GPU_FILTERS( m_d9pfDx9Palette, m_d9nbfDx9BlarggNtscFilter, m_d9nbfDx9BlarggNtscJFilter,
			m_d9ncfDx9EmmirNtscFullFilter, m_d9ncfDx9EmmirNtscJFullFilter, m_d9ncfDx9EmmirPalFullFilter, m_d9ncfDx9EmmirDendyFullFilter,
			m_d9nlsfDx9LSpiroNtsc, m_d9nlsfDx9LSpiroNtscJ, m_d9plsfDx9LSpiroPal, m_d9plsfDx9LSpiroDendy, m_d9plsfDx9LSpiroPalM, m_d9plsfDx9LSpiroPalN )
#endif	// #ifdef LSN_DX9
#ifdef LSN_DX12
		LSN_APPLY_GPU_FILTERS( m_d12pfDx12Palette, m_d12nbfDx12BlarggNtscFilter, m_d12nbfDx12BlarggNtscJFilter,
			m_d12ncfDx12EmmirNtscFullFilter, m_d12ncfDx12EmmirNtscJFullFilter, m_d12ncfDx12EmmirPalFullFilter, m_d12ncfDx12EmmirDendyFullFilter,
			m_d12nlsfDx12LSpiroNtsc, m_d12nlsfDx12LSpiroNtscJ, m_d12plsfDx12LSpiroPal, m_d12plsfDx12LSpiroDendy, m_d12plsfDx12LSpiroPalM, m_d12plsfDx12LSpiroPalN )
#endif	// #ifdef LSN_DX12
#ifdef LSN_VULKAN1
		LSN_APPLY_GPU_FILTERS( m_vpfVulkanPalette, m_vnbfVulkanBlarggNtscFilter, m_vnbfVulkanBlarggNtscJFilter,
			m_vncfVulkanEmmirNtscFullFilter, m_vncfVulkanEmmirNtscJFullFilter, m_vncfVulkanEmmirPalFullFilter, m_vncfVulkanEmmirDendyFullFilter,
			m_vnlsfVulkanLSpiroNtsc, m_vnlsfVulkanLSpiroNtscJ, m_vplsfVulkanLSpiroPal, m_vplsfVulkanLSpiroDendy, m_vplsfVulkanLSpiroPalM, m_vplsfVulkanLSpiroPalN )
#endif	// #ifdef LSN_VULKAN1
#undef LSN_APPLY_GPU_FILTERS

		UpdateNoise();
	}

	/**
	 * Gets the L. Spiro settings that apply to a filter object, if it is one of the L. Spiro filters.
	 *
	 * \param _pfbFilter The filter object.
	 * \return Returns the L. Spiro settings of the filter or nullptr if it is not an L. Spiro filter.
	 */
	const LSN_LSPIRO_OPTIONS * CBeesNes::LSpiroOptionsOfFilter( const CFilterBase * _pfbFilter ) const {
		if ( !_pfbFilter ) { return nullptr; }
		const LSN_PPU_METRICS pmActive = size_t( m_pmSystem ) < LSN_PM_CONSOLE_TOTAL ? m_pmSystem : LSN_PM_NTSC_M;
		const LSN_PPU_METRICS pmNtsc = (pmActive == LSN_PM_NTSC_J) ? LSN_PM_NTSC_J : LSN_PM_NTSC_M;
		/** A filter and the region whose settings it uses. */
		struct LSN_FILTER_REGION {
			const CFilterBase *								pfbFilter;									/**< The filter. */
			LSN_PPU_METRICS									pmRegion;									/**< The region whose settings it uses. */
			bool											bGpu;										/**< If true, the GPU settings apply. */
		};
		const LSN_FILTER_REGION frFilters[] = {
			{ &m_nbfLSpiroNtscFilter, pmNtsc, false },
			{ &m_nbfLSpiroPalFilter, LSN_PM_PAL, false },
			{ &m_nbfLSpiroDendyFilter, LSN_PM_DENDY, false },
			{ &m_nbfLSpiroPalMFilter, LSN_PM_PALM, false },
			{ &m_nbfLSpiroPalNFilter, LSN_PM_PALN, false },
#ifdef LSN_DX9
			{ &m_d9nlsfDx9LSpiroNtsc, LSN_PM_NTSC_M, true },
			{ &m_d9nlsfDx9LSpiroNtscJ, LSN_PM_NTSC_J, true },
			{ &m_d9plsfDx9LSpiroPal, LSN_PM_PAL, true },
			{ &m_d9plsfDx9LSpiroDendy, LSN_PM_DENDY, true },
			{ &m_d9plsfDx9LSpiroPalM, LSN_PM_PALM, true },
			{ &m_d9plsfDx9LSpiroPalN, LSN_PM_PALN, true },
#endif	// #ifdef LSN_DX9
#ifdef LSN_DX12
			{ &m_d12nlsfDx12LSpiroNtsc, LSN_PM_NTSC_M, true },
			{ &m_d12nlsfDx12LSpiroNtscJ, LSN_PM_NTSC_J, true },
			{ &m_d12plsfDx12LSpiroPal, LSN_PM_PAL, true },
			{ &m_d12plsfDx12LSpiroDendy, LSN_PM_DENDY, true },
			{ &m_d12plsfDx12LSpiroPalM, LSN_PM_PALM, true },
			{ &m_d12plsfDx12LSpiroPalN, LSN_PM_PALN, true },
#endif	// #ifdef LSN_DX12
#ifdef LSN_VULKAN1
			{ &m_vnlsfVulkanLSpiroNtsc, LSN_PM_NTSC_M, true },
			{ &m_vnlsfVulkanLSpiroNtscJ, LSN_PM_NTSC_J, true },
			{ &m_vplsfVulkanLSpiroPal, LSN_PM_PAL, true },
			{ &m_vplsfVulkanLSpiroDendy, LSN_PM_DENDY, true },
			{ &m_vplsfVulkanLSpiroPalM, LSN_PM_PALM, true },
			{ &m_vplsfVulkanLSpiroPalN, LSN_PM_PALN, true },
#endif	// #ifdef LSN_VULKAN1
		};
		for ( const auto & frThis : frFilters ) {
			if ( frThis.pfbFilter == _pfbFilter ) {
				const LSN_FILTER_REGION_OPTIONS & froOptions = FilterOptions( frThis.pmRegion );
				return frThis.bGpu ? &froOptions.lsoLSpiroGpu : &froOptions.lsoLSpiroCpu;
			}
		}
		return nullptr;
	}

	/**
	 * Fills the signal-noise buffers (shared by all L. Spiro filters) according to the settings of the selected filter.  If the selected
	 *	filter is not an L. Spiro filter, nothing changes.
	 */
	void CBeesNes::UpdateNoise() {
		if ( size_t( m_oOptions.fFilter ) >= CFilterBase::LSN_F_TOTAL ) { return; }
		// Before the first system is created (during construction), the region is the default system's.
		const LSN_PPU_METRICS pmRegion = (m_psbSystem && m_psbSystem->GetDisplayClient()) ? GetCurPpuRegion() : m_pmSystem;
		if ( size_t( pmRegion ) >= LSN_PM_CONSOLE_TOTAL ) { return; }
		const LSN_LSPIRO_OPTIONS * plsoOptions = LSpiroOptionsOfFilter( m_pfbFilterTable[m_oOptions.fFilter][pmRegion] );
		if ( !plsoOptions ) { return; }
		switch ( plsoOptions->ntNoiseType ) {
			case LSN_NT_CUSTOM : {
				if ( plsoOptions->fNoiseAmount > 0.0f ) { CUtilities::GenGaussianNoise( plsoOptions->fNoiseAmount ); }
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
	 * Applies the settings shared by all GPU filters (and the host-display settings) to a GPU filter.
	 *
	 * \param _gfbFilter The filter to which to apply the settings.
	 * \param _gfoOptions The settings to apply.
	 * \param _dsDisplay The settings of the host display.
	 */
	void CBeesNes::ApplyGpuFilterOptions( CGpuFilterBase &_gfbFilter, const LSN_GPU_FILTER_OPTIONS &_gfoOptions, const CColorSpace::LSN_DISPLAY_SETTINGS &_dsDisplay ) {
		_gfbFilter.SetDisplaySettings( _dsDisplay );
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
	}

	/**
	 * Applies L. Spiro settings to an L. Spiro NTSC filter.
	 *
	 * \param _lsnfbFilter The filter to which to apply the settings.
	 * \param _lsoOptions The settings to apply.
	 * \param _bSoftware If true, the software-only settings (phosphor decay) are also applied.
	 */
	void CBeesNes::ApplyLSpiroOptions( CLSpiroNtscFilterBase &_lsnfbFilter, const LSN_LSPIRO_OPTIONS &_lsoOptions, bool _bSoftware ) {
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
	 * Applies L. Spiro settings to an L. Spiro PAL filter.
	 *
	 * \param _lspfbFilter The filter to which to apply the settings.
	 * \param _lsoOptions The settings to apply.
	 * \param _bSoftware If true, the software-only settings (phosphor decay) are also applied.
	 */
	void CBeesNes::ApplyLSpiroOptions( CLSpiroPalFilterBase &_lspfbFilter, const LSN_LSPIRO_OPTIONS &_lsoOptions, bool _bSoftware ) {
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
	 * Sets the current filter.  Changes are not applied to rendering output until Swap() is called.
	 *
	 * \param _fFilter The new filter to be applied after the next Swap().
	 */
	void CBeesNes::SetCurFilter( CFilterBase::LSN_FILTERS _fFilter ) {
		if ( size_t( _fFilter ) >= CFilterBase::LSN_F_TOTAL ) { return; }
		if ( m_oOptions.fFilter != _fFilter || !m_bHaveSetFilter ) {

			CFilterBase * pfbPrev = m_pfbFilterTable[m_oOptions.fFilter][GetCurPpuRegion()];
			m_oOptions.fFilter = _fFilter;
			m_cfartCurFilterAndTargets.pfbNextFilter = m_pfbFilterTable[m_oOptions.fFilter][GetCurPpuRegion()];
			if ( !m_bHaveSetFilter ) {
				// First call.
				if ( m_cfartCurFilterAndTargets.pfbNextFilter ) {
					m_cfartCurFilterAndTargets.pfbNextFilter->Activate();
				}
				m_bHaveSetFilter = true;
			}
			else {
				if ( pfbPrev != m_cfartCurFilterAndTargets.pfbNextFilter ) {
					// If the new filter is the same as what has been queued up for deactivation, deactivate first and then activate.
					if ( m_cfartCurFilterAndTargets.pfbDeactivateMe == m_cfartCurFilterAndTargets.pfbNextFilter ) {
						m_cfartCurFilterAndTargets.DeActivate();
					}
				
					if ( m_cfartCurFilterAndTargets.pfbNextFilter ) {
						m_cfartCurFilterAndTargets.pfbNextFilter->Activate();
					}
					if ( pfbPrev ) {
						m_cfartCurFilterAndTargets.DeActivate();
						m_cfartCurFilterAndTargets.pfbDeactivateMe = pfbPrev;
					}
				}
			}
			// The noise follows the settings of the selected filter.
			UpdateNoise();
		}
	}

	/**
	 * Determines if a given filter is a Direct3D 9 filter.
	 * 
	 * \param _fFilter The filter to test.
	 * \return Returns true if Direct3D 9 is enabled and the filter is one of the Direct3D 9 filters.
	 **/
	bool CBeesNes::IsDirect3D9Filter( CFilterBase::LSN_FILTERS _fFilter ) {
		static_cast<void>(_fFilter);
#ifdef LSN_DX9
		switch ( _fFilter ) {
			case CFilterBase::LSN_F_INDEXED_DX9 : {}					LSN_FALLTHROUGH
			case CFilterBase::LSN_F_NTSC_BLARGG_DX9 : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_NTSC_CRT_FULL_DX9 : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_PAL_CRT_FULL_DX9 : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIRONTSC_DX9 : {}					LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIROPAL_DX9 : {}					LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIRODENDY_DX9 : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIROPALM_DX9 : {}					LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIROPALN_DX9 : {}					LSN_FALLTHROUGH
			
			case CFilterBase::LSN_F_AUTO_CRT_FULL_DX9 : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIRO_AUTO_DX9 : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_NTSC_J_BLARGG_DX9 : {}			LSN_FALLTHROUGH
			case CFilterBase::LSN_F_NTSC_J_CRT_FULL_DX9 : {}			LSN_FALLTHROUGH
			case CFilterBase::LSN_F_DENDY_CRT_FULL_DX9 : {}			LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIRONTSC_J_DX9 : { return true; }
		}
#endif	// #ifdef LSN_DX9
		return false;
	}

	/**
	 * Determines if a given filter is a Direct3D 12 filter.
	 * 
	 * \param _fFilter The filter to test.
	 * \return Returns true if Direct3D 12 is enabled and the filter is one of the Direct3D 12 filters.
	 **/
	bool CBeesNes::IsDirect3D12Filter( CFilterBase::LSN_FILTERS _fFilter ) {
		static_cast<void>(_fFilter);
#ifdef LSN_DX12
		switch ( _fFilter ) {
			case CFilterBase::LSN_F_INDEXED_DX12 : {}					LSN_FALLTHROUGH
			case CFilterBase::LSN_F_NTSC_BLARGG_DX12 : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_NTSC_CRT_FULL_DX12 : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_PAL_CRT_FULL_DX12 : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIRONTSC_DX12 : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIROPAL_DX12 : {}					LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIRODENDY_DX12 : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIROPALM_DX12 : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIROPALN_DX12 : {}				LSN_FALLTHROUGH
			
			case CFilterBase::LSN_F_AUTO_CRT_FULL_DX12 : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIRO_AUTO_DX12 : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_NTSC_J_BLARGG_DX12 : {}			LSN_FALLTHROUGH
			case CFilterBase::LSN_F_NTSC_J_CRT_FULL_DX12 : {}			LSN_FALLTHROUGH
			case CFilterBase::LSN_F_DENDY_CRT_FULL_DX12 : {}			LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIRONTSC_J_DX12 : { return true; }
		}
#endif	// #ifdef LSN_DX12
		return false;
	}

	/**
	 * Determines if a given filter is a Vulkan 1 filter.
	 * 
	 * \param _fFilter The filter to test.
	 * \return Returns true if Vulkan 1 is enabled and the filter is one of the Vulkan 1 filters.
	 **/
	bool CBeesNes::IsVulkan1Filter( CFilterBase::LSN_FILTERS _fFilter ) {
		static_cast<void>(_fFilter);
#ifdef LSN_VULKAN1
		switch ( _fFilter ) {
			case CFilterBase::LSN_F_INDEXED_VULKAN1 : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_NTSC_BLARGG_VULKAN1 : {}			LSN_FALLTHROUGH
			case CFilterBase::LSN_F_NTSC_CRT_FULL_VULKAN1 : {}			LSN_FALLTHROUGH
			case CFilterBase::LSN_F_PAL_CRT_FULL_VULKAN1 : {}			LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIRONTSC_VULKAN1 : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIROPAL_VULKAN1 : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIRODENDY_VULKAN1 : {}			LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIROPALM_VULKAN1 : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIROPALN_VULKAN1 : {}				LSN_FALLTHROUGH
			
			case CFilterBase::LSN_F_AUTO_CRT_FULL_VULKAN1 : {}			LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIRO_AUTO_VULKAN1 : {}			LSN_FALLTHROUGH
			case CFilterBase::LSN_F_NTSC_J_BLARGG_VULKAN1 : {}			LSN_FALLTHROUGH
			case CFilterBase::LSN_F_NTSC_J_CRT_FULL_VULKAN1 : {}			LSN_FALLTHROUGH
			case CFilterBase::LSN_F_DENDY_CRT_FULL_VULKAN1 : {}			LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIRONTSC_J_VULKAN1 : { return true; }
		}
#endif	// #ifdef LSN_VULKAN1
		return false;
	}

	/**
	 * Determines if a given filter is a Metal filter.
	 * 
	 * \param _fFilter The filter to test.
	 * \return Returns true if Metal is enabled and the filter is one of the Metal filters.
	 **/
	bool CBeesNes::IsMetalFilter( CFilterBase::LSN_FILTERS _fFilter ) {
		static_cast<void>(_fFilter);
#ifdef LSN_METAL
		switch ( _fFilter ) {
			case CFilterBase::LSN_F_INDEXED_METAL : {}						LSN_FALLTHROUGH
			case CFilterBase::LSN_F_NTSC_BLARGG_METAL : {}					LSN_FALLTHROUGH
			case CFilterBase::LSN_F_NTSC_CRT_FULL_METAL : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_PAL_CRT_FULL_METAL : {}					LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIRONTSC_METAL : {}					LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIROPAL_METAL : {}					LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIRODENDY_METAL : {}					LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIROPALM_METAL : {}					LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIROPALN_METAL : {}					LSN_FALLTHROUGH
			
			case CFilterBase::LSN_F_AUTO_CRT_FULL_METAL : {}				LSN_FALLTHROUGH
			case CFilterBase::LSN_F_LSPIRO_AUTO_METAL : { return true; }
		}
#endif	// #ifdef LSN_METAL
		return false;
	}

	/**
	 * Converts a Direct3d 9 filter to a software filter.
	 * 
	 * \param _fFilter The filter to convert.
	 * \return Returns the software implementation for the given filter.
	 **/
	CFilterBase::LSN_FILTERS CBeesNes::Direct3D9FilterToSoftware( CFilterBase::LSN_FILTERS _fFilter ) {
#ifdef LSN_DX9
		switch ( _fFilter ) {
			case CFilterBase::LSN_F_INDEXED_DX9 : { return CFilterBase::LSN_F_INDEXED; }
			case CFilterBase::LSN_F_NTSC_BLARGG_DX9 : { return CFilterBase::LSN_F_NTSC_BLARGG; }
			case CFilterBase::LSN_F_NTSC_CRT_FULL_DX9 : { return CFilterBase::LSN_F_NTSC_CRT_FULL; }
			case CFilterBase::LSN_F_PAL_CRT_FULL_DX9 : { return CFilterBase::LSN_F_PAL_CRT_FULL; }
			case CFilterBase::LSN_F_LSPIRONTSC_DX9 : { return CFilterBase::LSN_F_NTSC_LSPIRO; }
			case CFilterBase::LSN_F_LSPIROPAL_DX9 : { return CFilterBase::LSN_F_PAL_LSPIRO; }
			case CFilterBase::LSN_F_LSPIRODENDY_DX9 : { return CFilterBase::LSN_F_DENDY_LSPIRO; }
			case CFilterBase::LSN_F_LSPIROPALM_DX9 : { return CFilterBase::LSN_F_PALM_LSPIRO; }
			case CFilterBase::LSN_F_LSPIROPALN_DX9 : { return CFilterBase::LSN_F_PALN_LSPIRO; }
			
			case CFilterBase::LSN_F_AUTO_CRT_FULL_DX9 : { return CFilterBase::LSN_F_AUTO_CRT_FULL; }
			case CFilterBase::LSN_F_LSPIRO_AUTO_DX9 : { return CFilterBase::LSN_F_AUTO_LSPIRO; }
			// The NTSC-J filters exist only on the GPU (the NTSC-J color space is too heavy for the CPU), so they become their NTSC-M versions.
			case CFilterBase::LSN_F_NTSC_J_BLARGG_DX9 : { return CFilterBase::LSN_F_NTSC_BLARGG; }
			case CFilterBase::LSN_F_NTSC_J_CRT_FULL_DX9 : { return CFilterBase::LSN_F_NTSC_CRT_FULL; }
			case CFilterBase::LSN_F_DENDY_CRT_FULL_DX9 : { return CFilterBase::LSN_F_DENDY_CRT_FULL; }
			case CFilterBase::LSN_F_LSPIRONTSC_J_DX9 : { return CFilterBase::LSN_F_NTSC_LSPIRO; }
		}
#endif	// #ifdef LSN_DX9
		return _fFilter;
	}

	/**
	 * Converts a Direct3d 12 filter to a software filter.
	 * 
	 * \param _fFilter The filter to convert.
	 * \return Returns the software implementation for the given filter.
	 **/
	CFilterBase::LSN_FILTERS CBeesNes::Direct3D12FilterToSoftware( CFilterBase::LSN_FILTERS _fFilter ) {
#ifdef LSN_DX12
		switch ( _fFilter ) {
			case CFilterBase::LSN_F_INDEXED_DX12 : { return CFilterBase::LSN_F_INDEXED; }
			case CFilterBase::LSN_F_NTSC_BLARGG_DX12 : { return CFilterBase::LSN_F_NTSC_BLARGG; }
			case CFilterBase::LSN_F_NTSC_CRT_FULL_DX12 : { return CFilterBase::LSN_F_NTSC_CRT_FULL; }
			case CFilterBase::LSN_F_PAL_CRT_FULL_DX12 : { return CFilterBase::LSN_F_PAL_CRT_FULL; }
			case CFilterBase::LSN_F_LSPIRONTSC_DX12 : { return CFilterBase::LSN_F_NTSC_LSPIRO; }
			case CFilterBase::LSN_F_LSPIROPAL_DX12 : { return CFilterBase::LSN_F_PAL_LSPIRO; }
			case CFilterBase::LSN_F_LSPIRODENDY_DX12 : { return CFilterBase::LSN_F_DENDY_LSPIRO; }
			case CFilterBase::LSN_F_LSPIROPALM_DX12 : { return CFilterBase::LSN_F_PALM_LSPIRO; }
			case CFilterBase::LSN_F_LSPIROPALN_DX12 : { return CFilterBase::LSN_F_PALN_LSPIRO; }
			
			case CFilterBase::LSN_F_AUTO_CRT_FULL_DX12 : { return CFilterBase::LSN_F_AUTO_CRT_FULL; }
			case CFilterBase::LSN_F_LSPIRO_AUTO_DX12 : { return CFilterBase::LSN_F_AUTO_LSPIRO; }
			// The NTSC-J filters exist only on the GPU (the NTSC-J color space is too heavy for the CPU), so they become their NTSC-M versions.
			case CFilterBase::LSN_F_NTSC_J_BLARGG_DX12 : { return CFilterBase::LSN_F_NTSC_BLARGG; }
			case CFilterBase::LSN_F_NTSC_J_CRT_FULL_DX12 : { return CFilterBase::LSN_F_NTSC_CRT_FULL; }
			case CFilterBase::LSN_F_DENDY_CRT_FULL_DX12 : { return CFilterBase::LSN_F_DENDY_CRT_FULL; }
			case CFilterBase::LSN_F_LSPIRONTSC_J_DX12 : { return CFilterBase::LSN_F_NTSC_LSPIRO; }
		}
#endif	// #ifdef LSN_DX12
		return _fFilter;
	}

	/**
	 * Converts a Vulkan 1 filter to a software filter.
	 * 
	 * \param _fFilter The filter to convert.
	 * \return Returns the software implementation for the given filter.
	 **/
	CFilterBase::LSN_FILTERS CBeesNes::Vulkan1FilterToSoftware( CFilterBase::LSN_FILTERS _fFilter ) {
#ifdef LSN_VULKAN1
		switch ( _fFilter ) {
			case CFilterBase::LSN_F_INDEXED_VULKAN1 : { return CFilterBase::LSN_F_INDEXED; }
			case CFilterBase::LSN_F_NTSC_BLARGG_VULKAN1 : { return CFilterBase::LSN_F_NTSC_BLARGG; }
			case CFilterBase::LSN_F_NTSC_CRT_FULL_VULKAN1 : { return CFilterBase::LSN_F_NTSC_CRT_FULL; }
			case CFilterBase::LSN_F_PAL_CRT_FULL_VULKAN1 : { return CFilterBase::LSN_F_PAL_CRT_FULL; }
			case CFilterBase::LSN_F_LSPIRONTSC_VULKAN1 : { return CFilterBase::LSN_F_NTSC_LSPIRO; }
			case CFilterBase::LSN_F_LSPIROPAL_VULKAN1 : { return CFilterBase::LSN_F_PAL_LSPIRO; }
			case CFilterBase::LSN_F_LSPIRODENDY_VULKAN1 : { return CFilterBase::LSN_F_DENDY_LSPIRO; }
			case CFilterBase::LSN_F_LSPIROPALM_VULKAN1 : { return CFilterBase::LSN_F_PALM_LSPIRO; }
			case CFilterBase::LSN_F_LSPIROPALN_VULKAN1 : { return CFilterBase::LSN_F_PALN_LSPIRO; }
			
			case CFilterBase::LSN_F_AUTO_CRT_FULL_VULKAN1 : { return CFilterBase::LSN_F_AUTO_CRT_FULL; }
			case CFilterBase::LSN_F_LSPIRO_AUTO_VULKAN1 : { return CFilterBase::LSN_F_AUTO_LSPIRO; }
			// The NTSC-J filters exist only on the GPU (the NTSC-J color space is too heavy for the CPU), so they become their NTSC-M versions.
			case CFilterBase::LSN_F_NTSC_J_BLARGG_VULKAN1 : { return CFilterBase::LSN_F_NTSC_BLARGG; }
			case CFilterBase::LSN_F_NTSC_J_CRT_FULL_VULKAN1 : { return CFilterBase::LSN_F_NTSC_CRT_FULL; }
			case CFilterBase::LSN_F_DENDY_CRT_FULL_VULKAN1 : { return CFilterBase::LSN_F_DENDY_CRT_FULL; }
			case CFilterBase::LSN_F_LSPIRONTSC_J_VULKAN1 : { return CFilterBase::LSN_F_NTSC_LSPIRO; }
		}
#endif	// #ifdef LSN_VULKAN1
		return _fFilter;
	}

	/**
	 * Converts a Metal filter to a software filter.
	 * 
	 * \param _fFilter The filter to convert.
	 * \return Returns the software implementation for the given filter.
	 **/
	CFilterBase::LSN_FILTERS CBeesNes::MetalFilterToSoftware( CFilterBase::LSN_FILTERS _fFilter ) {
#ifdef LSN_METAL
		switch ( _fFilter ) {
			case CFilterBase::LSN_F_INDEXED_METAL : { return CFilterBase::LSN_F_INDEXED; }
			case CFilterBase::LSN_F_NTSC_BLARGG_METAL : { return CFilterBase::LSN_F_NTSC_BLARGG; }
			case CFilterBase::LSN_F_NTSC_CRT_FULL_METAL : { return CFilterBase::LSN_F_NTSC_CRT_FULL; }
			case CFilterBase::LSN_F_PAL_CRT_FULL_METAL : { return CFilterBase::LSN_F_PAL_CRT_FULL; }
			case CFilterBase::LSN_F_LSPIRONTSC_METAL : { return CFilterBase::LSN_F_NTSC_LSPIRO; }
			case CFilterBase::LSN_F_LSPIROPAL_METAL : { return CFilterBase::LSN_F_PAL_LSPIRO; }
			case CFilterBase::LSN_F_LSPIRODENDY_METAL : { return CFilterBase::LSN_F_DENDY_LSPIRO; }
			case CFilterBase::LSN_F_LSPIROPALM_METAL : { return CFilterBase::LSN_F_PALM_LSPIRO; }
			case CFilterBase::LSN_F_LSPIROPALN_METAL : { return CFilterBase::LSN_F_PALN_LSPIRO; }
			
			case CFilterBase::LSN_F_AUTO_CRT_FULL_METAL : { return CFilterBase::LSN_F_AUTO_CRT_FULL; }
			case CFilterBase::LSN_F_LSPIRO_AUTO_METAL : { return CFilterBase::LSN_F_AUTO_LSPIRO; }
		}
#endif	// #ifdef LSN_METAL
		return _fFilter;
	}

	/**
	 * Gets the current region.
	 *
	 * \return Returns the current region.
	 */
	LSN_PPU_METRICS CBeesNes::GetCurPpuRegion() const {
		return m_psbSystem->GetDisplayClient()->PpuRegion();
	}

	/**
	 * Informs the current filter of a window resize.  Only sent to GPU filters.
	 **/
	void CBeesNes::WindowResized() {
		CFilterBase * pfbCur = m_pfbFilterTable[m_oOptions.fFilter][GetCurPpuRegion()];
		if ( pfbCur->IsGpuFilter() ) {
			CGpuFilterBase * pgfbThis = static_cast<CGpuFilterBase *>(pfbCur);
			pgfbThis->FrameResize();
		}
	}

	/**
	 * Determines whether a ROM is loaded or not.
	 *
	 * \return Returns true if the system pointer is valid and the system has a loaded ROM file.
	 */
	bool CBeesNes::IsRomLoaded() const {
		if LSN_LIKELY( m_psbSystem ) {
			return m_psbSystem->IsRomLoaded();
		}
		return false;
	}

	/**
	 * If the render buffer is dirty, a render is performed (PPU buffer -> Filters -> Post-Processing).
	 *	This should be called inside the same critical section/mutex that calls Swap().
	 *
	 * \param _i32Left The left of the display region (GPU only).
	 * \param _i32Top The top of the display region (GPU only).
	 * \param _ui32FinalW The final display width.
	 * \param _ui32FinalH The final display height.
	 */
	void CBeesNes::Render( int32_t _i32Left, int32_t _i32Top, uint32_t _ui32FinalW, uint32_t _ui32FinalH ) {
		if ( m_abScreenshotRequested.exchange( false ) && !m_bScreenshotPending ) {
			m_bScreenshotPending = true;
			m_ui64ScreenshotCaptures = m_cbVideoCapture.ui64Captures;
			m_ui32ScreenshotWaits = 0;
		}
		if ( m_cfartCurFilterAndTargets.bDirty && m_cfartCurFilterAndTargets.pfbPrevFilter ) {
			m_cfartCurFilterAndTargets.bDirty = false;
			const bool bCapture = m_bCaptureVideo || m_bScreenshotPending;
			if ( m_bScreenshotPending ) {
				m_bScreenshotGpu = m_cfartCurFilterAndTargets.pfbPrevFilter->IsGpuFilter();
				m_dsScreenshot = m_oOptions.hdoHostDisplay.dsDisplay;
			}
			if ( m_veExporter.IsActive() ) {
				// FinishRenderedFrame() tells the emulation thread that this frame has been rendered.
				m_ui64ExportRenderedId = m_aui64ExportSwapId;
				m_bExportRenderPending = true;
			}

			if ( m_cfartCurFilterAndTargets.pfbPrevFilter->IsGpuFilter() ) {
				CGpuFilterBase * pgfbThis = static_cast<CGpuFilterBase *>(m_cfartCurFilterAndTargets.pfbPrevFilter);
				// GPU filters capture from the GPU (their returned buffer is not what is shown).
				pgfbThis->SetCaptureTarget( bCapture ? &m_cbVideoCapture : nullptr, m_cfartCurFilterAndTargets.ui64Frame );

				m_cfartCurFilterAndTargets.pui8LastFilteredResult = pgfbThis->ApplyFilter( m_cfartCurFilterAndTargets.pui8CurRenderTarget,
					m_cfartCurFilterAndTargets.ui32Width, m_cfartCurFilterAndTargets.ui32Height, m_cfartCurFilterAndTargets.ui16Bits, m_cfartCurFilterAndTargets.ui32Stride,
					m_cfartCurFilterAndTargets.ui64Frame, m_cfartCurFilterAndTargets.ui64RenderStartCycle,
					_i32Left, _i32Top, _ui32FinalW, _ui32FinalH );
			}
			else {
				// Pure software rendering.
				m_cfartCurFilterAndTargets.pui8LastFilteredResult = m_cfartCurFilterAndTargets.pfbPrevFilter->ApplyFilter( m_cfartCurFilterAndTargets.pui8CurRenderTarget,
					m_cfartCurFilterAndTargets.ui32Width, m_cfartCurFilterAndTargets.ui32Height, m_cfartCurFilterAndTargets.ui16Bits, m_cfartCurFilterAndTargets.ui32Stride,
					m_cfartCurFilterAndTargets.ui64Frame, m_cfartCurFilterAndTargets.ui64RenderStartCycle );

			
				for ( size_t I = 0; I < m_vPostProcesses.size(); ++I ) {
					m_cfartCurFilterAndTargets.pui8LastFilteredResult = m_pppbPostTable[m_vPostProcesses[I]]->ApplyFilter( m_cfartCurFilterAndTargets.pui8LastFilteredResult,
						_ui32FinalW, _ui32FinalH, m_cfartCurFilterAndTargets.bMirrored,
						m_cfartCurFilterAndTargets.ui32Width, m_cfartCurFilterAndTargets.ui32Height, m_cfartCurFilterAndTargets.ui16Bits, m_cfartCurFilterAndTargets.ui32Stride,
						m_cfartCurFilterAndTargets.ui64Frame, m_cfartCurFilterAndTargets.ui64RenderStartCycle );
				}

				if ( bCapture ) {
					// Capture exactly what gets blitted:  a DIB with DWORD-aligned rows, stored bottom-up when bMirrored is set.
					const uint32_t ui32Bits = m_cfartCurFilterAndTargets.ui16Bits;
					m_cbVideoCapture.Copy( m_cfartCurFilterAndTargets.pui8LastFilteredResult,
						m_cfartCurFilterAndTargets.ui32Width, m_cfartCurFilterAndTargets.ui32Height,
						CFilterBase::RowStride( m_cfartCurFilterAndTargets.ui32Width, ui32Bits ), LSN_CAPTURE_BUFFER::DibFormat( ui32Bits ),
						m_cfartCurFilterAndTargets.bMirrored, m_cfartCurFilterAndTargets.ui64Frame );
				}
			}
		}
	}

	/**
	 * Prepares a black frame (palette entry 0x0F) for the next Render():  a temporary buffer in the input format of the selected filter
	 *	(the pending one if a filter change is pending), filled with black, becomes the render target and the selected filter renders
	 *	it.  Unless forced, does nothing once anything has been rendered (it is then only for start-up).  Should be called inside the
	 *	same citical section/mutex as Render().
	 *
	 * \param _bForce If true, the black frame is prepared even if something has already been rendered.
	 * \return Returns true if a black frame was prepared.
	 */
	bool CBeesNes::PrepareBlankFrame( bool _bForce ) {
		if ( !_bForce && m_cfartCurFilterAndTargets.pfbPrevFilter ) { return false; }
		CFilterBase * pfbFilter = m_cfartCurFilterAndTargets.pfbNextFilter ? m_cfartCurFilterAndTargets.pfbNextFilter : m_cfartCurFilterAndTargets.pfbCurFilter;
		if ( !pfbFilter || !pfbFilter->OutputBuffer() ) { return false; }
		const uint32_t ui32W = pfbFilter->OutputWidth(), ui32H = pfbFilter->OutputHeight();
		const uint32_t ui32Stride = uint32_t( pfbFilter->OutputStride() );
		if ( !ui32W || !ui32H || !ui32Stride ) { return false; }
		try {
			m_vBlankFrame.assign( size_t( ui32Stride ) * ui32H, 0 );
		}
		catch ( ... ) { return false; }
		CFilterBase::FillPpuBlack( m_vBlankFrame.data(), ui32W, ui32H, ui32Stride, pfbFilter->InputFormat() );
		m_cfartCurFilterAndTargets.pfbPrevFilter = pfbFilter;
		m_cfartCurFilterAndTargets.pui8CurRenderTarget = m_vBlankFrame.data();
		m_cfartCurFilterAndTargets.pui8LastFilteredResult = nullptr;
		m_cfartCurFilterAndTargets.ui16Bits = uint16_t( pfbFilter->OutputBits() );
		m_cfartCurFilterAndTargets.ui32Width = ui32W;
		m_cfartCurFilterAndTargets.ui32Height = ui32H;
		m_cfartCurFilterAndTargets.ui32Stride = ui32Stride;
		m_cfartCurFilterAndTargets.ui64Frame = 0;
		m_cfartCurFilterAndTargets.ui64RenderStartCycle = 0;
		m_cfartCurFilterAndTargets.bMirrored = pfbFilter->FlipInput();
		m_cfartCurFilterAndTargets.bDirty = true;
		return true;
	}

	/**
	 * Shows the selected filter right away after a filter change (or a change to the settings of the filter), so that the window never
	 *	shows the leftovers of another filter.  If no ROM has made a frame yet, the new filter renders black (palette entry 0x0F).
	 *	Otherwise, if the new filter takes the same PPU output (format and size) as the filter that rendered the last frame, the last
	 *	frame is passed to the new filter and rendered again; if not, the new filter renders black (and the PPU writes the rest of the
	 *	current frame over black).  Call only while the emulation thread is stopped (or no ROM is loaded), inside the same critical
	 *	section/mutex as Render().
	 *
	 * \return Returns true if there is something to draw.
	 **/
	bool CBeesNes::ShowFilterChange() {
		LSN_CUR_FILTER_AND_RENDER_TARGET & cfartInfo = m_cfartCurFilterAndTargets;
		CFilterBase * pfbNew = cfartInfo.pfbNextFilter ? cfartInfo.pfbNextFilter : cfartInfo.pfbCurFilter;
		if ( !pfbNew ) { return false; }

		if ( m_bHaveRomFrame ) {
			if ( cfartInfo.pfbPrevFilter == pfbNew && cfartInfo.pfbCurFilter == pfbNew ) {
				// Same filter (its settings changed):  render the last frame again.
				DirtyRender();
				return true;
			}
			// Same PPU output:  the last frame goes to the new filter.
			if ( CommitPendingFilter() ) { return true; }
		}

		// Black.  If a ROM is loaded, the PPU first moves to the new filter (as Swap() would) so that it writes in the new format; the part
		//	of the frame it has not written yet stays black.
		if ( cfartInfo.pfbCurFilter && cfartInfo.pfbCurFilter != pfbNew && GetDisplayClient() ) {
			cfartInfo.pfbCurFilter = pfbNew;
			pfbNew->Swap();
			CFilterBase::FillPpuBlack( pfbNew->CurTarget(), pfbNew->OutputWidth(), pfbNew->OutputHeight(), uint32_t( pfbNew->OutputStride() ), pfbNew->InputFormat() );
			GetDisplayClient()->SetRenderTarget( pfbNew->CurTarget(), pfbNew->OutputStride(), pfbNew->InputFormat(), pfbNew->FlipInput() );
		}
		return PrepareBlankFrame( true );
	}

	/**
	 * Prepares the frame on screen to be drawn again without changing filters (after the window or its swap chain changed size, entered
	 *	or left full screen, or was uncovered):  black (palette entry 0x0F) if no ROM has made a frame yet, otherwise the last PPU output
	 *	through the filter that rendered it.  Should be called inside the same citical section/mutex as Render().
	 *
	 * \return Returns true if there is something to draw.
	 **/
	bool CBeesNes::RefreshFrame() {
		if ( !m_bHaveRomFrame ) { return PrepareBlankFrame( true ); }
		if ( !m_cfartCurFilterAndTargets.pfbPrevFilter || !m_cfartCurFilterAndTargets.pfbCurFilter || !m_cfartCurFilterAndTargets.pui8CurRenderTarget ) { return false; }
		// The sizes of the filter can follow the window, so take them again (as a resize always did).
		DirtyRender();
		return true;
	}

	/**
	 * Swaps PPU render targets and switches to the next filter if a new filter has been set.
	 *	Should be called inside the same citical section/mutex as Render().
	 *
	 * \param _bActuallySwap If true, the source buffer is swapped.  Set to false to re-render the previous source buffer.
	 */
	void CBeesNes::Swap( bool _bActuallySwap ) {
		bool bMirrired = m_cfartCurFilterAndTargets.bMirrored;
		auto pfbPrev = m_cfartCurFilterAndTargets.pfbPrevFilter;
		m_cfartCurFilterAndTargets.pfbPrevFilter = m_cfartCurFilterAndTargets.pfbCurFilter;
		m_cfartCurFilterAndTargets.pui8CurRenderTarget = m_cfartCurFilterAndTargets.pfbCurFilter->OutputBuffer();
		m_cfartCurFilterAndTargets.ui16Bits = uint16_t( m_cfartCurFilterAndTargets.pfbCurFilter->OutputBits() );
		m_cfartCurFilterAndTargets.ui32Width = m_cfartCurFilterAndTargets.pfbCurFilter->OutputWidth();
		m_cfartCurFilterAndTargets.ui32Height = m_cfartCurFilterAndTargets.pfbCurFilter->OutputHeight();
		m_cfartCurFilterAndTargets.ui32Stride = uint32_t( m_cfartCurFilterAndTargets.pfbCurFilter->OutputStride() );
		m_cfartCurFilterAndTargets.ui64Frame = GetDisplayClient()->FrameCount();
		m_cfartCurFilterAndTargets.ui64RenderStartCycle = GetDisplayClient()->GetRenderStartCycle();
		m_cfartCurFilterAndTargets.bDirty = true;
		m_cfartCurFilterAndTargets.bMirrored = m_cfartCurFilterAndTargets.pfbCurFilter->FlipInput();

		m_cfartCurFilterAndTargets.pfbCurFilter = m_cfartCurFilterAndTargets.pfbNextFilter;
		if ( _bActuallySwap && m_veExporter.IsActive() ) { ++m_aui64ExportSwapId; }
		
		if LSN_LIKELY( _bActuallySwap ) {
			m_cfartCurFilterAndTargets.pfbCurFilter->Swap();
			// A ROM made this frame.
			m_bHaveRomFrame = true;
		}
		else if ( pfbPrev ) {
			if ( m_cfartCurFilterAndTargets.bMirrored != bMirrired ) {
				std::memcpy( m_cfartCurFilterAndTargets.pfbCurFilter->CurTarget(), pfbPrev->CurTarget(),
					m_cfartCurFilterAndTargets.ui32Stride * m_cfartCurFilterAndTargets.ui32Height );
			}
			else {
				std::memcpy( m_cfartCurFilterAndTargets.pfbCurFilter->CurTarget(), pfbPrev->CurTarget(),
					m_cfartCurFilterAndTargets.ui32Stride * m_cfartCurFilterAndTargets.ui32Height );
			}
		}
		GetDisplayClient()->SetRenderTarget( m_cfartCurFilterAndTargets.pfbCurFilter->CurTarget(), m_cfartCurFilterAndTargets.pfbCurFilter->OutputStride(), m_cfartCurFilterAndTargets.pfbCurFilter->InputFormat(), m_cfartCurFilterAndTargets.pfbCurFilter->FlipInput() );
	}

	/**
	 * Determines if swapping is safe (the new filter has all of the same inputs as the current filter).
	 * 
	 * \return Returns true if the queued filter has all of the same inputs (format, bit depth, dimensions, etc.) as the current filter.
	 **/
	bool CBeesNes::SwapIsSafe() {
		if ( m_cfartCurFilterAndTargets.ui16Bits != uint16_t( m_cfartCurFilterAndTargets.pfbCurFilter->OutputBits() ) ) { return false; }
		if ( m_cfartCurFilterAndTargets.ui32Width != m_cfartCurFilterAndTargets.pfbCurFilter->OutputWidth() ) { return false; }
		if ( m_cfartCurFilterAndTargets.ui32Height != m_cfartCurFilterAndTargets.pfbCurFilter->OutputHeight() ) { return false; }
		if ( m_cfartCurFilterAndTargets.ui32Stride != uint32_t( m_cfartCurFilterAndTargets.pfbCurFilter->OutputStride() ) ) { return false; }
		return true;
	}

	/**
	 * Makes the filter set by SetCurFilter() current without waiting for the next frame (Swap()), so that a paused game shows the new
	 *	filter (and the changes made to its settings).  The last frame is copied into the new filter's render targets, flipped if the
	 *	filters want their input flipped differently.  Call only while the emulation thread is stopped or the game is paused, inside the
	 *	same critical section/mutex as Render() and Swap().
	 *
	 * \return Returns true if a pending filter was made current.  Returns false if no filter is pending or if the new filter takes
	 *	input that differs from the last frame (its format or size), in which case the change happens at the next Swap() as usual.
	 **/
	bool CBeesNes::CommitPendingFilter() {
		LSN_CUR_FILTER_AND_RENDER_TARGET & cfartInfo = m_cfartCurFilterAndTargets;
		CFilterBase * pfbOld = cfartInfo.pfbPrevFilter;					// The filter that rendered the last frame.
		CFilterBase * pfbNew = cfartInfo.pfbNextFilter;
		if ( !pfbOld || !pfbNew || !cfartInfo.pfbCurFilter || !cfartInfo.pui8CurRenderTarget || !GetDisplayClient() ) { return false; }
		if ( pfbOld == pfbNew && cfartInfo.pfbCurFilter == pfbNew ) { return false; }

		// The new filter must take the same input as the old one (the PPU writes the same frame for both).
		if ( pfbOld->InputFormat() != pfbNew->InputFormat() ) { return false; }
		if ( pfbOld->OutputStride() != pfbNew->OutputStride() || pfbOld->OutputHeight() != pfbNew->OutputHeight() ) { return false; }
		const size_t sStride = pfbNew->OutputStride();
		const size_t sRows = pfbNew->OutputHeight();
		if ( !sStride || !sRows ) { return false; }

		/**
		 * Copies a frame from one render target to another, flipping it vertically if needed.
		 *
		 * \param _pui8Dst The destination render target.
		 * \param _pui8Src The source render target.
		 * \param _bFlip If true, the rows are copied in reverse order.
		 */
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
		const bool bFlip = pfbOld->FlipInput() != pfbNew->FlipInput();
		uint8_t * pui8LastFrame = cfartInfo.pui8CurRenderTarget;

		if ( cfartInfo.pfbCurFilter != pfbNew ) {
			// The PPU writes to the old filter:  move the PPU (and the part of the frame it has written) to the new filter, as Swap() would.
			CFilterBase * pfbPpuFilter = cfartInfo.pfbCurFilter;
			cfartInfo.pfbCurFilter = pfbNew;
			pfbNew->Swap();
			if ( pfbNew->CurTarget() != pui8LastFrame ) {
				aCopy( pfbNew->CurTarget(), pfbPpuFilter->CurTarget(), pfbPpuFilter->FlipInput() != pfbNew->FlipInput() );
			}
			GetDisplayClient()->SetRenderTarget( pfbNew->CurTarget(), pfbNew->OutputStride(), pfbNew->InputFormat(), pfbNew->FlipInput() );
		}

		// The last frame goes into a target of the new filter that the PPU is not writing (the same target if the filter has only one).
		uint8_t * pui8Dst = pfbNew->NextTarget();
		if ( pui8Dst != pui8LastFrame ) {
			aCopy( pui8Dst, pui8LastFrame, bFlip );
		}

		cfartInfo.pfbPrevFilter = pfbNew;
		cfartInfo.pui8CurRenderTarget = pui8Dst;
		cfartInfo.ui16Bits = uint16_t( pfbNew->OutputBits() );
		cfartInfo.ui32Width = pfbNew->OutputWidth();
		cfartInfo.ui32Height = pfbNew->OutputHeight();
		cfartInfo.ui32Stride = uint32_t( pfbNew->OutputStride() );
		cfartInfo.bMirrored = pfbNew->FlipInput();
		cfartInfo.pui8LastFilteredResult = nullptr;
		cfartInfo.bDirty = true;
		return true;
	}

	/**
	 * Loads a ROM.
	 *
	 * \param _vRom The in-memory ROM file.
	 * \param _s16Path The full path to the ROM.
	 * \param _pmRegion The region to use when loading the ROM.  If LSN_PM_UNKNOWN, the ROM data is used to determine the region.
	 * \return Returns true if the ROM was loaded successfully.
	 */
	bool CBeesNes::LoadRom( const std::vector<uint8_t> &_vRom, const std::u16string &_s16Path, LSN_PPU_METRICS _pmRegion ) {
		CMhsXExports::LSN_DEBUG_LOCK dlLock;
		CloseRom();
		LSN_ROM rTmp;
		if ( m_u16PerGameSettings.size() ) {
			SavePerGameSettings( m_u16PerGameSettings );
			m_u16PerGameSettings.clear();
		}
		if ( CSystemBase::LoadRom( _vRom, rTmp, _s16Path ) ) {
			//m_psbSystem.reset();
			LSN_PPU_METRICS pmReg = _pmRegion;
			m_pmSystem = pmReg;
			if ( m_pmSystem == LSN_PPU_METRICS::LSN_PM_UNKNOWN ) {
				m_pmSystem = rTmp.riInfo.pmConsoleRegion;
			}
			if ( m_pmSystem == LSN_PPU_METRICS::LSN_PM_UNKNOWN ) {
				m_pmSystem = LSN_PPU_METRICS::LSN_PM_NTSC_M;
			}
			for ( auto I = std::size( m_psbSystems ); I--; ) {
				if ( I != size_t( m_pmSystem ) ) {
					m_psbSystems[I]->SetAsInactive();
				}
			}
			m_psbSystem = m_psbSystems[m_pmSystem];
			m_psbSystem->SetPowerOnAlignment( LSN_POA_DEFAULT );
			rTmp.wsSaveFolder = (std::filesystem::path( m_wsFolder ) / L"GameSettings" / L"").wstring();
			rTmp.u16SaveFilePrefix = CUtilities::PerRomSettingsPath( rTmp.wsSaveFolder, rTmp.riInfo.ui32Crc, rTmp.riInfo.s16RomName );
			if ( !m_pDataFolder.empty() ) { rTmp.wsBatteryFolder = (SavesFolder() / L"").wstring(); }
			rTmp.bNoBatteryFiles = m_bLoadRomWithoutBatteryFiles;
			m_u16PerGameSettings = rTmp.u16SaveFilePrefix;
			if ( rTmp.u16SaveFilePrefix.size() ) {
				std::filesystem::path pPath( rTmp.u16SaveFilePrefix );
				rTmp.u16SaveFilePrefix = pPath.replace_extension( "" ).generic_u16string();
			}
			
			LoadPerGameSettings( m_u16PerGameSettings );
			ApplyFilterOptions();
			UpdateCurrentSystem();
			// Before loading, so that the cheats for this ROM are applied when the system maps the bus.
			m_cmCheatManager.SetRunningRom( rTmp.riInfo.ui32Crc, rTmp.riInfo.s16RomName );
			if ( m_psbSystem->LoadRom( rTmp ) ) {
				if LSN_LIKELY( m_psbSystem->GetRom() ) {
					m_cmCheatManager.AutoSetCheatFilter( m_psbSystem->GetRom()->riInfo.s16RomName );
				}
				m_cmCheatManager.UpdateHotkeys();
				//m_psbSystem->ResetState( false );
				m_trTemperatureReader.StartThread();
				AddPath( _s16Path );
				try {
					if ( &_vRom != &m_vRomImage ) { m_vRomImage = _vRom; }
					m_u16RomPath = _s16Path;
				}
				catch ( ... ) {
					m_vRomImage.clear();
					m_u16RomPath.clear();
				}
				m_pmRomRegion = _pmRegion;
				return true;
			}
			m_cmCheatManager.SetRunningRom( 0, std::u16string() );
		}
		return false;
	}

	/**
	 * Closes the current ROM.
	 **/
	void CBeesNes::CloseRom() {
		CMhsXExports::LSN_DEBUG_LOCK dlLock;
		m_impMoviePlayer.Stop();
		// The cheat trampolines call the mapper's read functions; take them off the bus before the mapper goes away.
		m_cmCheatManager.RemoveFromBus();
		m_cmCheatManager.SetRunningRom( 0, std::u16string() );
		m_cmCheatManager.UpdateHotkeys();
		if ( m_psbSystem && !m_psbSystem->CloseRom() ) {
		}
		m_trTemperatureReader.StopThread();
	}

	/**
	 * Pauses the current ROM.
	 **/
	void CBeesNes::PauseRom() {
		for ( auto I = std::size( m_psbSystems ); I--; ) {
			if LSN_LIKELY( m_psbSystems[I] ) {
				m_psbSystems[I]->PauseRom();
			}
		}
	}

	/**
	 * Unpauses the current ROM.
	 **/
	void CBeesNes::UnpauseRom() {
		for ( auto I = std::size( m_psbSystems ); I--; ) {
			if LSN_LIKELY( m_psbSystems[I] ) {
				m_psbSystems[I]->UnpauseRom();
			}
		}
	}

	/**
	 * Toggles the current ROM's pause state.
	 **/
	void CBeesNes::TogglePauseRom() {
		CCpuTemperatureReader ctrTemp;
		lsn::DebugA( std::format( "Temperature: {}\r\n\r\n", ctrTemp.GetTemperature() ).c_str() );
		for ( auto I = std::size( m_psbSystems ); I--; ) {
			if LSN_LIKELY( m_psbSystems[I] ) {
				m_psbSystems[I]->TogglePauseRom();
			}
		}
	}

	/**
	 * Determines whether the ROM is paused or not.
	 * 
	 * \return Returns true if the ROM is paused.
	 **/
	bool CBeesNes::RomIsPaused() const {
		if LSN_LIKELY( m_psbSystem ) {
			return m_psbSystem->RomIsPaused();
		}
		return true;
	}

	/**
	 * Resets the ROM.
	 **/
	void CBeesNes::ResetRom() {
		CMhsXExports::LSN_DEBUG_LOCK dlLock;
		if LSN_LIKELY( m_psbSystem ) {
			m_psbSystem->ResetRom();
		}
	}

	/**
	 * Resets the ROM.
	 **/
	void CBeesNes::PowerCycle() {
		CMhsXExports::LSN_DEBUG_LOCK dlLock;
		if LSN_LIKELY( m_psbSystem ) {
			m_psbSystem->PowerCycle();
		}
		m_ui8LastOut0 = 0;
	}

	/**
	 * Applies controller settings to the applied input peripherals.  Pointers to the given USB controllers can be stored but
	 *	must be cleared when DestroyControllers() is called.
	 * 
	 * \param _vControllers The registers controllers.
	 * \param PARM DESC
	 * \return Returns true if all inputs were assigned correctly.
	 **/
	bool CBeesNes::ApplyInputs( const std::vector<lsn::CUsbControllerBase *> &_vControllers ) {
		IPeripheralBase::LSN_INPUT_CONFIGURATION_APPLICATION_RECORD icarRecord;
		bool bSuccess = true;
		// The turbo patterns of the turbo buttons (by preset name; the standard pattern if the preset no longer exists).
		{
			const LSN_INPUT_OPTIONS & ioInput = m_oOptions.ioThisGameInputOptions.bUseGlobal ? m_oOptions.ioGlobalInputOptions : m_oOptions.ioThisGameInputOptions;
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
		}
		// Apply inputs with a 2-pass approach.
		// Pass 1: Peripherals look for specifically the USB controller they are assigned.
		for ( size_t I = 0; I < m_vPeripherals.size(); ++I ) {
			if LSN_UNLIKELY( m_vPeripherals[I].get() ) {
				auto * pieEvents = m_oOptions.ioThisGameInputOptions.bUseGlobal ? &m_oOptions.ioGlobalInputOptions.ieButtonMap[I] : &m_oOptions.ioThisGameInputOptions.ieButtonMap[I];
				auto * pieTurboEvents = m_oOptions.ioThisGameInputOptions.bUseGlobal ? &m_oOptions.ioGlobalInputOptions.ieTurboButtonMap[I] : &m_oOptions.ioThisGameInputOptions.ieTurboButtonMap[I];
				if ( !m_vPeripherals[I]->ApplyConfiguration( (*pieEvents), (*pieTurboEvents), _vControllers, icarRecord, true ) ) {
					bSuccess = false;
				}
			}
		}

		// Pass 2: Peripherals look for any USB controller that is of the same type as when controls were assigned.
		for ( size_t I = 0; I < m_vPeripherals.size(); ++I ) {
			if LSN_UNLIKELY( m_vPeripherals[I].get() ) {
				auto * pieEvents = m_oOptions.ioThisGameInputOptions.bUseGlobal ? &m_oOptions.ioGlobalInputOptions.ieButtonMap[I] : &m_oOptions.ioThisGameInputOptions.ieButtonMap[I];
				auto * pieTurboEvents = m_oOptions.ioThisGameInputOptions.bUseGlobal ? &m_oOptions.ioGlobalInputOptions.ieTurboButtonMap[I] : &m_oOptions.ioThisGameInputOptions.ieTurboButtonMap[I];
				if ( !m_vPeripherals[I]->ApplyConfiguration( (*pieEvents), (*pieTurboEvents), _vControllers, icarRecord, false ) ) {
					bSuccess = false;
				}
			}
		}
		return bSuccess;
	}

	/**
	 * Called when the source controller storage is about to be deleted.  Any references to them should be removed.
	 **/
	void CBeesNes::DestroyControllers() {
		for ( auto I = m_vPeripherals.size(); I--; ) {
			if LSN_UNLIKELY( m_vPeripherals[I].get() ) {
				m_vPeripherals[I]->ControllerDetached();
			}
		}
	}

	/**
	 * Updates inputs based off settings. Peripherals are created and buttons are assigned (ApplyInputs() is called).
	 * 
	 * \param _vControllers The registered controllers.
	 * \return Returns true if the peripherals were allocated and buttons assigned.
	 **/
	bool CBeesNes::UpdatePeripherals( const std::vector<lsn::CUsbControllerBase *> &_vControllers ) {
		auto * pioOptions = m_oOptions.ioThisGameInputOptions.bUseGlobal ? &m_oOptions.ioGlobalInputOptions : &m_oOptions.ioThisGameInputOptions;
		try {
			m_vPeripherals.clear();	// Remove existing controllers.
			m_vPeripherals.resize( std::size( pioOptions->ui8Player ) );
			for ( size_t I = 0; I < std::size( pioOptions->ui8Player ); ++I ) {
				switch ( pioOptions->ui8Player[I] ) {
					case LSN_CT_STANDARD : {
						m_vPeripherals[I] = std::make_unique<CStdController>();
						break;
					}
					default : {}
				}
			}
			return ApplyInputs( _vControllers );
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Handles writes to $4016.
	 * 
	 * \param _ui8Value The value being written.  If it is 1, inputs are polled.
	 * \param _bPoll If false, the inputs are not read and the peripherals report that nothing is pressed.
	 **/
	void CBeesNes::Write4016( uint8_t _ui8Value, bool _bPoll ) {
		const bool bFamicom = m_pmSystem == LSN_PM_NTSC_J;
		if ( _ui8Value & 1 ) {
			// Turbo patterns advance by frames.
			const uint64_t ui64Frame = m_psbSystem ? m_psbSystem->GetPpuFrameCount() : 0;
			for ( auto & upThis : m_vPeripherals ) {
				if ( upThis.get() ) { upThis->SetFrame( ui64Frame ); }
			}
			const bool bPlayback = m_impMoviePlayer.IsActive() && m_psbSystem;
			const uint64_t ui64VBlank = bPlayback ? m_psbSystem->GetVBlankCount() : 0;
			for ( size_t I = 0; I < m_vPeripherals.size(); ++I ) {
				if ( m_vPeripherals[I].get() ) { m_vPeripherals[I]->SetPlayback( bPlayback, bPlayback ? m_impMoviePlayer.Buttons( ui64VBlank, I ) : 0 ); }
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
			// Controllers 3 and 4 plug into the expansion port of a Famicom, which is strobed with the same OUT0 signal.
			for ( size_t I = 2; I < m_vPeripherals.size() && I < 4; ++I ) {
				if ( m_vPeripherals[I].get() ) { m_vPeripherals[I]->Write( _ui8Value, _bPoll ); }
			}
		}
		if ( (m_ui8LastOut0 & 1) && !(_ui8Value & 1) && m_impMoviePlayer.IsActive() ) {
			m_impMoviePlayer.Latched();
		}
		m_ui8LastOut0 = _ui8Value;
	}

	/**
	 * Starts playing an input-playback file:  power-cycles the console and sets its RAM first if asked, and starts recording a video if
	 *	asked (the recording stops by itself when the movie ends).  Must be called while the emulation thread is stopped, from the thread
	 *	that calls Render().
	 *
	 * \param _imMovie The movie to play.  It is moved into the player.
	 * \param _imoOptions How to play it.
	 * \param _wsError Receives an error message on failure.
	 * \return Returns true if playback started.  If only the recording failed to start, playback has still started.
	 **/
	bool CBeesNes::StartInputMovie( CInputMovie &&_imMovie, const LSN_INPUT_MOVIE_OPTIONS &_imoOptions, std::wstring &_wsError ) {
		_wsError.clear();
		if ( !m_psbSystem || !m_psbSystem->IsRomLoaded() ) {
			_wsError = LSN_LSTR( LSN_IM_NO_ROM );
			return false;
		}
		StopInputMovie();
		try {
			m_vInputMovieRam = _imoOptions.vCustomPattern;
		}
		catch ( ... ) {
			_wsError = LSN_LSTR( LSN_OUT_OF_MEMORY );
			return false;
		}
		m_rpInputMovieRam = _imoOptions.rpRamPattern;
		try {
			if ( m_vPeripherals.size() < 2 ) { m_vPeripherals.resize( 2 ); }
			for ( size_t I = 0; I < 2; ++I ) {
				if ( !m_vPeripherals[I].get() ) { m_vPeripherals[I] = std::make_unique<CStdController>(); }
			}
		}
		catch ( ... ) {
			_wsError = LSN_LSTR( LSN_OUT_OF_MEMORY );
			return false;
		}

		uint8_t ui8First = 0;
		if ( _imMovie.Frames().size() && _imMovie.CommandDelay() == 0 ) { ui8First = _imMovie.Frames()[0].ui8Commands; }
		const bool bRestart = _imoOptions.bFromPowerOn || (ui8First & (CInputMovie::LSN_C_POWER | CInputMovie::LSN_C_RESET));
		if ( _imoOptions.bFromPowerOn || (ui8First & CInputMovie::LSN_C_POWER) ) {
			if ( !ReloadRomWithoutBatteryFiles() ) {
				_wsError = LSN_LSTR( LSN_IM_E_RELOAD );
				return false;
			}
			m_psbSystem->SetPowerOnAlignment( _imMovie.PowerOnAlignment() );
			PowerCycle();
			SetCpuRam( m_rpInputMovieRam, m_vInputMovieRam );
		}
		else if ( ui8First & CInputMovie::LSN_C_RESET ) {
			ResetRom();
		}
		m_psbSystem->SetPowerOnAlignment( _imMovie.PowerOnAlignment() );
		m_abInputMovieEnded = false;
		m_impMoviePlayer.Start( std::move( _imMovie ), m_psbSystem->GetVBlankCount(), _imoOptions.i32FrameOffset, bRestart );

		if ( _imoOptions.bRecordVideo && !m_veExporter.IsActive() ) {
			if ( !StartVideoExport( _wsError, true ) ) { return true; }
		}
		return true;
	}

	/**
	 * Loads the current ROM again from its file image without loading or saving its battery-backed save, so that the cartridge starts
	 *	blank, as emulators clear it before playing an input-playback file.  The save file on disk is left as it was, and it is not
	 *	written again until a ROM is loaded normally.
	 *
	 * \return Returns true if the ROM was loaded again.
	 **/
	bool CBeesNes::ReloadRomWithoutBatteryFiles() {
		if ( m_vRomImage.empty() ) { return false; }
		std::vector<uint8_t> vRom;
		std::u16string u16Path;
		try {
			vRom = m_vRomImage;
			u16Path = m_u16RomPath;
		}
		catch ( ... ) { return false; }
		m_bLoadRomWithoutBatteryFiles = true;
		const bool bRet = LoadRom( vRom, u16Path, m_pmRomRegion );
		m_bLoadRomWithoutBatteryFiles = false;
		if ( !bRet || !m_psbSystem ) { return false; }
		{
			CMhsXExports::LSN_DEBUG_LOCK dlLock;
			m_psbSystem->ResetState( false );
		}
		return true;
	}

	/**
	 * Stops playing an input-playback file.  The controllers go back to the host's inputs.  A recording started with the movie is not
	 *	stopped; call StopVideoExport() for that (InputMovieOwnsExport() tells whether it was started with the movie).
	 **/
	void CBeesNes::StopInputMovie() {
		m_impMoviePlayer.Stop();
		if ( m_psbSystem ) { m_psbSystem->SetPowerOnAlignment( LSN_POA_DEFAULT ); }
	}

	/**
	 * Called on the emulation thread by the display host at the end of each frame's picture (from its Swap()).  Ends playback at the
	 *	end of the movie and asks the system to stop ticking if a Reset or Power command is due at the next vertical blank.
	 **/
	void CBeesNes::InputMovieFrameEnd() {
		if ( !m_impMoviePlayer.IsActive() || !m_psbSystem ) { return; }
		bool bEnded = false;
		const uint8_t ui8Commands = m_impMoviePlayer.FrameEnd( m_psbSystem->GetVBlankCount(), bEnded );
		if ( bEnded ) {
			m_impMoviePlayer.Stop();
			m_psbSystem->SetPowerOnAlignment( LSN_POA_DEFAULT );
			if ( m_bInputMovieOwnsExport ) { m_aui64InputMovieExportEnd = m_psbSystem->GetPpuFrameCount() + 1; }
			m_abInputMovieEnded = true;
			return;
		}
		if ( ui8Commands ) { m_psbSystem->EndTickEarly(); }
	}

	/**
	 * Called on the emulation thread before each Tick() of the system:  carries out a Reset or Power command found by
	 *	InputMovieFrameEnd().
	 **/
	void CBeesNes::InputMovieTick() {
		if LSN_LIKELY( !m_impMoviePlayer.IsActive() ) { return; }
		const uint8_t ui8Commands = m_impMoviePlayer.TakePending();
		if ( ui8Commands & CInputMovie::LSN_C_POWER ) {
			PowerCycle();
			SetCpuRam( m_rpInputMovieRam, m_vInputMovieRam );
			m_impMoviePlayer.PoweredOn();
		}
		else if ( ui8Commands & CInputMovie::LSN_C_RESET ) {
			ResetRom();
			m_impMoviePlayer.WasReset();
		}
	}

	/**
	 * Sets the CPU's internal RAM to a pattern.
	 *
	 * \param _rpPattern The pattern.
	 * \param _vCustom The bytes of CInputMovie::LSN_RP_CUSTOM.
	 **/
	void CBeesNes::SetCpuRam( CInputMovie::LSN_RAM_PATTERN _rpPattern, const std::vector<uint8_t> &_vCustom ) {
		if ( _rpPattern == CInputMovie::LSN_RP_EMULATOR ) { return; }
		uint8_t ui8Ram[LSN_INTERNAL_RAM];
		CInputMovie::FillRam( ui8Ram, sizeof( ui8Ram ), _rpPattern, _vCustom );
		CSystemBase::CpuBus()->CopyToMemory( ui8Ram, uint32_t( sizeof( ui8Ram ) ), 0 );
	}

	 /**
	  * Handles reads from $4016. Passes off to peripherals to get the return value.
	  * 
	  * \return Returns the value to be returned from reading register $4016.
	  **/
	uint8_t CBeesNes::Read4016() {
		uint8_t ui8Ret = 0;
		if LSN_LIKELY( m_vPeripherals.size() > 0 && m_vPeripherals[0].get() ) {
			ui8Ret = m_vPeripherals[0]->Read();
		}
		if ( m_pmSystem == LSN_PM_NTSC_J ) {
			// Famicom:  the microphone of the second controller is on D2, and controller 3 (on the expansion port) is on D1.
			if ( m_vPeripherals.size() > 1 && m_vPeripherals[1].get() && m_vPeripherals[1]->Microphone() ) { ui8Ret |= 0b00000100; }
			if ( m_vPeripherals.size() > 2 && m_vPeripherals[2].get() ) { ui8Ret |= uint8_t( (m_vPeripherals[2]->Read() & 1) << 1 ); }
		}
		return ui8Ret;
	}

	/**
	  * Handles reads from $4017. Passes off to peripherals to get the return value.
	  * 
	  * \return Returns the value to be returned from reading register $4017.
	  **/
	uint8_t CBeesNes::Read4017() {
		uint8_t ui8Ret = 0;
		if ( m_vPeripherals.size() > 1 && m_vPeripherals[1].get() ) {
			ui8Ret = m_vPeripherals[1]->Read();
		}
		if ( m_pmSystem == LSN_PM_NTSC_J ) {
			// Famicom:  controller 4 (on the expansion port) is on D1.
			if ( m_vPeripherals.size() > 3 && m_vPeripherals[3].get() ) { ui8Ret |= uint8_t( (m_vPeripherals[3]->Read() & 1) << 1 ); }
		}
		return ui8Ret;
	}

	/**
	 * Applies the current audio options.
	 **/
	void CBeesNes::ApplyAudioOptions() {
		LSN_AUDIO_OPTIONS & aoOptions = Options().aoThisGameAudioOptions.bUseGlobal ? Options().aoGlobalAudioOptions : Options().aoThisGameAudioOptions;
		CAudio::SetOutputSettings( aoOptions );
		if ( m_psbSystem ) {
			Options().stfStreamOptionsOutCapture.ui32Hz = aoOptions.ui32OutputHz;
			Options().stfStreamOptionsRaw.ui32Hz = uint32_t( std::ceil( m_psbSystem->GetApuHz() ) );
			Options().stfStreamOptionsOutCapture.wsMetaPath = Options().stfStreamOptionsOutCapture.wsPath + L".txt";
			Options().stfStreamOptionsRaw.wsMetaPath = Options().stfStreamOptionsRaw.wsPath + L".txt";

			auto pfTmp = Options().stfStreamOptionsOutCapture.pfMetaFunc;
			Options().stfStreamOptionsOutCapture.pfMetaFunc = nullptr;
			Options().stfStreamOptionsOutCapture.pfMetaThreadFunc = nullptr;
			//m_psbSystem->SetMetaDataStreamParms( Options().stfStreamOptionsOutCapture.pvMetaParm, Options().stfStreamOptionsOutCapture.pfMetaFunc, pfTmp, Options().stfStreamOptionsOutCapture.pfMetaThreadFunc );
			m_psbSystem->SetMetaDataStreamParms( Options().stfStreamOptionsRaw.pvMetaParm, pfTmp, Options().stfStreamOptionsRaw.pfMetaFunc, Options().stfStreamOptionsRaw.pfMetaThreadFunc );
			m_psbSystem->SetAudioOptions( aoOptions );
			m_psbSystem->SetInBackground( m_bInBackground );
			SetStreamToFileOptions<true>( Options().stfStreamOptionsRaw );
			SetStreamToFileOptions<false>( Options().stfStreamOptionsOutCapture );

			m_psbSystem->SetRawStream( Options().stfStreamOptionsRaw.bEnabled ? &m_wfRawStream : nullptr );
			m_psbSystem->SetOutStream( Options().stfStreamOptionsOutCapture.bEnabled ? &m_wfOutStream : nullptr );
		}

		if ( m_u16PerGameSettings.size() ) {
			SavePerGameSettings( m_u16PerGameSettings );
		}
	}

	/**
	 * Gets the default folder for cheats.
	 * 
	 * \return Returns the default folder where default cheats can be found.
	 **/
	std::wstring CBeesNes::DefaultCheatsFolder() {
		if ( !m_pResourceFolder.empty() ) { return (m_pResourceFolder / L"Cheats" / L"").wstring(); }
#if defined( _WIN32 )
		std::wstring wsBuffer;
		const DWORD dwSize = 0xFFFF;
		wsBuffer.resize( dwSize + 1 );
		::GetModuleFileNameW( NULL, wsBuffer.data(), dwSize );
		PWSTR pwsEnd = std::wcsrchr( wsBuffer.data(), L'\\' ) + 1;
		std::wstring wsRoot = wsBuffer.substr( 0, pwsEnd - wsBuffer.data() );
		return wsRoot + L"Cheats\\";
#else
		char szBuffer[PATH_MAX];
		std::string sPathStr;

#if defined( __APPLE__ )
		uint32_t uiSize = sizeof( szBuffer );
		if ( ::_NSGetExecutablePath( szBuffer, &uiSize ) == 0 ) {
			char szRealPath[PATH_MAX];
			if ( ::realpath( szBuffer, szRealPath ) != nullptr ) {
				sPathStr = szRealPath;
			}
			else {
				sPathStr = szBuffer;
			}
		}
#elif defined( __linux__ )
		ssize_t sLen = ::readlink( "/proc/self/exe", szBuffer, sizeof( szBuffer ) - 1 );
		if ( sLen != -1 ) {
			szBuffer[sLen] = '\0';
			sPathStr = szBuffer;
		}
#endif

		size_t stPos = sPathStr.find_last_of( '/' );
		std::string sDir = ( stPos != std::string::npos ) ? sPathStr.substr( 0, stPos + 1 ) : "";
		sDir += "Cheats/";

		return std::wstring( sDir.begin(), sDir.end() );
#endif
	}

	/**
	 * Gets the folder for turbo patterns (Turbo next to the executable, or Presets/Turbo in the data folder).
	 * 
	 * \return Returns the folder in which turbo-pattern presets are saved, with a trailing separator.
	 **/
	std::wstring CBeesNes::DefaultTurboFolder() {
		if ( !m_pDataFolder.empty() ) { return (PresetsFolder() / L"Turbo" / L"").wstring(); }
#if defined( _WIN32 )
		std::wstring wsBuffer;
		const DWORD dwSize = 0xFFFF;
		wsBuffer.resize( dwSize + 1 );
		::GetModuleFileNameW( NULL, wsBuffer.data(), dwSize );
		PWSTR pwsEnd = std::wcsrchr( wsBuffer.data(), L'\\' ) + 1;
		std::wstring wsRoot = wsBuffer.substr( 0, pwsEnd - wsBuffer.data() );
		return wsRoot + L"Turbo\\";
#else
		char szBuffer[PATH_MAX];
		std::string sPathStr;

#if defined( __APPLE__ )
		uint32_t uiSize = sizeof( szBuffer );
		if ( ::_NSGetExecutablePath( szBuffer, &uiSize ) == 0 ) {
			char szRealPath[PATH_MAX];
			if ( ::realpath( szBuffer, szRealPath ) != nullptr ) {
				sPathStr = szRealPath;
			}
			else {
				sPathStr = szBuffer;
			}
		}
#elif defined( __linux__ )
		ssize_t sLen = ::readlink( "/proc/self/exe", szBuffer, sizeof( szBuffer ) - 1 );
		if ( sLen != -1 ) {
			szBuffer[sLen] = '\0';
			sPathStr = szBuffer;
		}
#endif

		size_t stPos = sPathStr.find_last_of( '/' );
		std::string sDir = ( stPos != std::string::npos ) ? sPathStr.substr( 0, stPos + 1 ) : "";
		sDir += "Turbo/";

		return std::wstring( sDir.begin(), sDir.end() );
#endif
	}

	/**
	 * Applies the current palette.
	 * 
	 * \return Returns true if a palette was opened.
	 **/
	bool CBeesNes::ApplyPaletteOptions() {
		const LSN_PALETTE_OPTIONS * ppoOptions = Options().poThisGamePalette[m_pmSystem].bUseGlobal ? &Options().poGlobalPalettes[m_pmSystem] : &Options().poThisGamePalette[m_pmSystem];

		if ( m_psbSystem ) {
			std::wstring wsPath = ppoOptions->wsPath;
			if ( wsPath.empty() || !m_npPalette.LoadFromFile( wsPath ) ) {
				wsPath.clear();
				switch ( m_pmSystem ) {
					case LSN_PM_NTSC_M : {}				LSN_FALLTHROUGH
					case LSN_PM_NTSC_J : {
						wsPath = DefaultNtscPalette();
						//wsPath = DefaultPaletteFolder() + L"SonyCXA2060BS_JP.pal";
						break;
					}
					case LSN_PM_PAL : {
						wsPath = DefaultPalPalette();
						break;
					}
					case LSN_PM_DENDY : {
						wsPath = DefaultPalPalette();
						break;
					}
					case LSN_PM_PALM : {
						wsPath = DefaultPalPalette();
						break;
					}
					case LSN_PM_PALN : {
						wsPath = DefaultPalPalette();
						break;
					}
				}
				if ( wsPath.empty() || !m_npPalette.LoadFromFile( wsPath ) ) {
					// If this is a per-game option, try the global option.
					if ( !Options().poThisGamePalette[m_pmSystem].bUseGlobal ) {
						ppoOptions = &Options().poGlobalPalettes[m_pmSystem];
						wsPath = ppoOptions->wsPath;
						if ( wsPath.empty() || !m_npPalette.LoadFromFile( wsPath ) ) {
							// Defaults were already attempted.  Nothing we can do.
							return false;
						}
					}
					else { return false; }
				}
			}
			// Success path.  Put the palette where it needs to go.
			std::memcpy( m_gCrtGamma, ppoOptions->gCrtGamma, sizeof( m_gCrtGamma ) );
			// The monitor's gamma curve is a host-display setting (LSN_PALETTE_OPTIONS::gMonitorGamma is no longer used).
			m_gMonitorGamma = m_oOptions.hdoHostDisplay.dsDisplay.gGamma;

			// The CRT gamma curve, the CRT color space, and the monitor gamma curve are baked into the software palette.
			lsn::LSN_PALETTE * ppPal = m_psbSystem->Palette();
			bool bRet = true;
			if ( ppPal ) {
				CNesPalette::PaletteF64 pBaked = BakedPalette( true );
				if ( pBaked.size() != 512 ) { bRet = false; }
				else {
					for ( size_t I = 0; I < 512; ++I ) {
						ppPal->uVals[I].sRgb.ui8R = uint8_t( std::round( std::clamp( pBaked[I].x[2], 0.0, 1.0 ) * 255.0 ) );
						ppPal->uVals[I].sRgb.ui8G = uint8_t( std::round( std::clamp( pBaked[I].x[1], 0.0, 1.0 ) * 255.0 ) );
						ppPal->uVals[I].sRgb.ui8B = uint8_t( std::round( std::clamp( pBaked[I].x[0], 0.0, 1.0 ) * 255.0 ) );
					}
				}
			}
			// The GPU palette filters get the same palette in linear light.
			UpdateGpuPalette();

			return bRet;
		}
		return false;
	}

	/**
	 * Gets the loaded palette with the CRT gamma curve (and its CRT1 parameters), the CRT color space, and (optionally) the monitor
	 *	gamma curve baked in, so that the palette filters need no gamma or color-space pass at run time.
	 * 
	 * \param _bEncode If true, the colors are encoded with the monitor gamma curve (for the software palette); otherwise they are
	 *	left in linear light (for the GPU palette filters, which encode them at the end of their pipelines).
	 * \return Returns the 512 colors of the palette in the color space of the monitor, or an empty vector if no palette is loaded.
	 **/
	CNesPalette::PaletteF64 CBeesNes::BakedPalette( bool _bEncode ) {
		const LSN_PPU_METRICS pmRegion = size_t( m_pmSystem ) < LSN_PM_CONSOLE_TOTAL ? m_pmSystem : LSN_PM_NTSC_M;
		return BakePalette( m_npPalette, m_gCrtGamma[pmRegion], FilterOptions( pmRegion ).gfoPalette, m_oOptions.hdoHostDisplay.dsDisplay, _bEncode );
	}

	/**
	 * Gets a palette with a CRT gamma curve (and its CRT1 parameters), a CRT color space, and (optionally) a monitor gamma curve baked in.
	 * 
	 * \param _npPalette The loaded palette.  Its CRT1 parameters are set from _gfoPalette.
	 * \param _gCrtGamma The CRT gamma curve of the palette.
	 * \param _gfoPalette The palette-filter settings (the CRT color space and the CRT1 parameters).
	 * \param _dsDisplay The settings of the monitor.
	 * \param _bEncode If true, the colors are encoded with the monitor gamma curve; otherwise they are left in linear light.
	 * \return Returns the 512 colors of the palette in the color space of the monitor, or an empty vector if no palette is loaded.
	 **/
	CNesPalette::PaletteF64 CBeesNes::BakePalette( CNesPalette &_npPalette, CNesPalette::LSN_GAMMA _gCrtGamma, const LSN_GPU_FILTER_OPTIONS &_gfoPalette,
		const CColorSpace::LSN_DISPLAY_SETTINGS &_dsDisplay, bool _bEncode ) {
		const CNesPalette::PaletteF64 & pSrc = _npPalette.Palette();
		if ( pSrc.empty() ) { return CNesPalette::PaletteF64(); }

		// From the CRT's color space to the monitor's.
		const CColorSpace::LSN_COLOR_MATRIX cmMatrix = CColorSpace::ConversionMatrix( _gfoPalette.cspColorSpace, _dsDisplay.cspColorSpace, _dsDisplay.waWhiteAdaptation );
		float fLuma[3];
		CColorSpace::LuminanceCoefficients( _dsDisplay.cspColorSpace, fLuma );
		// Automatic means sRGB for the monitor (as in CColorSpace::OutputTransformStatement()).
		const CNesPalette::LSN_GAMMA gMonitor = CColorSpace::IsMonitorGamma( _dsDisplay.gGamma ) ? _dsDisplay.gGamma : CNesPalette::LSN_G_sRGB;
		// The CRT1 curve's parameters come from the palette filter's settings.
		_npPalette.SetCrt1Parms( _gfoPalette.fCrt1White, _gfoPalette.fCrt1Brightness );

		CNesPalette::PaletteF64 vRet;
		try {
			vRet.resize( 512 );
			for ( size_t I = 0; I < 512; ++I ) {
				// The CRT gamma curve (to linear light).
				CNesPalette::Float64_3 fColor = _npPalette.UpdateEntry( pSrc[I%pSrc.size()], _gCrtGamma, CNesPalette::LSN_G_NONE );
				// The color space (and gamut mapping).
				CColorSpace::ConvertLinear( cmMatrix, fLuma, _dsDisplay.gmGamutMapping, fColor.x );
				if ( _bEncode ) {
					// The monitor's gamma curve.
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
	 * Gets the default folder for palettes.
	 * 
	 * \return Returns the default folder where default palettes can be found.
	 **/
	std::wstring CBeesNes::DefaultPaletteFolder() {
		if ( !m_pResourceFolder.empty() ) { return (m_pResourceFolder / L"Palettes" / L"").wstring(); }
#if defined( _WIN32 )
		std::wstring wsBuffer;
		const DWORD dwSize = 0xFFFF;
		wsBuffer.resize( dwSize + 1 );
		::GetModuleFileNameW( NULL, wsBuffer.data(), dwSize );
		PWSTR pwsEnd = std::wcsrchr( wsBuffer.data(), L'\\' ) + 1;
		std::wstring wsRoot = wsBuffer.substr( 0, pwsEnd - wsBuffer.data() );
		return wsRoot + L"Palettes\\";
#else
		char szBuffer[PATH_MAX];
		std::string sPathStr;

#if defined( __APPLE__ )
		uint32_t uiSize = sizeof( szBuffer );
		if ( ::_NSGetExecutablePath( szBuffer, &uiSize ) == 0 ) {
			char szRealPath[PATH_MAX];
			if ( ::realpath( szBuffer, szRealPath ) != nullptr ) {
				sPathStr = szRealPath;
			}
			else {
				sPathStr = szBuffer;
			}
		}
#elif defined( __linux__ )
		ssize_t sLen = ::readlink( "/proc/self/exe", szBuffer, sizeof( szBuffer ) - 1 );
		if ( sLen != -1 ) {
			szBuffer[sLen] = '\0';
			sPathStr = szBuffer;
		}
#endif

		size_t stPos = sPathStr.find_last_of( '/' );
		std::string sDir = ( stPos != std::string::npos ) ? sPathStr.substr( 0, stPos + 1 ) : "";
		sDir += "Palettes/";

		return std::wstring( sDir.begin(), sDir.end() );
#endif
	}

	/**
	 * Gets the default folder for exported movies.
	 * 
	 * \return Returns the default folder into which movies are exported.
	 **/
	std::wstring CBeesNes::DefaultMoviesFolder() {
		return OutputFolder( L"Movies", L"Movies/BeesNES", L"Videos/BeesNES" );
	}

	/**
	 * Gets the folder for screenshots:  Screenshots next to the executable on Windows, ~/Pictures/BeesNES/Screenshots on macOS and Linux.
	 * 
	 * \return Returns the folder into which screenshots are saved, including the trailing separator.
	 **/
	std::wstring CBeesNes::DefaultScreenshotsFolder() {
		return OutputFolder( L"Screenshots", L"Pictures/BeesNES/Screenshots", L"Pictures/BeesNES/Screenshots" );
	}

	/**
	 * Gets one of the folders into which the emulator saves files, creating it if it does not exist yet (so that it can be opened in
	 *	Explorer/Finder before anything has been saved).
	 * 
	 * \param _ofFolder The folder to get.
	 * \return Returns the folder, including the trailing separator, or an empty string if it could not be created.
	 **/
	std::wstring CBeesNes::PrepareOutputFolder( LSN_OUTPUT_FOLDER _ofFolder ) const {
		try {
			std::wstring wsFolder;
			switch ( _ofFolder ) {
				case LSN_OF_MOVIES : { wsFolder = MovieFolder(); break; }
				case LSN_OF_SCREENSHOTS : { wsFolder = DefaultScreenshotsFolder(); break; }
				case LSN_OF_SIGNALS : { wsFolder = DefaultSignalsFolder(); break; }
				case LSN_OF_DATA : { wsFolder = m_wsFolder; break; }
				default : { return std::wstring(); }
			}
			if ( wsFolder.empty() ) { return std::wstring(); }
			std::error_code ecErr;
			const std::filesystem::path pFolder( wsFolder );
			std::filesystem::create_directories( pFolder, ecErr );
			if ( !std::filesystem::is_directory( pFolder, ecErr ) ) { return std::wstring(); }
			return wsFolder;
		}
		catch ( ... ) { return std::wstring(); }
	}

	/**
	 * Gets the folder for exported PPU signals:  Signals next to the executable on Windows, ~/Documents/BeesNES/Signals on macOS and Linux.
	 * 
	 * \return Returns the folder into which PPU signals are exported, including the trailing separator.
	 **/
	std::wstring CBeesNes::DefaultSignalsFolder() {
		return OutputFolder( L"Signals", L"Documents/BeesNES/Signals", L"Documents/BeesNES/Signals" );
	}

	/**
	 * Gets a folder for files made by the emulator:  a folder next to the executable on Windows, or a folder in the home folder on macOS
	 *	and Linux.
	 * 
	 * \param _pwcWindows The name of the folder next to the executable (Windows).
	 * \param _pwcMac The path of the folder relative to the home folder (macOS).
	 * \param _pwcLinux The path of the folder relative to the home folder (Linux).
	 * \return Returns the folder, including the trailing separator, or an empty string on failure.
	 **/
	std::wstring CBeesNes::OutputFolder( const wchar_t * _pwcWindows, const wchar_t * _pwcMac, const wchar_t * _pwcLinux ) {
#if defined( _WIN32 )
		static_cast<void>(_pwcMac);
		static_cast<void>(_pwcLinux);
		try {
			std::wstring wsBuffer;
			const DWORD dwSize = 0xFFFF;
			wsBuffer.resize( dwSize + 1 );
			::GetModuleFileNameW( NULL, wsBuffer.data(), dwSize );
			PWSTR pwsEnd = std::wcsrchr( wsBuffer.data(), L'\\' ) + 1;
			std::wstring wsRoot = wsBuffer.substr( 0, pwsEnd - wsBuffer.data() );
			return wsRoot + _pwcWindows + L"\\";
		}
		catch ( ... ) { return std::wstring(); }
#else
		static_cast<void>(_pwcWindows);
		try {
			std::filesystem::path pHome;
			if ( const char * pcHome = std::getenv( "HOME" ) ) { pHome = std::filesystem::path( std::u8string( reinterpret_cast<const char8_t *>(pcHome) ) ); }
			if ( pHome.empty() ) { pHome = std::filesystem::temp_directory_path(); }
#if defined( __APPLE__ )
			static_cast<void>(_pwcLinux);
			return (pHome / _pwcMac / L"").wstring();
#else
			static_cast<void>(_pwcMac);
			return (pHome / _pwcLinux / L"").wstring();
#endif	// #if defined( __APPLE__ )
		}
		catch ( ... ) { return std::wstring(); }
#endif	// #if defined( _WIN32 )
	}

	/**
	 * Gets the folder into which movies are exported:  the folder set in the video-export options, or the default Movies folder if none
	 *	is set.
	 * 
	 * \return Returns the movie folder, including the trailing separator.
	 **/
	std::wstring CBeesNes::MovieFolder() const {
		const std::wstring &wsFolder = m_oOptions.veoVideoExport.wsOutputFolder;
		if ( wsFolder.empty() ) { return DefaultMoviesFolder(); }
		wchar_t wcLast = wsFolder.back();
		if ( wcLast == L'\\' || wcLast == L'/' ) { return wsFolder; }
#if defined( _WIN32 )
		return wsFolder + L"\\";
#else
		return wsFolder + L"/";
#endif	// #if defined( _WIN32 )
	}

	/**
	 * Gets the frame rate of the current console.
	 * 
	 * \return Returns the frame rate of the current console as a fraction.
	 **/
	CVideoExporter::LSN_RATE CBeesNes::ConsoleFrameRate() const {
		return CVideoExporter::RegionFrameRate( m_pmSystem );
	}

	/**
	 * Generates a movie file name from the current local date and time, in the form BeesNES_DD-MM-YYYY_HH-MM-SS.  The name has no
	 *	folder and no extension.
	 * 
	 * \return Returns the generated movie file name.
	 **/
	std::wstring CBeesNes::MovieFileName() const {
		std::time_t tNow = std::time( nullptr );
		std::tm tLocal = {};
#if defined( _WIN32 )
		::localtime_s( &tLocal, &tNow );
#else
		::localtime_r( &tNow, &tLocal );
#endif	// #if defined( _WIN32 )

		wchar_t wszName[64];
		std::swprintf( wszName, std::size( wszName ), L"BeesNES_%02d-%02d-%04d_%02d-%02d-%02d",
			tLocal.tm_mday, tLocal.tm_mon + 1, tLocal.tm_year + 1900,
			tLocal.tm_hour, tLocal.tm_min, tLocal.tm_sec );
		return std::wstring( wszName );
	}

	/**
	 * Prepares the path to which to export a new movie.  The output folder of the current export (see MovieFolder()) is created if it
	 *	does not exist, and the returned path (folder, MovieFileName(), and the extension of the current export's video format) names a
	 *	file that does not yet exist.  Called on the emulation thread, so it uses only the copies of the options made when exporting started.
	 * 
	 * \return Returns the full path of the new movie file or an empty string if the output folder could not be created.
	 **/
	std::wstring CBeesNes::PrepareMoviePath() const {
		const LSN_VIDEO_FORMAT_DATA * pvfdData = CVideoFormat::Data( m_vfExportFormat );
		if ( !pvfdData ) { pvfdData = CVideoFormat::Data( LSN_VF_H264 ); }

		const std::wstring &wsFolder = m_wsExportFolder;
		if ( wsFolder.empty() ) { return std::wstring(); }
		std::error_code ecErr;
		std::filesystem::create_directories( std::filesystem::path( wsFolder ), ecErr );
		if ( !std::filesystem::is_directory( std::filesystem::path( wsFolder ), ecErr ) ) { return std::wstring(); }

		// Two recordings started within the same second get a suffix.
		std::wstring wsBase = wsFolder + MovieFileName();
		std::wstring wsPath = wsBase + (*pvfdData).pwcFileExtension;
		for ( uint32_t I = 2; std::filesystem::exists( std::filesystem::path( wsPath ), ecErr ) && I < 1000; ++I ) {
			wsPath = wsBase + L"_" + std::to_wstring( I ) + (*pvfdData).pwcFileExtension;
		}
		return wsPath;
	}

	/**
	 * Starts exporting a movie with the current video-export options:  checks FFmpeg and the selected format, starts capturing
	 *	rendered frames, and starts receiving the APU's output samples.  Must be called while the emulation thread is stopped, from the
	 *	thread that calls Render().
	 * 
	 * \param _wsError Receives an error message on failure.
	 * \return Returns true if exporting started.
	 **/
	bool CBeesNes::StartVideoExport( std::wstring &_wsError, bool _bForInputMovie ) {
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
		m_bExportVideoStarted = false;
		if ( _bForInputMovie ) {
			m_scExportStart = LSN_VIDEO_EXPORT_OPTIONS::LSN_VSC_NONE;
			m_ecExportEnd = LSN_VIDEO_EXPORT_OPTIONS::LSN_VEC_NONE;
		}
		m_abExportStarted = m_scExportStart == LSN_VIDEO_EXPORT_OPTIONS::LSN_VSC_NONE;
		m_abExportEndReached = false;
		m_aui64InputMovieExportEnd = ~0ULL;
		m_bInputMovieOwnsExport = _bForInputMovie;

		if ( !m_veExporter.Start( veoOptions, CVideoExporter::RegionFrameRate( m_pmSystem ), AudioOutputHz(),
			ExportMoviePath, this, _wsError ) ) { return false; }
		m_aui64ExportSwapId = 0;
		m_aui64ExportDoneId = 0;
		m_ui64ExportRenderedId = 0;
		m_bExportRenderPending = false;
		m_ui32ExportMissedCaptures = 0;
		m_ui64ExportDroppedFrames = 0;
		m_ui64ExportFirstDropped = 0;
		m_abExportAbort = false;
		SetVideoCapture( true );
		m_ui64ExportLastCapture = m_cbVideoCapture.ui64Captures;
		m_ui64ExportLastPpuFrame = ~0ULL;
		AttachExportApu( true );
		return true;
	}

	/**
	 * Stops exporting a movie and waits for FFmpeg to finish the file.  Must be called while the emulation thread is stopped, from the
	 *	thread that calls Render().
	 * 
	 * \param _wsError Receives an error message on failure (including an earlier failure that ended the export).
	 * \return Returns true if every movie file was finished without error.
	 **/
	bool CBeesNes::StopVideoExport( std::wstring &_wsError ) {
		_wsError.clear();
		if ( !m_veExporter.IsActive() ) { return true; }
		AttachExportApu( false );
		// GPU captures can arrive a frame late; get the last rendered frame before capturing stops.
		if ( m_cfartCurFilterAndTargets.pfbPrevFilter && m_cfartCurFilterAndTargets.pfbPrevFilter->IsGpuFilter() ) {
			static_cast<CGpuFilterBase *>(m_cfartCurFilterAndTargets.pfbPrevFilter)->FlushCapture();
			ExportLatestCapture();
		}
		SetVideoCapture( false );
		m_bExportRenderPending = false;
		bool bRet = m_veExporter.Stop( _wsError );
		if ( bRet && m_ui64ExportDroppedFrames ) {
			// Should never happen; if it does, say so rather than leave a gap in the movie unnoticed.
			_wsError = std::format( LSN_LSTR( LSN_VE_FRAMES_DROPPED ), m_ui64ExportDroppedFrames, m_ui64ExportFirstDropped );
		}
		return bRet;
	}

	/**
	 * Determines whether the emulation thread is waiting for a frame to be rendered so that it can be exported.
	 * 
	 * \return Returns true if exporting and a swapped frame has not yet been rendered.
	 **/
	bool CBeesNes::ExportFramePending() const {
		return m_veExporter.IsActive() && !m_veExporter.Failed() && m_aui64ExportDoneId < m_aui64ExportSwapId;
	}

	/**
	 * Gives the most recently captured frame to the exporter if it is new, and keeps track of any PPU frames that were never captured.
	 * 
	 * \return Returns true if a new capture was found.
	 **/
	bool CBeesNes::ExportLatestCapture() {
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
			m_bExportVideoStarted = true;
			++m_ui64ExportSubmitted;
			if ( m_ecExportEnd == LSN_VIDEO_EXPORT_OPTIONS::LSN_VEC_DURATION && m_ui64ExportSubmitted >= m_ui64ExportDurationFrames ) {
				m_abExportEndReached = true;
			}
		}
		return true;
	}

	/**
	 * Saves the most recently captured frame as a screenshot on a background thread once a new frame has been captured since the
	 *	screenshot was requested (a late GPU capture is read at once).  Gives up if nothing is captured after many calls.  Call on the
	 *	rendering thread after each Render() and anything that follows it (such as CDx9FilterBase::CaptureBackBuffer() or
	 *	CVulkanFilterBase::Present()), inside the same critical section/mutex as Render().
	 **/
	void CBeesNes::FinishScreenshot() {
		if ( !m_bScreenshotPending ) { return; }
		CFilterBase * pfbFilter = m_cfartCurFilterAndTargets.pfbPrevFilter;
		if ( m_cbVideoCapture.ui64Captures == m_ui64ScreenshotCaptures && pfbFilter && pfbFilter->IsGpuFilter() ) {
			static_cast<CGpuFilterBase *>(pfbFilter)->FlushCapture();
		}
		if ( m_cbVideoCapture.ui64Captures == m_ui64ScreenshotCaptures || !m_cbVideoCapture.Valid() ) {
			if ( ++m_ui32ScreenshotWaits >= 120 ) { m_bScreenshotPending = false; }
			return;
		}
		m_bScreenshotPending = false;

		LSN_CAPTURE_BUFFER cbFrame;
		std::wstring wsFolder, wsName;
		try {
			if ( m_bCaptureVideo ) { cbFrame = m_cbVideoCapture; }
			else { cbFrame = std::move( m_cbVideoCapture ); }
			wsFolder = DefaultScreenshotsFolder();
			wsName = MovieFileName();
		}
		catch ( ... ) { return; }
		if ( wsFolder.empty() ) { return; }
		const CScreenshot::LSN_COLOR_INFO ciColor = CScreenshot::ColorInfo( m_dsScreenshot, m_bScreenshotGpu, cbFrame.cfFormat );

		if ( m_tScreenshot.joinable() ) { m_tScreenshot.join(); }
		try {
			m_tScreenshot = std::thread( []( LSN_CAPTURE_BUFFER _cbFrame, CScreenshot::LSN_COLOR_INFO _ciColor, std::wstring _wsFolder, std::wstring _wsName ) {
				try {
					std::error_code ecErr;
					const std::filesystem::path pFolder( _wsFolder );
					std::filesystem::create_directories( pFolder, ecErr );
					if ( !std::filesystem::is_directory( pFolder, ecErr ) ) { return; }
					std::filesystem::path pPath = pFolder / (_wsName + L".png");
					for ( uint32_t I = 2; std::filesystem::exists( pPath, ecErr ) && I < 1000; ++I ) {
						pPath = pFolder / (_wsName + L"_" + std::to_wstring( I ) + L".png");
					}
					CScreenshot::SavePng( pPath, _cbFrame, _ciColor );
				}
				catch ( ... ) {}
			}, std::move( cbFrame ), ciColor, std::move( wsFolder ), std::move( wsName ) );
		}
		catch ( ... ) {}
	}

	/**
	 * Exports the composite video signal of the last complete frame (every dot, including sync, blanking, color burst, and borders) to
	 *	the Signals folder (see DefaultSignalsFolder()) on a background thread:  a .u16 file for cvbs-decode, a .f32 file with the exact
	 *	levels, and a .json file describing them.  Can be called from any thread.
	 * 
	 * \return Returns false if no ROM is loaded or fewer than 2 frames have been emulated since the last reset.
	 **/
	bool CBeesNes::ExportPpuSignal() {
		if ( !m_psbSystem || !m_psbSystem->IsRomLoaded() || !m_psbSystem->GetDisplayClient() ) { return false; }
		const CPpuBase * ppbPpu = m_psbSystem->GetPpuBase();
		if ( !ppbPpu ) { return false; }
		const LSN_PPU_METRICS pmRegion = GetCurPpuRegion();
		CPpuBase::LSN_DOT_FRAME dfPrevious, dfLast;
		if ( !ppbPpu->CopyDotFrames( dfPrevious, dfLast ) ) { return false; }
		std::wstring wsFolder, wsName;
		try {
			wsFolder = DefaultSignalsFolder();
			const char * pcRegion = CPpuSignalExport::RegionName( pmRegion );
			wsName = MovieFileName() + L"_" + std::wstring( pcRegion, pcRegion + std::strlen( pcRegion ) );
		}
		catch ( ... ) { return false; }
		if ( wsFolder.empty() ) { return false; }

		std::lock_guard<std::mutex> lgLock( m_mSignalExport );
		if ( m_tSignalExport.joinable() ) { m_tSignalExport.join(); }
		try {
			m_tSignalExport = std::thread( []( LSN_PPU_METRICS _pmRegion, CPpuBase::LSN_DOT_FRAME _dfPrevious, CPpuBase::LSN_DOT_FRAME _dfLast,
				std::wstring _wsFolder, std::wstring _wsName ) {
				try {
					CPpuSignalExport::LSN_SIGNAL sSignal;
					if ( !CPpuSignalExport::Generate( _pmRegion, _dfPrevious, _dfLast, sSignal ) ) { return; }
					const std::filesystem::path pFolder( _wsFolder );
					std::error_code ecErr;
					std::wstring wsName = _wsName;
					for ( uint32_t I = 2; std::filesystem::exists( pFolder / (wsName + L".json"), ecErr ) && I < 1000; ++I ) {
						wsName = _wsName + L"_" + std::to_wstring( I );
					}
					CPpuSignalExport::Save( pFolder, wsName, sSignal );
				}
				catch ( ... ) {}
			}, pmRegion, std::move( dfPrevious ), std::move( dfLast ), std::move( wsFolder ), std::move( wsName ) );
		}
		catch ( ... ) { return false; }
		return true;
	}

	/**
	 * Determines whether a captured frame belongs in the movie according to the start and end conditions.  Called on the rendering
	 *	thread for each new captured frame.  Sets m_abExportEndReached once the end frame is reached.
	 * 
	 * \param _ui64Frame The PPU frame that was captured.
	 * \return Returns true if the frame is to be exported.
	 **/
	bool CBeesNes::ExportFrameWanted( uint64_t _ui64Frame ) {
		if ( m_abExportEndReached ) { return false; }
		if ( _ui64Frame >= m_aui64InputMovieExportEnd ) {
			m_abExportEndReached = true;
			return false;
		}
		if ( !m_bExportVideoStarted ) {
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
	 * Called on the emulation thread at the end of each frame (before the frame is swapped) while exporting.  Waits until the previous
	 *	frame has been rendered and captured (so that no frame is ever skipped), then passes the captured frames and audio to FFmpeg,
	 *	waiting if FFmpeg is behind.
	 * 
	 * \return Returns false if the export has failed or its end condition has been met; call StopVideoExport() (from the rendering
	 *	thread) to finish it and get any error.
	 **/
	bool CBeesNes::VideoExportFrameBoundary() {
		if ( !m_veExporter.IsActive() ) { return true; }
		if ( m_veExporter.Failed() ) { return false; }

		// Normally the renderer only shows the newest frame, skipping any that were replaced before it got to them.  While exporting, each
		//	frame must be rendered (and captured) before the next one replaces it, so the emulation waits here instead.
		{
			// A draw that could not render (no swap chain while the window changes size or goes full-screen, a lost device, a filter
			//	switching APIs) is asked for again; if the frame still cannot be rendered, it is given up on (the gap is reported when
			//	the recording stops) rather than freezing the emulator.
			constexpr auto aRetry = std::chrono::milliseconds( 50 );
			constexpr auto aGiveUp = std::chrono::seconds( 10 );		// Long enough for a new filter to compile its shaders.
			auto aStart = std::chrono::steady_clock::now();
			auto aLastRequest = aStart;
			std::unique_lock<std::mutex> ulLock( m_mExportWait );
			while ( m_aui64ExportDoneId < m_aui64ExportSwapId && !m_abExportAbort ) {
				m_cvExportWait.wait_for( ulLock, std::chrono::milliseconds( 10 ) );
				auto aNow = std::chrono::steady_clock::now();
				if ( aNow - aStart >= aGiveUp ) { break; }
				if ( m_pfExportRedraw && aNow - aLastRequest >= aRetry ) {
					aLastRequest = aNow;
					ulLock.unlock();
					m_pfExportRedraw( m_pvExportRedrawParm );
					ulLock.lock();
				}
			}
		}

		// The system (and so the APU) changes when a ROM for another region is loaded.
		if ( m_psbSystem && m_psbSystem->GetApu() != m_pabExportApu ) { AttachExportApu( true ); }

		if ( !m_veExporter.FrameBoundary( CVideoExporter::RegionFrameRate( m_pmSystem ), AudioOutputHz() ) ) {
			// Stop collecting samples; the rendering thread reports the error and stops the export.
			AttachExportApu( false );
			return false;
		}

		if ( !m_abExportStarted ) {
			// Waiting for the start frame.  The frame that just ended is the one about to be swapped and rendered.
			if ( GetDisplayClient() && GetDisplayClient()->FrameCount() >= m_ui64ExportStartFrame ) {
				m_abExportStarted = true;
			}
			else {
				// Its audio is not part of the movie.
				m_veExporter.DiscardStagedAudio();
			}
		}
		if ( m_abExportEndReached ) {
			// The end condition was met:  stop collecting samples; the rendering thread stops the export.
			AttachExportApu( false );
			return false;
		}
		return true;
	}

	/**
	 * Called on the rendering thread after each Render() (and after any capture that follows it, such as
	 *	CDx9FilterBase::CaptureBackBuffer()).  Passes the newly captured frame to the exporter and lets the emulation thread continue.
	 **/
	void CBeesNes::FinishRenderedFrame() {
		if ( !m_bExportRenderPending ) { return; }
		m_bExportRenderPending = false;
		if ( ExportLatestCapture() ) {
			m_ui32ExportMissedCaptures = 0;
		}
		else if ( m_ui32ExportMissedCaptures < 120 ) {
			if ( ++m_ui32ExportMissedCaptures == 120 ) {
				// Frames are being rendered but not captured.  That can happen for a while (such as when a minimized window leaves nothing to
				//	capture), but if nothing at all has been captured since the export started then capturing does not work with this renderer:
				//	report it (with the renderer's reason, if it gave one) rather than silently making nothing.
				std::wstring wsReason;
				if ( m_cfartCurFilterAndTargets.pfbPrevFilter && m_cfartCurFilterAndTargets.pfbPrevFilter->IsGpuFilter() ) {
					wsReason = static_cast<CGpuFilterBase *>(m_cfartCurFilterAndTargets.pfbPrevFilter)->CaptureError();
				}
				if ( m_ui64ExportLastPpuFrame == ~0ULL ) {
					std::wstring wsError = LSN_LSTR( LSN_VE_NO_CAPTURES );
					if ( !wsReason.empty() ) { wsError += L"\r\n\r\n" + wsReason; }
					m_veExporter.ReportError( wsError );
				}
			}
		}
		{
			std::lock_guard<std::mutex> lgLock( m_mExportWait );
			m_aui64ExportDoneId = m_ui64ExportRenderedId;
		}
		m_cvExportWait.notify_all();
	}

	/**
	 * Makes the waits in VideoExportFrameBoundary() return immediately (true) or restores normal waiting (false).  Set while stopping the
	 *	emulation thread.
	 * 
	 * \param _bAbort Whether to abort waits.
	 **/
	void CBeesNes::SetVideoExportAbort( bool _bAbort ) {
		{
			std::lock_guard<std::mutex> lgLock( m_mExportWait );
			m_abExportAbort = _bAbort;
		}
		m_cvExportWait.notify_all();
		m_veExporter.SetAbortWaits( _bAbort );
	}

	/**
	 * Gets the current audio output rate:  the sample box's output rate, or the audio device's rate if the sample box has not been
	 *	initialized.
	 * 
	 * \return Returns the audio output rate in Hz.
	 **/
	uint32_t CBeesNes::AudioOutputHz() {
		CApuBase * pabApu = m_psbSystem ? m_psbSystem->GetApu() : nullptr;
		uint32_t ui32Hz = pabApu ? pabApu->SampleBox().OutputHz() : 0;
		if ( !ui32Hz ) { ui32Hz = CAudio::GetOutputFrequency(); }
		return ui32Hz ? ui32Hz : 48000;
	}

	/**
	 * Generates the path of each new movie file for the exporter.
	 *
	 * \param _pvThis A pointer to this object.
	 * \return Returns the path of a new movie file, or an empty string if the Movies folder could not be created.
	 */
	std::wstring CBeesNes::ExportMoviePath( void * _pvThis ) {
		return static_cast<CBeesNes *>(_pvThis)->PrepareMoviePath();
	}

	/**
	 * Points the current system's APU's sample output at the exporter (or at nothing).
	 *
	 * \param _bAttach If true, the current APU's samples go to the exporter; if false, no APU's samples do.
	 */
	void CBeesNes::AttachExportApu( bool _bAttach ) {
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
	 * Updates the GPU palette for GPU-enabled palette rendering.
	 **/
	void CBeesNes::UpdateGpuPalette() {
		// The palette is sent in linear light (the filters encode it for the monitor at the end of their pipelines) with its CRT gamma
		//	curve and color space already applied, so the GPU palette filters skip their gamma passes (see ApplyFilterOptions()).
		CNesPalette::PaletteF64 pBaked = BakedPalette( false );
		if ( pBaked.size() != 512 ) { return; }
		std::vector<CNesPalette::Float32_4> vLut;
		try {
			vLut.resize( 512 );
		}
		catch ( ... ) { return; }
		for ( size_t I = 0; I < 512; ++I ) {
			vLut[I].x[0] = float( pBaked[I].x[0] );
			vLut[I].x[1] = float( pBaked[I].x[1] );
			vLut[I].x[2] = float( pBaked[I].x[2] );
			vLut[I].x[3] = 1.0f;
		}
#ifdef LSN_DX9
		m_d9pfDx9Palette.SetLut( vLut[0].x );
#endif	// #ifdef LSN_DX9

#ifdef LSN_DX12
		m_d12pfDx12Palette.SetLut( vLut[0].x );
#endif	// #ifdef LSN_DX12

#ifdef LSN_VULKAN1
		m_vpfVulkanPalette.SetLut( vLut[0].x );
#endif	// #ifdef LSN_VULKAN1
	}

	/**
	 * Shuts down the emulator.  Needs to happen outside of the destructor in order for some inheritance parts to work properly.
	 **/
	void CBeesNes::ShutDown() {
		m_cmCheatManager.RemoveFromBus();
		m_cmCheatManager.SetRunningRom( 0, std::u16string() );
		m_cmCheatManager.UpdateHotkeys();
		if ( m_psbSystem && !m_psbSystem->CloseRom() ) {
		}
		auto pfbThis = m_pfbFilterTable[m_oOptions.fFilter][GetCurPpuRegion()];
		// If something was queued for deactivation, destroy it.
		m_cfartCurFilterAndTargets.DeActivate();

		// Deactivate the current filter.
		pfbThis->DeActivate();
	}

	/**
	 * Sets the actual ratio from the pixel aspect ratio of the host-display settings (CVideoOptionsFields::FrameAspect()) and the
	 *	picture of the current system.
	 *
	 * \return Returns true if the actual ratio changed.
	 */
	bool CBeesNes::UpdateRatioActual() {
		if ( !m_psbSystem ) { return false; }
		CDisplayClient * pdcClient = GetDisplayClient();
		if ( !pdcClient ) { return false; }
		const double dRatio = CVideoOptionsFields::FrameAspect( m_oOptions.hdoHostDisplay, pdcClient->PpuRegion(), pdcClient->DisplayWidth(), pdcClient->DisplayHeight() );
		if ( dRatio == m_dRatioActual ) { return false; }
		m_dRatioActual = dRatio;
		return true;
	}

	/**
	 * Updates the current system with render information, display hosts, etc.
	 */
	void CBeesNes::UpdateCurrentSystem() {
		if ( !GetDisplayClient() ) { return; }
		GetDisplayClient()->SetDisplayHost( m_pdhDisplayHost );

		UpdateRatioActual();

		// Prepare filters.
		m_cfartCurFilterAndTargets.DeActivate();

		if ( m_cfartCurFilterAndTargets.pfbCurFilter != m_cfartCurFilterAndTargets.pfbNextFilter ) {
			if ( m_cfartCurFilterAndTargets.pfbNextFilter ) {
				m_cfartCurFilterAndTargets.pfbNextFilter->DeActivate();
				m_cfartCurFilterAndTargets.pfbCurFilter = nullptr;
			}
		}

		CFilterBase * pfbNew = m_pfbFilterTable[m_oOptions.fFilter][GetDisplayClient()->PpuRegion()];
		if ( m_cfartCurFilterAndTargets.pfbCurFilter != pfbNew ) {
			if ( m_cfartCurFilterAndTargets.pfbCurFilter ) {
				m_cfartCurFilterAndTargets.pfbCurFilter->DeActivate();
			}
			m_cfartCurFilterAndTargets.pfbCurFilter = pfbNew;
			if ( m_cfartCurFilterAndTargets.pfbCurFilter ) {
				m_cfartCurFilterAndTargets.pfbCurFilter->Activate();
			}
		}


		/*bool bActivate = m_cfartCurFilterAndTargets.pfbCurFilter == nullptr;
		m_cfartCurFilterAndTargets.pfbCurFilter = m_pfbFilterTable[m_oOptions.fFilter][GetDisplayClient()->PpuRegion()];
		if ( bActivate ) {
			m_cfartCurFilterAndTargets.pfbCurFilter->Activate();
		}*/
					
		m_cfartCurFilterAndTargets.pui8CurRenderTarget = m_cfartCurFilterAndTargets.pfbCurFilter->OutputBuffer();
		m_cfartCurFilterAndTargets.ui16Bits = uint16_t( m_cfartCurFilterAndTargets.pfbCurFilter->OutputBits() );
		m_cfartCurFilterAndTargets.ui32Width = m_cfartCurFilterAndTargets.pfbCurFilter->OutputWidth();
		m_cfartCurFilterAndTargets.ui32Height = m_cfartCurFilterAndTargets.pfbCurFilter->OutputHeight();
		m_cfartCurFilterAndTargets.ui32Stride = uint32_t( m_cfartCurFilterAndTargets.pfbCurFilter->OutputStride() );
		m_cfartCurFilterAndTargets.ui64Frame = GetDisplayClient()->FrameCount();
		m_cfartCurFilterAndTargets.ui64RenderStartCycle = GetDisplayClient()->GetRenderStartCycle();
		m_cfartCurFilterAndTargets.bDirty = true;
		m_cfartCurFilterAndTargets.bMirrored = m_cfartCurFilterAndTargets.pfbCurFilter->FlipInput();
		m_cfartCurFilterAndTargets.pui8LastFilteredResult = nullptr;

		m_cfartCurFilterAndTargets.pfbNextFilter = m_cfartCurFilterAndTargets.pfbCurFilter;
		m_cfartCurFilterAndTargets.pfbPrevFilter = m_cfartCurFilterAndTargets.pfbCurFilter;

		m_cfartCurFilterAndTargets.pfbCurFilter->Swap();
		GetDisplayClient()->SetRenderTarget( m_cfartCurFilterAndTargets.pfbCurFilter->CurTarget(), m_cfartCurFilterAndTargets.pfbCurFilter->OutputStride(), m_cfartCurFilterAndTargets.pfbCurFilter->InputFormat(), m_cfartCurFilterAndTargets.pfbCurFilter->FlipInput() );

		// Set up input.
		m_psbSystem->SetInputPoller( m_pipPoller );

		ApplyAudioOptions();
		ApplyPaletteOptions();
		
		UpdateNoise();
	}

	/**
	 * Loads the settings file.
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \return Returns true if the settings file was loaded.
	 */
	bool CBeesNes::LoadSettings( CStream &_sFile ) {
		// Defaults.
#ifdef LSN_WINDOWS
		m_oOptions.wpMainWindowPlacement = { 0 };
#endif	// #ifdef LSN_WINDOWS

		// Get the file version.
		uint32_t ui32Version;
		if ( !_sFile.ReadUi32( ui32Version ) ) { return false; }

		if ( !LoadInputSettings( ui32Version, _sFile, m_oOptions.ioGlobalInputOptions ) ) { return false; }
		if ( !LoadRecentFiles( ui32Version, _sFile ) ) { return false; }

		if ( !_sFile.ReadStringU16( m_oOptions.wsInRomInitPath ) ) { return false; }
		if ( !_sFile.ReadStringU16( m_oOptions.wsOutRomInitPath ) ) { return false; }
		if ( !_sFile.ReadStringU16( m_oOptions.wsPatchInitPath ) ) { return false; }
		if ( !_sFile.ReadStringU16( m_oOptions.wsDefaultRomPath ) ) { return false; }

		if ( !_sFile.Read( m_oOptions.pmRegion ) ) { return false; }
		if ( ui32Version <= LSN_BEESNES_SETTINGS_VERSION_5_REGIONS ) {
			// NTSC-J was inserted after NTSC-M, so PAL, Dendy, PAL-M, and PAL-N moved up by 1.
			if ( m_oOptions.pmRegion >= 1 && m_oOptions.pmRegion <= 4 ) { m_oOptions.pmRegion = LSN_PPU_METRICS( m_oOptions.pmRegion + 1 ); }
		}
		if ( m_oOptions.pmRegion >= LSN_PM_CONSOLE_TOTAL && m_oOptions.pmRegion != LSN_PM_UNKNOWN ) { m_oOptions.pmRegion = LSN_PM_UNKNOWN; }

		if ( !LoadAudioSettings( ui32Version, _sFile, m_oOptions.aoGlobalAudioOptions ) ) { return false; }
		if ( !_sFile.ReadStringU16( m_oOptions.wsRawAudioPath ) ) { return false; }
		if ( !_sFile.ReadStringU16( m_oOptions.wsOutAudioPath ) ) { return false; }

		if ( !LoadAudioStreamSettings( ui32Version, _sFile, m_oOptions.stfStreamOptionsRaw ) ) { return false; }
		if ( !LoadAudioStreamSettings( ui32Version, _sFile, m_oOptions.stfStreamOptionsOutCapture ) ) { return false; }
		
		try {
			auto aSize = m_oOptions.vRawStartHistory.size();
			if ( !_sFile.Read( aSize ) ) { return false; }
			m_oOptions.vRawStartHistory.resize( aSize );
			for ( size_t I = 0; I < aSize; ++I ) {
				if ( !_sFile.ReadStringU16( m_oOptions.vRawStartHistory[I] ) ) { return false; }
			}
			if ( !_sFile.Read( aSize ) ) { return false; }
			m_oOptions.vRawEndHistory.resize( aSize );
			for ( size_t I = 0; I < aSize; ++I ) {
				if ( !_sFile.ReadStringU16( m_oOptions.vRawEndHistory[I] ) ) { return false; }
			}

			if ( !_sFile.Read( aSize ) ) { return false; }
			m_oOptions.vOutStartHistory.resize( aSize );
			for ( size_t I = 0; I < aSize; ++I ) {
				if ( !_sFile.ReadStringU16( m_oOptions.vOutStartHistory[I] ) ) { return false; }
			}
			if ( !_sFile.Read( aSize ) ) { return false; }
			m_oOptions.vOutEndHistory.resize( aSize );
			for ( size_t I = 0; I < aSize; ++I ) {
				if ( !_sFile.ReadStringU16( m_oOptions.vOutEndHistory[I] ) ) { return false; }
			}
		}
		catch ( ... ) { return false; }

		auto fFilter = m_oOptions.fFilter;
		if ( !_sFile.Read( fFilter ) ) { return false; }
		if ( size_t( fFilter ) >= CFilterBase::LSN_F_TOTAL ) { fFilter = m_oOptions.fFilter; }
		SetCurFilter( fFilter );

#ifdef LSN_WINDOWS
		if ( !_sFile.Read( m_oOptions.wpMainWindowPlacement ) ) { return false; }
#else
		if ( !_sFile.Read( m_dScale ) ) { return false; }
		m_dScale = SnapScale( m_dScale );
#endif	// #ifdef LSN_WINDOWS
		
		if ( !LoadWavEditorWindowSettings( ui32Version, _sFile, m_oOptions.wewoWavEditorWindow ) ) { return false; }

		if ( !CVideoSettingsIo::LoadRegionPaletteSettings( ui32Version, _sFile, m_oOptions.poGlobalPalettes, nullptr ) ) { return false; }

		if ( !_sFile.ReadStringU16( m_oOptions.wsPatchOutFolder ) ) { return false; }

		if ( ui32Version >= 1 ) {
			if ( !LoadVideoExportSettings( ui32Version, _sFile, m_oOptions.veoVideoExport ) ) { return false; }
		}
		else {
			m_oOptions.veoVideoExport = LSN_VIDEO_EXPORT_OPTIONS();
		}
		if ( ui32Version >= 3 ) {
			if ( !CVideoSettingsIo::LoadVideoFilterSettings( ui32Version, _sFile, m_oOptions.vfoGlobalFilters ) ) { return false; }
			if ( !CVideoSettingsIo::LoadHostDisplaySettings( ui32Version, _sFile, m_oOptions.hdoHostDisplay ) ) { return false; }
		}
		if ( ui32Version >= LSN_BEESNES_SETTINGS_VERSION_FOLDERS ) {
			std::wstring wsCheatImport, wsCheatExport;
			if ( !_sFile.ReadStringU16( m_oOptions.wsInputMovieFolder ) ) { return false; }
			if ( !_sFile.ReadStringU16( m_oOptions.wsPaletteFolder ) ) { return false; }
			if ( !_sFile.ReadStringU16( wsCheatImport ) ) { return false; }
			if ( !_sFile.ReadStringU16( wsCheatExport ) ) { return false; }
			if ( !_sFile.ReadStringU16( m_oOptions.wewoWavEditorWindow.wsLastCharacteristicsFolder ) ) { return false; }
			m_cmCheatManager.SetLastImportFolder( wsCheatImport );
			m_cmCheatManager.SetLastExportFolder( wsCheatExport );
		}

		return true;
	}

	/**
	 * Saves the settings file.
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \return Returns true if the settings file was saved.
	 */
	bool CBeesNes::SaveSettings( CStream &_sFile ) {
		if ( !_sFile.WriteUi32( LSN_BEESNES_SETTINGS_VERSION ) ) { return false; }
		if ( !SaveInputSettings( _sFile, m_oOptions.ioGlobalInputOptions ) ) { return false; }
		if ( !SaveRecentFiles( _sFile ) ) { return false; }

		if ( !_sFile.WriteStringU16( m_oOptions.wsInRomInitPath ) ) { return false; }
		if ( !_sFile.WriteStringU16( m_oOptions.wsOutRomInitPath ) ) { return false; }
		if ( !_sFile.WriteStringU16( m_oOptions.wsPatchInitPath ) ) { return false; }
		if ( !_sFile.WriteStringU16( m_oOptions.wsDefaultRomPath ) ) { return false; }

		if ( !_sFile.Write( m_oOptions.pmRegion ) ) { return false; }

		if ( !SaveAudioSettings( _sFile, m_oOptions.aoGlobalAudioOptions ) ) { return false; }
		if ( !_sFile.WriteStringU16( m_oOptions.wsRawAudioPath ) ) { return false; }
		if ( !_sFile.WriteStringU16( m_oOptions.wsOutAudioPath ) ) { return false; }
		
		if ( !SaveAudioStreamSettings( _sFile, m_oOptions.stfStreamOptionsRaw ) ) { return false; }
		if ( !SaveAudioStreamSettings( _sFile, m_oOptions.stfStreamOptionsOutCapture ) ) { return false; }
		
		if ( !_sFile.Write( m_oOptions.vRawStartHistory.size() ) ) { return false; }
		for ( size_t I = 0; I < m_oOptions.vRawStartHistory.size(); ++I ) {
			if ( !_sFile.WriteStringU16( m_oOptions.vRawStartHistory[I] ) ) { return false; }
		}
		if ( !_sFile.Write( m_oOptions.vRawEndHistory.size() ) ) { return false; }
		for ( size_t I = 0; I < m_oOptions.vRawEndHistory.size(); ++I ) {
			if ( !_sFile.WriteStringU16( m_oOptions.vRawEndHistory[I] ) ) { return false; }
		}

		if ( !_sFile.Write( m_oOptions.vOutStartHistory.size() ) ) { return false; }
		for ( size_t I = 0; I < m_oOptions.vOutStartHistory.size(); ++I ) {
			if ( !_sFile.WriteStringU16( m_oOptions.vOutStartHistory[I] ) ) { return false; }
		}
		if ( !_sFile.Write( m_oOptions.vOutEndHistory.size() ) ) { return false; }
		for ( size_t I = 0; I < m_oOptions.vOutEndHistory.size(); ++I ) {
			if ( !_sFile.WriteStringU16( m_oOptions.vOutEndHistory[I] ) ) { return false; }
		}

		if ( !_sFile.Write( m_oOptions.fFilter ) ) { return false; }

#ifdef LSN_WINDOWS
		if ( !_sFile.Write( m_oOptions.wpMainWindowPlacement ) ) { return false; }
#else
		if ( !_sFile.Write( m_dScale ) ) { return false; }
#endif	// #ifdef LSN_WINDOWS
		
		if ( !SaveWavEditorWindowSettings( _sFile, m_oOptions.wewoWavEditorWindow ) ) { return false; }

		for ( size_t I = 0; I < std::size( m_oOptions.poGlobalPalettes ); ++I ) {
			if ( !CVideoSettingsIo::SavePaletteSettings( _sFile, m_oOptions.poGlobalPalettes[I] ) ) { return false; }
		}
		
		if ( !_sFile.WriteStringU16( m_oOptions.wsPatchOutFolder ) ) { return false; }

		if ( !SaveVideoExportSettings( _sFile, m_oOptions.veoVideoExport ) ) { return false; }
		if ( !CVideoSettingsIo::SaveVideoFilterSettings( _sFile, m_oOptions.vfoGlobalFilters ) ) { return false; }
		if ( !CVideoSettingsIo::SaveHostDisplaySettings( _sFile, m_oOptions.hdoHostDisplay ) ) { return false; }

		if ( !_sFile.WriteStringU16( m_oOptions.wsInputMovieFolder ) ) { return false; }
		if ( !_sFile.WriteStringU16( m_oOptions.wsPaletteFolder ) ) { return false; }
		if ( !_sFile.WriteStringU16( m_cmCheatManager.LastImportFolder() ) ) { return false; }
		if ( !_sFile.WriteStringU16( m_cmCheatManager.LastExportFolder() ) ) { return false; }
		if ( !_sFile.WriteStringU16( m_oOptions.wewoWavEditorWindow.wsLastCharacteristicsFolder ) ) { return false; }

		return true;
	}

	/**
	 * Loads input settings.
	 *
	 * \param _ui32Version The file version.
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _ioInputOptions The input options into which to load the settings data.
	 * \return Returns true if the settings data was loaded.
	 */
	bool CBeesNes::LoadInputSettings( uint32_t _ui32Version, CStream &_sFile, LSN_INPUT_OPTIONS &_ioInputOptions ) {
		std::memset( &_ioInputOptions, 0, sizeof( _ioInputOptions ) );
		// Older files did not save it (and the memset() made every loaded per-game file use its own settings).
		_ioInputOptions.bUseGlobal = true;
		if ( !_sFile.ReadUi8( _ioInputOptions.ui8ConsoleType ) ) { return false; }
		if ( _ioInputOptions.ui8ConsoleType >= LSN_CT_TOTAL ) {
			_ioInputOptions.ui8ConsoleType = LSN_CT_NES;
			return false;
		}
		if ( !_sFile.ReadUi8( _ioInputOptions.ui8Expansion ) ) { return false; }
		if ( !_sFile.ReadUi8( _ioInputOptions.ui8Player[0] ) ) { return false; }
		if ( !_sFile.ReadUi8( _ioInputOptions.ui8Player[1] ) ) { return false; }
		if ( !_sFile.ReadUi8( _ioInputOptions.ui8Player[2] ) ) { return false; }
		if ( !_sFile.ReadUi8( _ioInputOptions.ui8Player[3] ) ) { return false; }
		if ( !_sFile.ReadBool( _ioInputOptions.bUseFourScore ) ) { return false; }

		for ( size_t I = 0; I < std::size( _ioInputOptions.ieButtonMap ); ++I ) {
			for ( size_t J = 0; J < std::size( _ioInputOptions.ieButtonMap[0] ); ++J ) {
				for ( size_t K = 0; K < std::size( _ioInputOptions.ieButtonMap[0][0] ); ++K ) {
					if ( !LoadInputSettings( _ui32Version, _sFile, _ioInputOptions.ieButtonMap[I][J][K] ) ) { return false; }
				}
			}
		}
		for ( size_t I = 0; I < std::size( _ioInputOptions.ieTurboButtonMap ); ++I ) {
			for ( size_t J = 0; J < std::size( _ioInputOptions.ieTurboButtonMap[0] ); ++J ) {
				for ( size_t K = 0; K < std::size( _ioInputOptions.ieTurboButtonMap[0][0] ); ++K ) {
					if ( !LoadInputSettings( _ui32Version, _sFile, _ioInputOptions.ieTurboButtonMap[I][J][K] ) ) { return false; }
				}
			}
		}
		_ioInputOptions.ui8TurboSpeed = 1;
		if ( _ui32Version >= LSN_BEESNES_SETTINGS_VERSION_TURBO ) {
			if ( !_sFile.ReadUi8( _ioInputOptions.ui8TurboSpeed ) ) { return false; }
			_ioInputOptions.ui8TurboSpeed = uint8_t( _ioInputOptions.TurboSpeed() );
			for ( size_t I = 0; I < std::size( _ioInputOptions.u16TurboPattern ); ++I ) {
				for ( size_t J = 0; J < std::size( _ioInputOptions.u16TurboPattern[0] ); ++J ) {
					for ( size_t K = 0; K < std::size( _ioInputOptions.u16TurboPattern[0][0] ); ++K ) {
						std::u16string u16Name;
						if ( !_sFile.ReadStringU16( u16Name ) ) { return false; }
						_ioInputOptions.SetTurboPattern( I, J, K, u16Name );
					}
				}
			}
		}
		if ( _ui32Version >= LSN_BEESNES_SETTINGS_VERSION_INPUT_GLOBAL ) {
			if ( !_sFile.ReadBool( _ioInputOptions.bUseGlobal ) ) { return false; }
		}
		return true;
	}

	/**
	 * Saves input settings.
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _ioInputOptions The input options to write to the settings data.
	 * \return Returns true if the settings data was saved.
	 */
	bool CBeesNes::SaveInputSettings( CStream &_sFile, const LSN_INPUT_OPTIONS &_ioInputOptions ) {
		if ( !_sFile.WriteUi8( _ioInputOptions.ui8ConsoleType ) ) { return false; }
		if ( !_sFile.WriteUi8( _ioInputOptions.ui8Expansion ) ) { return false; }
		if ( !_sFile.WriteUi8( _ioInputOptions.ui8Player[0] ) ) { return false; }
		if ( !_sFile.WriteUi8( _ioInputOptions.ui8Player[1] ) ) { return false; }
		if ( !_sFile.WriteUi8( _ioInputOptions.ui8Player[2] ) ) { return false; }
		if ( !_sFile.WriteUi8( _ioInputOptions.ui8Player[3] ) ) { return false; }
		if ( !_sFile.WriteBool( _ioInputOptions.bUseFourScore ) ) { return false; }

		for ( size_t I = 0; I < std::size( _ioInputOptions.ieButtonMap ); ++I ) {
			for ( size_t J = 0; J < std::size( _ioInputOptions.ieButtonMap[0] ); ++J ) {
				for ( size_t K = 0; K < std::size( _ioInputOptions.ieButtonMap[0][0] ); ++K ) {
					if ( !SaveInputSettings( _sFile, _ioInputOptions.ieButtonMap[I][J][K] ) ) { return false; }
				}
			}
		}
		for ( size_t I = 0; I < std::size( _ioInputOptions.ieTurboButtonMap ); ++I ) {
			for ( size_t J = 0; J < std::size( _ioInputOptions.ieTurboButtonMap[0] ); ++J ) {
				for ( size_t K = 0; K < std::size( _ioInputOptions.ieTurboButtonMap[0][0] ); ++K ) {
					if ( !SaveInputSettings( _sFile, _ioInputOptions.ieTurboButtonMap[I][J][K] ) ) { return false; }
				}
			}
		}
		// LSN_BEESNES_SETTINGS_VERSION_TURBO.
		if ( !_sFile.WriteUi8( uint8_t( _ioInputOptions.TurboSpeed() ) ) ) { return false; }
		for ( size_t I = 0; I < std::size( _ioInputOptions.u16TurboPattern ); ++I ) {
			for ( size_t J = 0; J < std::size( _ioInputOptions.u16TurboPattern[0] ); ++J ) {
				for ( size_t K = 0; K < std::size( _ioInputOptions.u16TurboPattern[0][0] ); ++K ) {
					if ( !_sFile.WriteStringU16( _ioInputOptions.TurboPattern( I, J, K ) ) ) { return false; }
				}
			}
		}
		// LSN_BEESNES_SETTINGS_VERSION_INPUT_GLOBAL.
		if ( !_sFile.WriteBool( _ioInputOptions.bUseGlobal ) ) { return false; }
		return true;
	}

	/**
	 * Loads input settings.
	 *
	 * \param _ui32Version The file version.
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _ieInputOptions The input options into which to load the settings data.
	 * \return Returns true if the settings data was loaded.
	 */
	bool CBeesNes::LoadInputSettings( uint32_t /*_ui32Version*/, CStream &_sFile, lsn::LSN_INPUT_EVENT &_ieInputOptions ) {
		uint8_t ui8Val;
		if ( !_sFile.Read( ui8Val ) ) { return false; }
		_ieInputOptions.dtType = static_cast<LSN_INPUT_EVENT::LSN_DEVICE_TYPE>(ui8Val);
		switch ( _ieInputOptions.dtType ) {
			case LSN_INPUT_EVENT::LSN_DT_KEYBOARD : {
				if ( !_sFile.Read( _ieInputOptions.u.kb ) ) { return false; }
				break;
			}
			case LSN_INPUT_EVENT::LSN_DT_USB_CONTROLLER : {
				if ( !_sFile.Read( _ieInputOptions.u.cont ) ) { return false; }
				break;
			}
		}
		return true;
	}

	/**
	 * Saves input settings.
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _ieInputOptions The input options to write to the settings data.
	 * \return Returns true if the settings data was saved.
	 */
	bool CBeesNes::SaveInputSettings( CStream &_sFile, const lsn::LSN_INPUT_EVENT &_ieInputOptions ) {
		if ( !_sFile.Write( static_cast<uint8_t>(_ieInputOptions.dtType) ) ) { return false; }
		switch ( _ieInputOptions.dtType ) {
			case LSN_INPUT_EVENT::LSN_DT_KEYBOARD : {
				if ( !_sFile.Write( _ieInputOptions.u.kb ) ) { return false; }
				break;
			}
			case LSN_INPUT_EVENT::LSN_DT_USB_CONTROLLER : {
				if ( !_sFile.Write( _ieInputOptions.u.cont ) ) { return false; }
				break;
			}
		}
		return true;
	}

	/**
	 * Loads the recent-files list.
	 *
	 * \param _ui32Version The file version.
	 * \param _sFile The in-memory stream of the settings file.
	 * \return Returns true if the settings data was loaded.
	 */
	bool CBeesNes::LoadRecentFiles( uint32_t /*_ui32Version*/, CStream &_sFile ) {
		m_vRecentFiles.clear();
		uint8_t ui8Total = 0;
		if ( !_sFile.ReadUi8( ui8Total ) ) { return false; }
		m_ui32RecentLimit = ui8Total;
		if ( !_sFile.ReadUi8( ui8Total ) ) { return false; }
		std::u16string u16Tmp;
		for ( uint8_t I = 0; I < ui8Total; ++I ) {
			if ( !_sFile.ReadStringU16( u16Tmp ) ) { return false; }
			AddPath( u16Tmp );
		}
		return true;
	}

	/**
	 * Saves the recent-files list.
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \return Returns true if the settings data was saved.
	 */
	bool CBeesNes::SaveRecentFiles( CStream &_sFile ) {
		uint8_t ui8Total = uint8_t( std::min( m_ui32RecentLimit, uint32_t( 100 ) ) );
		if ( !_sFile.WriteUi8( ui8Total ) ) { return false; }

		ui8Total = uint8_t( std::min( m_vRecentFiles.size(), size_t( ui8Total ) ) );
		if ( !_sFile.WriteUi8( ui8Total ) ) { return false; }
		for ( uint8_t I = ui8Total; I--; ) {
			if ( !_sFile.WriteStringU16( m_vRecentFiles[I] ) ) { return false; }
		}
		return true;
	}

	/**
	 * Loads audio settings.
	 *
	 * \param _ui32Version The file version.
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _aoAudioOptions The audio options into which to load the settings data.
	 * \return Returns true if the settings data was loaded.
	 */
	bool CBeesNes::LoadAudioSettings( uint32_t _ui32Version, CStream &_sFile, LSN_AUDIO_OPTIONS &_aoAudioOptions ) {
		_aoAudioOptions = LSN_AUDIO_OPTIONS();	// Set default values.
		if ( !_sFile.Read( _aoAudioOptions.afFormat.sfFormat ) ) { return false; }
		if ( !_sFile.Read( _aoAudioOptions.ui32OutputHz ) ) { return false; }
		if ( !_sFile.Read( _aoAudioOptions.bUseGlobal ) ) { return false; }
		if ( !_sFile.Read( _aoAudioOptions.bEnabled ) ) { return false; }
		if ( !_sFile.Read( _aoAudioOptions.bDither ) ) { return false; }
		if ( !_sFile.Read( _aoAudioOptions.fVolume ) ) { return false; }
		if ( !_sFile.Read( _aoAudioOptions.fBgVol ) ) { return false; }

		if ( !_sFile.Read( _aoAudioOptions.apCharacteristics.bLpfEnable ) ) { return false; }
		if ( !_sFile.Read( _aoAudioOptions.apCharacteristics.fLpf ) ) { return false; }
		if ( !_sFile.Read( _aoAudioOptions.apCharacteristics.fZero ) ) { return false; }
		if ( !_sFile.Read( _aoAudioOptions.apCharacteristics.bHpf0Enable ) ) { return false; }
		if ( !_sFile.Read( _aoAudioOptions.apCharacteristics.fHpf0 ) ) { return false; }
		if ( !_sFile.Read( _aoAudioOptions.apCharacteristics.bHpf1Enable ) ) { return false; }
		if ( !_sFile.Read( _aoAudioOptions.apCharacteristics.fHpf1 ) ) { return false; }
		if ( !_sFile.Read( _aoAudioOptions.apCharacteristics.bHpf2Enable ) ) { return false; }
		if ( !_sFile.Read( _aoAudioOptions.apCharacteristics.fHpf2 ) ) { return false; }

		if ( !_sFile.Read( _aoAudioOptions.apCharacteristics.fVolume ) ) { return false; }

		if ( !_sFile.Read( _aoAudioOptions.apCharacteristics.fP1Volume ) ) { return false; }
		if ( !_sFile.Read( _aoAudioOptions.apCharacteristics.fP2Volume ) ) { return false; }
		if ( !_sFile.Read( _aoAudioOptions.apCharacteristics.fTVolume ) ) { return false; }
		if ( !_sFile.Read( _aoAudioOptions.apCharacteristics.fNVolume ) ) { return false; }
		if ( !_sFile.Read( _aoAudioOptions.apCharacteristics.fDmcVolume ) ) { return false; }

		if ( !_sFile.Read( _aoAudioOptions.apCharacteristics.bSignalInterference ) ) { return false; }
		if ( !_sFile.Read( _aoAudioOptions.apCharacteristics.bInvert ) ) { return false; }
		if ( !_sFile.Read( _aoAudioOptions.apCharacteristics.bRp2A02 ) ) { return false; }

		if ( !_sFile.Read( _aoAudioOptions.apCharacteristics.fmFilterMode ) ) { return false; }
		if ( _ui32Version >= LSN_BEESNES_SETTINGS_VERSION_SIGNAL_INTERFERENCE ) {
			if ( !_sFile.Read( _aoAudioOptions.apCharacteristics.fSignalInterference ) ) { return false; }
		}
		else {
			_aoAudioOptions.apCharacteristics.bSignalInterference = false;
		}
		return true;
	}

	/**
	 * Saves audio settings.
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _aoAudioOptions The audio options to write to the settings data.
	 * \return Returns true if the settings data was saved.
	 */
	bool CBeesNes::SaveAudioSettings( CStream &_sFile, LSN_AUDIO_OPTIONS &_aoAudioOptions ) {
		if ( !_sFile.Write( _aoAudioOptions.afFormat.sfFormat ) ) { return false; }
		if ( !_sFile.Write( _aoAudioOptions.ui32OutputHz ) ) { return false; }
		if ( !_sFile.Write( _aoAudioOptions.bUseGlobal ) ) { return false; }
		if ( !_sFile.Write( _aoAudioOptions.bEnabled ) ) { return false; }
		if ( !_sFile.Write( _aoAudioOptions.bDither ) ) { return false; }
		if ( !_sFile.Write( _aoAudioOptions.fVolume ) ) { return false; }
		if ( !_sFile.Write( _aoAudioOptions.fBgVol ) ) { return false; }

		if ( !_sFile.Write( _aoAudioOptions.apCharacteristics.bLpfEnable ) ) { return false; }
		if ( !_sFile.Write( _aoAudioOptions.apCharacteristics.fLpf ) ) { return false; }
		if ( !_sFile.Write( _aoAudioOptions.apCharacteristics.fZero ) ) { return false; }
		if ( !_sFile.Write( _aoAudioOptions.apCharacteristics.bHpf0Enable ) ) { return false; }
		if ( !_sFile.Write( _aoAudioOptions.apCharacteristics.fHpf0 ) ) { return false; }
		if ( !_sFile.Write( _aoAudioOptions.apCharacteristics.bHpf1Enable ) ) { return false; }
		if ( !_sFile.Write( _aoAudioOptions.apCharacteristics.fHpf1 ) ) { return false; }
		if ( !_sFile.Write( _aoAudioOptions.apCharacteristics.bHpf2Enable ) ) { return false; }
		if ( !_sFile.Write( _aoAudioOptions.apCharacteristics.fHpf2 ) ) { return false; }

		if ( !_sFile.Write( _aoAudioOptions.apCharacteristics.fVolume ) ) { return false; }

		if ( !_sFile.Write( _aoAudioOptions.apCharacteristics.fP1Volume ) ) { return false; }
		if ( !_sFile.Write( _aoAudioOptions.apCharacteristics.fP2Volume ) ) { return false; }
		if ( !_sFile.Write( _aoAudioOptions.apCharacteristics.fTVolume ) ) { return false; }
		if ( !_sFile.Write( _aoAudioOptions.apCharacteristics.fNVolume ) ) { return false; }
		if ( !_sFile.Write( _aoAudioOptions.apCharacteristics.fDmcVolume ) ) { return false; }

		if ( !_sFile.Write( _aoAudioOptions.apCharacteristics.bSignalInterference ) ) { return false; }
		if ( !_sFile.Write( _aoAudioOptions.apCharacteristics.bInvert ) ) { return false; }
		if ( !_sFile.Write( _aoAudioOptions.apCharacteristics.bRp2A02 ) ) { return false; }

		if ( !_sFile.Write( _aoAudioOptions.apCharacteristics.fmFilterMode ) ) { return false; }
		if ( !_sFile.Write( _aoAudioOptions.apCharacteristics.fSignalInterference ) ) { return false; }
		return true;
	}

	/**
	 * Loads audio stream-to-file settings.
	 *
	 * \param _ui32Version The file version.
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _stfoAudioOptions The audio options into which to load the settings data.
	 * \return Returns true if the settings data was loaded.
	 */
	bool CBeesNes::LoadAudioStreamSettings( uint32_t /*_ui32Version*/, CStream &_sFile, CWavFile::LSN_STREAM_TO_FILE_OPTIONS &_stfoAudioOptions ) {
		_stfoAudioOptions = CWavFile::LSN_STREAM_TO_FILE_OPTIONS();
		if ( !_sFile.ReadStringU16( _stfoAudioOptions.wsPath ) ) { return false; }
		if ( !_sFile.Read( _stfoAudioOptions.bEnabled ) ) { return false; }
		_stfoAudioOptions.bEnabled = false;	// It should not be enabled via loading of the settings file, only via the dialog.
		if ( !_sFile.Read( _stfoAudioOptions.bDither ) ) { return false; }
		if ( !_sFile.Read( _stfoAudioOptions.fFormat ) ) { return false; }
		if ( !_sFile.Read( _stfoAudioOptions.ui32Bits ) ) { return false; }

		if ( !_sFile.Read( _stfoAudioOptions.scStartCondition ) ) { return false; }
		if ( !_sFile.Read( _stfoAudioOptions.ui64StartParm ) ) { return false; }
		if ( !_sFile.Read( _stfoAudioOptions.dStartParm ) ) { return false; }

		if ( !_sFile.Read( _stfoAudioOptions.seEndCondition ) ) { return false; }
		if ( !_sFile.Read( _stfoAudioOptions.ui64EndParm ) ) { return false; }
		if ( !_sFile.Read( _stfoAudioOptions.dEndParm ) ) { return false; }

		if ( !_sFile.Read( _stfoAudioOptions.ui64MetaParm ) ) { return false; }
		if ( !_sFile.Read( _stfoAudioOptions.i32MetaFormat ) ) { return false; }
		if ( !_sFile.Read( _stfoAudioOptions.bMetaEnabled ) ) { return false; }
		return true;
	}

	/**
	 * Saves audio stream-to-file settings.
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _stfoAudioOptions The audio options to write to the settings data.
	 * \return Returns true if the settings data was saved.
	 */
	bool CBeesNes::SaveAudioStreamSettings( CStream &_sFile, CWavFile::LSN_STREAM_TO_FILE_OPTIONS &_stfoAudioOptions ) {
		if ( !_sFile.WriteStringU16( _stfoAudioOptions.wsPath ) ) { return false; }
		if ( !_sFile.Write( _stfoAudioOptions.bEnabled ) ) { return false; }
		if ( !_sFile.Write( _stfoAudioOptions.bDither ) ) { return false; }
		if ( !_sFile.Write( _stfoAudioOptions.fFormat ) ) { return false; }
		if ( !_sFile.Write( _stfoAudioOptions.ui32Bits ) ) { return false; }

		if ( !_sFile.Write( _stfoAudioOptions.scStartCondition ) ) { return false; }
		if ( !_sFile.Write( _stfoAudioOptions.ui64StartParm ) ) { return false; }
		if ( !_sFile.Write( _stfoAudioOptions.dStartParm ) ) { return false; }

		if ( !_sFile.Write( _stfoAudioOptions.seEndCondition ) ) { return false; }
		if ( !_sFile.Write( _stfoAudioOptions.ui64EndParm ) ) { return false; }
		if ( !_sFile.Write( _stfoAudioOptions.dEndParm ) ) { return false; }

		if ( !_sFile.Write( _stfoAudioOptions.ui64MetaParm ) ) { return false; }
		if ( !_sFile.Write( _stfoAudioOptions.i32MetaFormat ) ) { return false; }
		if ( !_sFile.Write( _stfoAudioOptions.bMetaEnabled ) ) { return false; }
		return true;
	}

	/**
	 * Loads WAV Editor window settings.
	 *
	 * \param _ui32Version The file version.
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _wewoOptions The WAV Editor window settings into which to load the settings data.
	 * \return Returns true if the settings data was loaded.
	 */
	bool CBeesNes::LoadWavEditorWindowSettings( uint32_t /*_ui32Version*/, CStream &_sFile, LSN_WAV_EDITOR_WINDOW_OPTIONS &_wewoOptions ) {
		_wewoOptions = LSN_WAV_EDITOR_WINDOW_OPTIONS();
		try {
			_wewoOptions.vPerFileOptions.resize( 1 );
		}
		catch ( ... ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.vPerFileOptions[0].wsPreFadeDur ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.vPerFileOptions[0].wsFadeDur ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.vPerFileOptions[0].wsOpeningSilence ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.vPerFileOptions[0].wsTrailingSilence ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.wsMainsHumVolume ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.wsWhiteNoiseVolume ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.wsGuassianNoiseBandwidth ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.wsGuassianNoiseTemperature ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.wsGuassianNoiseResistance ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.vPerFileOptions[0].wsActualHz ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.vPerFileOptions[0].wsCharVolume ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.vPerFileOptions[0].wsCharLpfHz ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.vPerFileOptions[0].wsCharHpf0Hz ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.vPerFileOptions[0].wsCharHpf1Hz ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.vPerFileOptions[0].wsCharHpf2Hz ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.vPerFileOptions[0].wsCharLpfFall ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.vPerFileOptions[0].wsCharHpf0Fall ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.vPerFileOptions[0].wsCharHpf1Fall ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.vPerFileOptions[0].wsCharHpf2Fall ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.vPerFileOptions[0].wsArtist ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.vPerFileOptions[0].wsAlbum ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.vPerFileOptions[0].wsYear ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.vPerFileOptions[0].wsComment ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.wsAbsoluteVolume ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.wsNormalizeVolume ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.wsLoudnessVolume ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.wsOutputHz ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.wsOutputFolder ) ) { return false; }
		if ( !_sFile.Read( _wewoOptions.vPerFileOptions[0].bLoop ) ) { return false; }
		if ( !_sFile.Read( _wewoOptions.vPerFileOptions[0].ui32ActualHz ) ) { return false; }
		if ( !_sFile.Read( _wewoOptions.vPerFileOptions[0].ui32CharPreset ) ) { return false; }
		if ( !_sFile.Read( _wewoOptions.vPerFileOptions[0].bInvert ) ) { return false; }
		if ( !_sFile.Read( _wewoOptions.vPerFileOptions[0].bLpf ) ) { return false; }
		if ( !_sFile.Read( _wewoOptions.vPerFileOptions[0].bHpf0 ) ) { return false; }
		if ( !_sFile.Read( _wewoOptions.vPerFileOptions[0].bHpf1 ) ) { return false; }
		if ( !_sFile.Read( _wewoOptions.vPerFileOptions[0].bHpf2 ) ) { return false; }

		if ( !_sFile.Read( _wewoOptions.vPerFileOptions[0].ui8LpfType ) ) { return false; }
		if ( !_sFile.Read( _wewoOptions.vPerFileOptions[0].ui8Hpf0Type ) ) { return false; }
		if ( !_sFile.Read( _wewoOptions.vPerFileOptions[0].ui8Hpf1Type ) ) { return false; }
		if ( !_sFile.Read( _wewoOptions.vPerFileOptions[0].ui8Hpf2Type ) ) { return false; }

		if ( !_sFile.Read( _wewoOptions.bMainsHum ) ) { return false; }
		if ( !_sFile.Read( _wewoOptions.bWhiteNoise ) ) { return false; }
		if ( !_sFile.Read( _wewoOptions.bDither ) ) { return false; }

		if ( !_sFile.Read( _wewoOptions.bAbsolute ) ) { return false; }
		if ( !_sFile.Read( _wewoOptions.bNormalize ) ) { return false; }
		if ( !_sFile.Read( _wewoOptions.bLoudness ) ) { return false; }

		if ( !_sFile.Read( _wewoOptions.ui32MainsHum ) ) { return false; }
		if ( !_sFile.Read( _wewoOptions.ui32WhiteNoise ) ) { return false; }
		if ( !_sFile.Read( _wewoOptions.ui32OutFormat ) ) { return false; }
		if ( !_sFile.Read( _wewoOptions.ui32OutBits ) ) { return false; }
		if ( !_sFile.Read( _wewoOptions.ui32Stereo ) ) { return false; }

		if ( !_sFile.Read( _wewoOptions.bNumbered ) ) { return false; }

		if ( !_sFile.ReadStringU16( _wewoOptions.wsLastWavFolder ) ) { return false; }
		if ( !_sFile.ReadStringU16( _wewoOptions.wsLastMetaFolder ) ) { return false; }

		if ( !_sFile.Read( _wewoOptions.vPerFileOptions[0].bLockVol ) ) { return false; }

		if ( !_sFile.ReadStringU16( _wewoOptions.wsLastProjectsFolder ) ) { return false; }

		if ( !_sFile.Read( _wewoOptions.vPerFileOptions[0].bSunsoft5b ) ) { return false; }
		return true;
	}

	/**
	 * Saves WAV Editor window settings.
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _wewoOptions The WAV Editor window settings to write to the settings data.
	 * \return Returns true if the settings data was saved.
	 */
	bool CBeesNes::SaveWavEditorWindowSettings( CStream &_sFile, const LSN_WAV_EDITOR_WINDOW_OPTIONS &_wewoOptions ) {
		LSN_WAV_EDITOR_WINDOW_OPTIONS::LSN_PER_FILE pfTmp = LSN_WAV_EDITOR_WINDOW_OPTIONS::LSN_PER_FILE();
		if ( _wewoOptions.vPerFileOptions.size() ) {
			pfTmp = _wewoOptions.vPerFileOptions[0];
		}
		if ( !_sFile.WriteStringU16( pfTmp.wsPreFadeDur ) ) { return false; }
		if ( !_sFile.WriteStringU16( pfTmp.wsFadeDur ) ) { return false; }
		if ( !_sFile.WriteStringU16( pfTmp.wsOpeningSilence ) ) { return false; }
		if ( !_sFile.WriteStringU16( pfTmp.wsTrailingSilence ) ) { return false; }
		if ( !_sFile.WriteStringU16( _wewoOptions.wsMainsHumVolume ) ) { return false; }
		if ( !_sFile.WriteStringU16( _wewoOptions.wsWhiteNoiseVolume ) ) { return false; }
		if ( !_sFile.WriteStringU16( _wewoOptions.wsGuassianNoiseBandwidth ) ) { return false; }
		if ( !_sFile.WriteStringU16( _wewoOptions.wsGuassianNoiseTemperature ) ) { return false; }
		if ( !_sFile.WriteStringU16( _wewoOptions.wsGuassianNoiseResistance ) ) { return false; }
		if ( !_sFile.WriteStringU16( pfTmp.wsActualHz ) ) { return false; }
		if ( !_sFile.WriteStringU16( pfTmp.wsCharVolume ) ) { return false; }
		if ( !_sFile.WriteStringU16( pfTmp.wsCharLpfHz ) ) { return false; }
		if ( !_sFile.WriteStringU16( pfTmp.wsCharHpf0Hz ) ) { return false; }
		if ( !_sFile.WriteStringU16( pfTmp.wsCharHpf1Hz ) ) { return false; }
		if ( !_sFile.WriteStringU16( pfTmp.wsCharHpf2Hz ) ) { return false; }
		if ( !_sFile.WriteStringU16( pfTmp.wsCharLpfFall ) ) { return false; }
		if ( !_sFile.WriteStringU16( pfTmp.wsCharHpf0Fall ) ) { return false; }
		if ( !_sFile.WriteStringU16( pfTmp.wsCharHpf1Fall ) ) { return false; }
		if ( !_sFile.WriteStringU16( pfTmp.wsCharHpf2Fall ) ) { return false; }
		if ( !_sFile.WriteStringU16( pfTmp.wsArtist ) ) { return false; }
		if ( !_sFile.WriteStringU16( pfTmp.wsAlbum ) ) { return false; }
		if ( !_sFile.WriteStringU16( pfTmp.wsYear ) ) { return false; }
		if ( !_sFile.WriteStringU16( pfTmp.wsComment ) ) { return false; }
		if ( !_sFile.WriteStringU16( _wewoOptions.wsAbsoluteVolume ) ) { return false; }
		if ( !_sFile.WriteStringU16( _wewoOptions.wsNormalizeVolume ) ) { return false; }
		if ( !_sFile.WriteStringU16( _wewoOptions.wsLoudnessVolume ) ) { return false; }
		if ( !_sFile.WriteStringU16( _wewoOptions.wsOutputHz ) ) { return false; }
		if ( !_sFile.WriteStringU16( _wewoOptions.wsOutputFolder ) ) { return false; }
		if ( !_sFile.Write( pfTmp.bLoop ) ) { return false; }
		if ( !_sFile.Write( pfTmp.ui32ActualHz ) ) { return false; }
		if ( !_sFile.Write( pfTmp.ui32CharPreset ) ) { return false; }
		if ( !_sFile.Write( pfTmp.bInvert ) ) { return false; }
		if ( !_sFile.Write( pfTmp.bLpf ) ) { return false; }
		if ( !_sFile.Write( pfTmp.bHpf0 ) ) { return false; }
		if ( !_sFile.Write( pfTmp.bHpf1 ) ) { return false; }
		if ( !_sFile.Write( pfTmp.bHpf2 ) ) { return false; }

		if ( !_sFile.Write( pfTmp.ui8LpfType ) ) { return false; }
		if ( !_sFile.Write( pfTmp.ui8Hpf0Type ) ) { return false; }
		if ( !_sFile.Write( pfTmp.ui8Hpf1Type ) ) { return false; }
		if ( !_sFile.Write( pfTmp.ui8Hpf2Type ) ) { return false; }

		if ( !_sFile.Write( _wewoOptions.bMainsHum ) ) { return false; }
		if ( !_sFile.Write( _wewoOptions.bWhiteNoise ) ) { return false; }
		if ( !_sFile.Write( _wewoOptions.bDither ) ) { return false; }

		if ( !_sFile.Write( _wewoOptions.bAbsolute ) ) { return false; }
		if ( !_sFile.Write( _wewoOptions.bNormalize ) ) { return false; }
		if ( !_sFile.Write( _wewoOptions.bLoudness ) ) { return false; }

		if ( !_sFile.Write( _wewoOptions.ui32MainsHum ) ) { return false; }
		if ( !_sFile.Write( _wewoOptions.ui32WhiteNoise ) ) { return false; }
		if ( !_sFile.Write( _wewoOptions.ui32OutFormat ) ) { return false; }
		if ( !_sFile.Write( _wewoOptions.ui32OutBits ) ) { return false; }
		if ( !_sFile.Write( _wewoOptions.ui32Stereo ) ) { return false; }

		if ( !_sFile.Write( _wewoOptions.bNumbered ) ) { return false; }

		if ( !_sFile.WriteStringU16( _wewoOptions.wsLastWavFolder ) ) { return false; }
		if ( !_sFile.WriteStringU16( _wewoOptions.wsLastMetaFolder ) ) { return false; }

		if ( !_sFile.Write( pfTmp.bLockVol ) ) { return false; }

		if ( !_sFile.WriteStringU16( _wewoOptions.wsLastProjectsFolder ) ) { return false; }

		if ( !_sFile.Write( pfTmp.bSunsoft5b ) ) { return false; }
		return true;
	}

	/**
	 * Loads video-export settings.
	 *
	 * \param _ui32Version The file version.
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _veoOptions The video-export settings into which to load the settings data.
	 * \return Returns true if the settings data was loaded.
	 */
	bool CBeesNes::LoadVideoExportSettings( uint32_t _ui32Version, CStream &_sFile, LSN_VIDEO_EXPORT_OPTIONS &_veoOptions ) {
		_veoOptions = LSN_VIDEO_EXPORT_OPTIONS();

		// Formats are stored by name so that adding, removing, or reordering formats does not scramble the settings.
		std::string sId;
		if ( !_sFile.ReadString( sId ) ) { return false; }
		LSN_VIDEO_FORMAT vfFormat = CVideoFormat::FromIdStr( sId.c_str() );
		if ( vfFormat != LSN_VF_TOTAL ) { _veoOptions.vfFormat = vfFormat; }
		if ( !_sFile.Read( _veoOptions.bInterpolateFrames ) ) { return false; }

		if ( _ui32Version >= 2 ) {
			if ( !_sFile.ReadStringU16( _veoOptions.wsOutputFolder ) ) { return false; }
			if ( !_sFile.ReadStringU16( _veoOptions.wsFfmpegPath ) ) { return false; }
			uint8_t ui8Cond;
			if ( !_sFile.Read( ui8Cond ) ) { return false; }
			_veoOptions.scStart = ui8Cond < LSN_VIDEO_EXPORT_OPTIONS::LSN_VSC_TOTAL ? LSN_VIDEO_EXPORT_OPTIONS::LSN_START_CONDITION( ui8Cond ) : LSN_VIDEO_EXPORT_OPTIONS::LSN_VSC_NONE;
			if ( !_sFile.Read( _veoOptions.ui64StartFrame ) ) { return false; }
			if ( !_sFile.Read( ui8Cond ) ) { return false; }
			_veoOptions.ecEnd = ui8Cond < LSN_VIDEO_EXPORT_OPTIONS::LSN_VEC_TOTAL ? LSN_VIDEO_EXPORT_OPTIONS::LSN_END_CONDITION( ui8Cond ) : LSN_VIDEO_EXPORT_OPTIONS::LSN_VEC_NONE;
			if ( !_sFile.Read( _veoOptions.ui64EndFrame ) ) { return false; }
			if ( !_sFile.Read( _veoOptions.dEndSeconds ) ) { return false; }
			if ( !(_veoOptions.dEndSeconds >= 0.0 && _veoOptions.dEndSeconds < 1.0e9) ) { _veoOptions.dEndSeconds = 0.0; }
			for ( std::vector<std::wstring> * pvHistory : { &_veoOptions.vStartHistory, &_veoOptions.vEndHistory } ) {
				uint32_t ui32Size;
				if ( !_sFile.ReadUi32( ui32Size ) ) { return false; }
				if ( ui32Size > 1024 ) { return false; }
				try {
					(*pvHistory).resize( ui32Size );
				}
				catch ( ... ) { return false; }
				for ( uint32_t J = 0; J < ui32Size; ++J ) {
					if ( !_sFile.ReadStringU16( (*pvHistory)[J] ) ) { return false; }
				}
			}
		}

		uint32_t ui32Total;
		if ( !_sFile.ReadUi32( ui32Total ) ) { return false; }
		for ( uint32_t I = 0; I < ui32Total; ++I ) {
			LSN_VIDEO_EXPORT_OPTIONS::LSN_FORMAT_OPTIONS foTmp;
			std::string sPixelFormat, sAudioCodec;
			if ( !_sFile.ReadString( sId ) ) { return false; }
			if ( _ui32Version >= 2 ) {
				if ( !_sFile.Read( foTmp.ui32FrameRateNum ) ) { return false; }
				if ( !_sFile.Read( foTmp.ui32FrameRateDen ) ) { return false; }
			}
			else {
				// Version 1 stored the frame rate as a double (0.0 = match the console).
				double dFrameRate;
				if ( !_sFile.Read( dFrameRate ) ) { return false; }
				CVideoExporter::LSN_RATE rRate = CVideoExporter::ToRate( dFrameRate, 0 );
				foTmp.ui32FrameRateNum = rRate.ui32Num;
				foTmp.ui32FrameRateDen = rRate.ui32Den;
			}
			if ( !_sFile.Read( foTmp.i32Quality ) ) { return false; }
			if ( !_sFile.Read( foTmp.i32AltQuality ) ) { return false; }
			if ( !_sFile.Read( foTmp.ui32Preset ) ) { return false; }
			if ( !_sFile.Read( foTmp.ui32AudioBitrate ) ) { return false; }
			if ( !_sFile.ReadString( sPixelFormat ) ) { return false; }
			if ( !_sFile.ReadString( sAudioCodec ) ) { return false; }
			if ( !_sFile.Read( foTmp.bUseAltQuality ) ) { return false; }
			if ( !_sFile.Read( foTmp.bLossless ) ) { return false; }

			vfFormat = CVideoFormat::FromIdStr( sId.c_str() );
			if ( vfFormat == LSN_VF_TOTAL ) { continue; }		// A format that no longer exists.
			foTmp.vpfPixelFormat = CVideoFormat::PixelFormatFromFfmpegName( sPixelFormat.c_str() );
			foTmp.vacAudioCodec = CVideoFormat::AudioCodecFromFfmpegName( sAudioCodec.c_str() );
			foTmp.Validate( vfFormat );
			_veoOptions.foFormat[vfFormat] = foTmp;
		}
		return true;
	}

	/**
	 * Saves video-export settings.
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _veoOptions The video-export settings to write to the settings data.
	 * \return Returns true if the settings data was saved.
	 */
	bool CBeesNes::SaveVideoExportSettings( CStream &_sFile, const LSN_VIDEO_EXPORT_OPTIONS &_veoOptions ) {
		if ( !_sFile.WriteString( reinterpret_cast<const char8_t *>(CVideoFormat::IdStr( _veoOptions.vfFormat )) ) ) { return false; }
		if ( !_sFile.Write( _veoOptions.bInterpolateFrames ) ) { return false; }
		if ( !_sFile.WriteStringU16( _veoOptions.wsOutputFolder ) ) { return false; }
		if ( !_sFile.WriteStringU16( _veoOptions.wsFfmpegPath ) ) { return false; }
		if ( !_sFile.Write( uint8_t( _veoOptions.scStart ) ) ) { return false; }
		if ( !_sFile.Write( _veoOptions.ui64StartFrame ) ) { return false; }
		if ( !_sFile.Write( uint8_t( _veoOptions.ecEnd ) ) ) { return false; }
		if ( !_sFile.Write( _veoOptions.ui64EndFrame ) ) { return false; }
		if ( !_sFile.Write( _veoOptions.dEndSeconds ) ) { return false; }
		for ( const std::vector<std::wstring> * pvHistory : { &_veoOptions.vStartHistory, &_veoOptions.vEndHistory } ) {
			if ( !_sFile.WriteUi32( uint32_t( (*pvHistory).size() ) ) ) { return false; }
			for ( size_t J = 0; J < (*pvHistory).size(); ++J ) {
				if ( !_sFile.WriteStringU16( (*pvHistory)[J] ) ) { return false; }
			}
		}

		if ( !_sFile.WriteUi32( LSN_VF_TOTAL ) ) { return false; }
		for ( uint16_t I = 0; I < LSN_VF_TOTAL; ++I ) {
			const LSN_VIDEO_EXPORT_OPTIONS::LSN_FORMAT_OPTIONS &foThis = _veoOptions.foFormat[I];
			const LSN_VIDEO_PIXEL_FORMAT_DATA * pvpfdPixel = CVideoFormat::PixelFormatData( foThis.vpfPixelFormat );
			const LSN_VIDEO_AUDIO_CODEC_DATA * pvacdAudio = CVideoFormat::AudioCodecData( foThis.vacAudioCodec );
			if ( !_sFile.WriteString( reinterpret_cast<const char8_t *>(CVideoFormat::IdStr( LSN_VIDEO_FORMAT( I ) )) ) ) { return false; }
			if ( !_sFile.Write( foThis.ui32FrameRateNum ) ) { return false; }
			if ( !_sFile.Write( foThis.ui32FrameRateDen ) ) { return false; }
			if ( !_sFile.Write( foThis.i32Quality ) ) { return false; }
			if ( !_sFile.Write( foThis.i32AltQuality ) ) { return false; }
			if ( !_sFile.Write( foThis.ui32Preset ) ) { return false; }
			if ( !_sFile.Write( foThis.ui32AudioBitrate ) ) { return false; }
			if ( !_sFile.WriteString( reinterpret_cast<const char8_t *>(pvpfdPixel ? (*pvpfdPixel).pcFfmpegName : "") ) ) { return false; }
			if ( !_sFile.WriteString( reinterpret_cast<const char8_t *>(pvacdAudio ? (*pvacdAudio).pcEncoder : "") ) ) { return false; }
			if ( !_sFile.Write( foThis.bUseAltQuality ) ) { return false; }
			if ( !_sFile.Write( foThis.bLossless ) ) { return false; }
		}
		return true;
	}

	/**
	 * Adds or move to the top a given file path.
	 * 
	 * \param _s16Path The file path to add or move to the top.
	 **/
	void CBeesNes::AddPath( const std::u16string &_s16Path ) {
#ifdef LSN_WINDOWS
		std::u16string s16Normalized = CUtilities::Replace( _s16Path, u'/', u'\\' );
#else
		const std::u16string & s16Normalized = _s16Path;
#endif	// #ifdef LSN_WINDOWS
		// 2 types of culling owing to the use of ZIP files.
#ifdef LSN_WINDOWS
		for ( auto I = m_vRecentFiles.size(); I--; ) {
			if ( CSTR_EQUAL == ::CompareStringEx( LOCALE_NAME_INVARIANT, NORM_IGNORECASE, reinterpret_cast<LPCWCH>(s16Normalized.c_str()), -1, reinterpret_cast<LPCWCH>(m_vRecentFiles[I].c_str()), -1, NULL, NULL, NULL ) ) {
				m_vRecentFiles.erase( m_vRecentFiles.begin() + I );
			}
		}
#else
		while ( true ) {
			auto I = std::find( m_vRecentFiles.begin(), m_vRecentFiles.end(), s16Normalized );
			if ( m_vRecentFiles.end() != I ) {
				m_vRecentFiles.erase( I );
			}
			else { break; }
		}
#endif	// #ifdef LSN_WINDOWS

		
		if ( CUtilities::LastChar( s16Normalized ) == u'}' ) {
			CUtilities::LSN_FILE_PATHS fpDecPathI;
			CUtilities::DeconstructFilePath( s16Normalized, fpDecPathI );
			fpDecPathI.u16sPath.pop_back();
			std::filesystem::path pPathI( fpDecPathI.u16sPath );
			for ( size_t I = 0; I < m_vRecentFiles.size(); ++I ) {
				if ( CUtilities::LastChar( m_vRecentFiles[I] ) == u'}' ) {
					CUtilities::LSN_FILE_PATHS fpDecPathJ;
					CUtilities::DeconstructFilePath( m_vRecentFiles[I], fpDecPathJ );
					fpDecPathJ.u16sPath.pop_back();
					std::filesystem::path pPathJ( fpDecPathJ.u16sPath );

					try {
						if ( std::filesystem::equivalent( pPathI, pPathJ ) ) {
							m_vRecentFiles.erase( m_vRecentFiles.begin() + I-- );
						}
					}
					catch ( ... ) {}

#ifdef LSN_WINDOWS
					if ( CSTR_EQUAL == ::CompareStringEx( LOCALE_NAME_INVARIANT, NORM_IGNORECASE, reinterpret_cast<LPCWCH>(fpDecPathI.u16sFile.c_str()), -1, reinterpret_cast<LPCWCH>(fpDecPathJ.u16sFile.c_str()), -1, NULL, NULL, NULL ) ) {
						m_vRecentFiles.erase( m_vRecentFiles.begin() + I );
					}
#else
					if ( fpDecPathI.u16sFile == fpDecPathJ.u16sFile ) {
						m_vRecentFiles.erase( m_vRecentFiles.begin() + I );
					}
					else {
						try {
							if ( std::filesystem::equivalent( std::filesystem::path( fpDecPathI.u16sFile ), std::filesystem::path( fpDecPathJ.u16sFile ) ) ) {
								m_vRecentFiles.erase( m_vRecentFiles.begin() + I-- );
							}
						}
						catch ( ... ) {}
					}
#endif	// #ifdef LSN_WINDOWS


				}
			}
		}
		else {
			std::filesystem::path pPathI( s16Normalized );
			for ( size_t I = 0; I < m_vRecentFiles.size(); ++I ) {
				if ( CUtilities::LastChar( m_vRecentFiles[I] ) != u'}' ) {
					std::filesystem::path pPathJ( m_vRecentFiles[I] );
					try {
						if ( std::filesystem::equivalent( pPathI, pPathJ ) ) {
							m_vRecentFiles.erase( m_vRecentFiles.begin() + I-- );
						}
					}
					catch ( ... ) {}
				}
			}
		}
		m_vRecentFiles.insert( m_vRecentFiles.begin(), s16Normalized );
		while ( m_vRecentFiles.size() > m_ui32RecentLimit ) { m_vRecentFiles.pop_back(); }
	}

}	// namespace lsn
