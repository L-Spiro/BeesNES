#ifdef LSN_USE_WINDOWS

/**
 * Copyright L. Spiro 2022
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The main window of the emulator.
 */

/**
 * First because of:
 *	1>C:\Program Files (x86)\Windows Kits\10\Include\10.0.19041.0\um\objidlbase.h(7882,79): error C2872: 'byte': ambiguous symbol
 *	1>C:\Program Files (x86)\Windows Kits\10\Include\10.0.19041.0\shared\rpcndr.h(191,23): message : could be 'unsigned char byte'
 *	1>T:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\MSVC\14.31.31103\include\cstddef(28,12): message : or       'std::byte'
 **/
#include <LSWWin.h>
#include <shellapi.h>
#include <shlwapi.h>

#include "LSNMainWindow.h"
#include "../../File/LSNStdFile.h"
#include "../../File/LSNZipFile.h"
#include "../../Input/LSNDirectInput8.h"
#include "../../Localization/LSNLocalization.h"
#include "../../MhsX/LSNMhsXExports.h"
#include "../../Utilities/LSNScopedNoSubnormals.h"
#include "../../Utilities/LSNUtilities.h"
#include "../Audio/LSNAudioOptionsWindowLayout.h"
#include "../VideoOptions/LSNVideoOptionsWindowLayout.h"
#include "../About/LSNAboutWindowLayout.h"
#include "../Cheats/LSNCheatsWindowLayout.h"
#include "../Input/LSNInputWindowLayout.h"
#include "../Layout/LSNLayoutManager.h"
#include "../Patch/LSNPatchWindowLayout.h"
#include "../InputMovie/LSNInputMovieWindowLayout.h"
#include "../SelectRom/LSNSelectRomDialogLayout.h"
#include "../VideoRecording/LSNVideoRecordingWindowLayout.h"
#include "../WavEditor/LSNWavEditorWindowLayout.h"
#include "../WinUtilities/LSNWinUtilities.h"
#include "LSNMainWindowLayout.h"
#include <Rebar/LSWRebar.h>
#include <StatusBar/LSWStatusBar.h>
#include <ToolBar/LSWToolBar.h>

#include <commdlg.h>
#include <dbt.h>
#include <filesystem>
#include <format>
#include <hidpi.h>

#include "../../../resource.h"




namespace lsn {

	CMainWindow::CMainWindow( const lsw::LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) :
		lsw::CMainWindow( _wlLayout, _pwParent, _bCreateWidget, _hMenu, _ui64Data ),
		m_bnEmulator( this, this ),
		m_aiThreadState( LSN_TS_INACTIVE ),
		m_pabIsAlive( reinterpret_cast<std::atomic_bool *>(_ui64Data) ),
		m_bMaximized( false ),
		m_psbCachedBar( nullptr ) {
		(*m_pabIsAlive) = true;
		m_bnEmulator.HotkeyManager().SetWindow( Wnd() );

#ifdef LSN_DX9
		CDx9FilterBase::SetRenderWindowParent( this );
#endif	// #ifdef LSN_DX9
#ifdef LSN_DX12
		CDx12FilterBase::SetRenderWindowParent( this );
#endif	// #ifdef LSN_DX12
#ifdef LSN_VULKAN1
		CVulkanFilterBase::SetRenderWindowParent( this );
#endif	// #ifdef LSN_VULKAN1

#if 0
		bool bDx9 = CDirectX9::Supported();
		bool bDx12 = CDirectX12::Supported();
		bool bVulkan = CVulkan::Supported();


		for ( size_t I = 0; I < 1000000; ++I ) {
			/*CDirectX12Device dx9dDevice = CDirectX12Device();
			bool bLoaded = dx9dDevice.Create( Wnd(), "" );*/
			CVulkanDevice dx9dDevice = CVulkanDevice();
			bool bLoaded = dx9dDevice.Create( Wnd(), "" );
			/*{
				CDirectX9::Supported();
				CDirectX12::Supported();
				CVulkan::Supported();
			}
			{
				lsw::LSW_HMODULE hLib( "d3d9.dll" );
			}*/
			//CDirectX9Device dx9dDevice = CDirectX9Device();
			//bool bLoaded = dx9dDevice.Create( Wnd(), "" );
		}
#endif

		// Now that enough time has passed, it is probably safe to attempt to test GPU API's for support.
		//	My only concern is that for other people, even supported GPU API's seem to fail to initialize
		//	at start on their machines, and I can't reproduce it to know where the issue lies.
#if defined( LSN_DX9 ) || defined( LSN_DX12 ) || defined( LSN_VULKAN1 )
		HMENU hMenu = ::GetMenu( Wnd() );
		if ( hMenu ) {
			UINT uiMenuLoc;
			HMENU hTarget = NULL;
#if defined( LSN_DX9 )
			if ( (hTarget = lsw::CHelpers::FindMenuParentByCommand( hMenu, CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_NTSC_BLARGG_UPSCALED, uiMenuLoc )) != NULL ) {
				if ( !lsn::CDirectX9::Supported() ) {
					::DeleteMenu( hTarget, uiMenuLoc, MF_BYPOSITION );
					m_bnEmulator.SetCurFilter( CBeesNes::Direct3D9FilterToSoftware( m_bnEmulator.GetCurFilter() ) );
					lsw::CHelpers::SanitizeMenuSeparators( hTarget );
				}
			}
#endif	// #if defined( LSN_DX9 )
#if defined( LSN_DX12 )
			if ( (hTarget = lsw::CHelpers::FindMenuParentByCommand( hMenu, CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_NTSC_BLARGG_UPSCALED, uiMenuLoc )) != NULL ) {
				if ( !lsn::CDirectX12::Supported() ) {
					::DeleteMenu( hTarget, uiMenuLoc, MF_BYPOSITION );
					m_bnEmulator.SetCurFilter( CBeesNes::Direct3D12FilterToSoftware( m_bnEmulator.GetCurFilter() ) );
					lsw::CHelpers::SanitizeMenuSeparators( hTarget );
				}
			}
#endif	// #if defined( LSN_DX12 )
#if defined( LSN_VULKAN1 )
			if ( (hTarget = lsw::CHelpers::FindMenuParentByCommand( hMenu, CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_NTSC_BLARGG_UPSCALED, uiMenuLoc )) != NULL ) {
				if ( !lsn::CVulkan::Supported() ) {
					::DeleteMenu( hTarget, uiMenuLoc, MF_BYPOSITION );
					m_bnEmulator.SetCurFilter( CBeesNes::Vulkan1FilterToSoftware( m_bnEmulator.GetCurFilter() ) );
					lsw::CHelpers::SanitizeMenuSeparators( hTarget );
				}
			}
#endif	// #if defined( LSN_VULKAN1 )
		}
#endif	// #if defined( LSN_DX9 ) || defined( LSN_DX12 ) || defined( LSN_VULKAN1 )

		std::wstring wsBuffer;
		const DWORD dwSize = 0xFFFF;
		wsBuffer.resize( dwSize + 1 ); 
		::GetModuleFileNameW( NULL, wsBuffer.data(), dwSize );
		PWSTR pwsEnd = std::wcsrchr( wsBuffer.data(), L'\\' ) + 1;
		std::wstring wsRoot = wsBuffer.substr( 0, pwsEnd - wsBuffer.data() );

		m_bnEmulator.SetFolder( wsRoot.c_str() );
		m_bnEmulator.SetExportRedrawFunc( ExportRedraw, this );
		m_bnEmulator.LoadSettings();
		m_bnEmulator.SetCurFilter( m_bnEmulator.Options().fFilter );

		SetIcons( reinterpret_cast<HICON>(::LoadImageW( CBase::GetModuleHandleW( nullptr ), MAKEINTRESOURCEW( IDI_ICON2 ), IMAGE_ICON, 0, 0, LR_LOADTRANSPARENT )),
			reinterpret_cast<HICON>(::LoadImageW( CBase::GetModuleHandleW( nullptr ), MAKEINTRESOURCEW( IDI_ICON1 ), IMAGE_ICON, 0, 0, LR_LOADTRANSPARENT )) );

		// Create the basic render target.
		m_biBlitInfo.bmiHeader.biSize = sizeof( BITMAPINFOHEADER );
		m_biBlitInfo.bmiHeader.biWidth = 0;
		m_biBlitInfo.bmiHeader.biHeight = 0;
		m_biBlitInfo.bmiHeader.biPlanes = 1;
		m_biBlitInfo.bmiHeader.biBitCount = 32;
		m_biBlitInfo.bmiHeader.biCompression = BI_RGB;
		m_biBlitInfo.bmiHeader.biSizeImage = DWORD( CFilterBase::RowStride( m_biBlitInfo.bmiHeader.biWidth, m_biBlitInfo.bmiHeader.biBitCount ) * m_biBlitInfo.bmiHeader.biHeight );
		m_biBlitInfo.bmiHeader.biXPelsPerMeter = 0;
		m_biBlitInfo.bmiHeader.biYPelsPerMeter = 0;
		m_biBlitInfo.bmiHeader.biClrUsed = 0;
		m_biBlitInfo.bmiHeader.biClrImportant = 0;
		
		m_biBarInfo.bmiHeader.biSize = sizeof( BITMAPINFOHEADER );
		m_biBarInfo.bmiHeader.biWidth = 16;
		m_biBarInfo.bmiHeader.biHeight = 16;
		m_biBarInfo.bmiHeader.biPlanes = 1;
		m_biBarInfo.bmiHeader.biBitCount = 24;
		m_biBarInfo.bmiHeader.biCompression = BI_RGB;
		m_biBarInfo.bmiHeader.biSizeImage = DWORD( CFilterBase::RowStride( m_biBarInfo.bmiHeader.biWidth, m_biBarInfo.bmiHeader.biBitCount ) * m_biBarInfo.bmiHeader.biHeight );
		m_biBarInfo.bmiHeader.biXPelsPerMeter = 0;
		m_biBarInfo.bmiHeader.biYPelsPerMeter = 0;
		m_biBarInfo.bmiHeader.biClrUsed = 0;
		m_biBarInfo.bmiHeader.biClrImportant = 0;
		m_vBars.resize( m_biBarInfo.bmiHeader.biSizeImage );
		//::memset( m_vBars.data(), 0x7F, m_vBars.size() );

		UpdatedConsolePointer( false );
		
		{
			// Center it in the screen.
			LSW_RECT rFinal = FinalWindowRect();
			LSW_RECT rDesktop;
			if ( ::SystemParametersInfoW( SPI_GETWORKAREA, 0, &rDesktop, 0 ) ) {
			//if ( ::GetWindowRect( ::GetDesktopWindow(), &rDesktop ) ) {
				rDesktop.left = (rDesktop.Width() - rFinal.Width()) / 2;
				rDesktop.top = (rDesktop.Height() - rFinal.Height()) / 2;
				::MoveWindow( Wnd(), rDesktop.left, rDesktop.top, rFinal.Width(), rFinal.Height(), TRUE );
			}
		}

		//RegisterRawInput();
		ScanInputDevices();
		LockControllers();
		m_bnEmulator.UpdatePeripherals( m_pdi8cControllers );
		UnlockControllers();
		CMhsXExports::SetEmulator( &m_bnEmulator );
	}
	CMainWindow::~CMainWindow() {
		CMhsXExports::SetEmulator( nullptr );
		StopThread();
		DestroyControllers();
		m_bnEmulator.SaveSettings();
		m_bnEmulator.ShutDown();
		(*m_pabIsAlive) = false;

#ifdef LSN_DX9
		// Technically unnecessary, but it helps us find bugs related to resource management.  This should never fail.
		if ( !CDx9FilterBase::SetRenderWindowParent( NULL ) ) {
			lsn::DebugA( "\r\n* * * * * CDx9FilterBase::SetRenderWindowParent( NULL ) * * * * *\r\n\r\n" );
		}
#endif	// #ifdef LSN_DX9

#ifdef LSN_DX12
		// Technically unnecessary, but it helps us find bugs related to resource management.  This should never fail.
		if ( !CDx12FilterBase::SetRenderWindowParent( NULL ) ) {
			lsn::DebugA( "\r\n* * * * * CDx12FilterBase::SetRenderWindowParent( NULL ) * * * * *\r\n\r\n" );
		}
#endif	// #ifdef LSN_DX12

#ifdef LSN_VULKAN1
		// Technically unnecessary, but it helps us find bugs related to resource management.  This should never fail.
		if ( !CVulkanFilterBase::SetRenderWindowParent( NULL ) ) {
			lsn::DebugA( "\r\n* * * * * CVulkanFilterBase::SetRenderWindowParent( NULL ) * * * * *\r\n\r\n" );
		}
#endif	// #ifdef LSN_VULKAN1
	}

	// == Functions.
	/**
	 * The WM_INITDIALOG handler.
	 *
	 * \return Returns an LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CMainWindow::InitDialog() {
		lsw::CToolBar * plvToolBar = static_cast<lsw::CToolBar *>(FindChild( CWinUtilities::LSN_MWI_TOOLBAR0 ));
		lsw::CRebar * plvRebar = static_cast<lsw::CRebar *>(FindChild( CWinUtilities::LSN_MWI_REBAR0 ));


		// ==== TOOL BAR ==== //
		if ( plvToolBar ) {
			plvToolBar->SetImageList( 0, m_iImages );
//#define LSN_TOOL_STR( TXT )					reinterpret_cast<INT_PTR>(TXT)
#define LSN_TOOL_STR( TXT )						0
			const TBBUTTON bButtons[] = {
				// iBitmap							idCommand									fsState				fsStyle			bReserved	dwData	iString
				{ m_iImageMap[LSN_I_OPENROM],		CMainWindowLayout::LSN_MWMI_OPENROM,		TBSTATE_ENABLED,	BTNS_AUTOSIZE,	{ 0 },		0,		LSN_TOOL_STR( LSN_LSTR( LSN_OPEN__ROM ) ) },
				{ -1,								0,											TBSTATE_ENABLED,	BTNS_SEP,		{ 0 },		0,		0 },
				{ m_iImageMap[LSN_I_OPTIONS],		CMainWindowLayout::LSN_MWMI_OPTIONS,		TBSTATE_ENABLED,	BTNS_AUTOSIZE,	{ 0 },		0,		LSN_TOOL_STR( LSN_LSTR( LSN_OPTIONS ) ) },
			};
#undef LSN_TOOL_STR

			plvToolBar->AddButtons( bButtons, std::size( bButtons ) );
		}

		LSW_RECT rRebarRect = ClientRect( this );
		LONG lRebarHeight = 0;
		if ( plvRebar ) {
			plvRebar->SetImageList( m_iImages );
			{
				LSW_REBARBANDINFO riRebarInfo;
				riRebarInfo.SetColors( ::GetSysColor( COLOR_BTNTEXT ), ::GetSysColor( COLOR_BTNFACE ) );
				riRebarInfo.SetStyle( RBBS_CHILDEDGE |
				  RBBS_FIXEDBMP );
				 if ( plvToolBar ) {
					riRebarInfo.SetChild( plvToolBar->Wnd() );
				}
				riRebarInfo.SetChildSize( plvToolBar->GetMinBoundingRect().Width(), plvToolBar->GetMinBoundingRect().Height() );
				riRebarInfo.SetId( CWinUtilities::LSN_MWI_TOOLBAR0 );
				plvRebar->InsertBand( -1, riRebarInfo );
			}

			lRebarHeight = plvRebar->WindowRect( this ).Height();
		   ::MoveWindow( plvRebar->Wnd(), 0, 0, rRebarRect.Width(), lRebarHeight, FALSE );

			plvRebar->UpdateRects();
		}

		

		// ==== STATUS BAR ==== //
		m_psbCachedBar = StatusBar();
		m_rStatusBarRect.Zero();
		if ( m_psbCachedBar ) {
			const CStatusBar::LSW_STATUS_PART spParts[] = {
				{ rRebarRect.Width() - m_psbCachedBar->ClientRect( this ).Height() - 48, TRUE },
				{ rRebarRect.Width() - m_psbCachedBar->ClientRect( this ).Height(), TRUE },
			};
			m_psbCachedBar->SetParts( spParts, std::size( spParts ) );
			m_rStatusBarRect = m_psbCachedBar->WindowRect();
		}
		


		// ==== FINAL ==== //
		RegisterDeviceInterfaceToHwnd();
		UpdateOpenRecent();
		ForceSizeUpdate();
		
		LSW_RECT rPlacement = m_bnEmulator.Options().wpMainWindowPlacement.rcNormalPosition;
		if ( rPlacement.Width() && rPlacement.Height() ) {
			//::SetWindowPlacement( Wnd(), &m_bnEmulator.Options().wpMainWindowPlacement );
			::MoveWindow( Wnd(), rPlacement.left, rPlacement.top, rPlacement.Width(), rPlacement.Height(), TRUE );
		}
		else {
			LSW_RECT rScreen = FinalWindowRect();
			::MoveWindow( Wnd(), rScreen.left, rScreen.top, rScreen.Width(), rScreen.Height(), TRUE );
		}

		{
			std::filesystem::path pDatabase( m_bnEmulator.GetFolder() );
			pDatabase /= L"Database";
			std::filesystem::path pFastDatabase = pDatabase;
		
			pFastDatabase /= L"nes20db.lsdb";
			if ( !std::filesystem::exists( pFastDatabase ) ) {
				pDatabase /= L"nes20db.zip";
				std::wstring wsTitle = GetTextW();
				SetTextW( LSN_LSTR( LSN_PERFORMING_ONE_TIME_CONVERSION_OF_XML_DATABASE__PLEASE_WAIT_ ) );
				CDatabase::ConvertXmlDatabase( pDatabase, pFastDatabase );
				SetTextW( wsTitle.c_str() );
			}
			if ( std::filesystem::exists( pFastDatabase ) ) {
				CDatabase::LoadDatabase( pFastDatabase );
			}
		}

		// Nothing has been rendered yet, so the window shows whatever was on the screen.  Draw a black frame (0x0F) through the current filter.
		{
			bool bPrepared;
			{
				lsw::CCriticalSection::CEnterCrit ecCrit( m_csRenderCrit );
				bPrepared = m_bnEmulator.PrepareBlankFrame();
			}
			if ( bPrepared ) { RequestDraw(); }
		}
		return LSW_H_CONTINUE;
	}

	/**
	 * Handles the WM_COMMAND message.
	 *
	 * \param _wCtrlCode 0 = from menu, 1 = from accelerator, otherwise it is a Control-defined notification code.
	 * \param _wId The ID of the control if _wCtrlCode is not 0 or 1.
	 * \param _pwSrc The source control if _wCtrlCode is not 0 or 1.
	 * \return Returns an LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CMainWindow::Command( WORD /*_wCtrlCode*/, WORD _wId, CWidget * /*_pwSrc*/ ) {
		const CFilterBase::LSN_FILTERS fPrevFilter = m_bnEmulator.GetCurFilter();
		if ( _wId >= CMainWindowLayout::LSN_MWMI_SHOW_RECENT_BASE ) {
			_wId -= CMainWindowLayout::LSN_MWMI_SHOW_RECENT_BASE;
			if ( _wId < m_bnEmulator.RecentFiles().size() ) {
				if ( m_bnEmulator.RecentFiles()[_wId].size() ) {
					if ( m_bnEmulator.RecentFiles()[_wId][m_bnEmulator.RecentFiles()[_wId].size()-1] == u'}' ) {
						CUtilities::LSN_FILE_PATHS fpPath;
						CUtilities::DeconstructFilePath( m_bnEmulator.RecentFiles()[_wId], fpPath );
						fpPath.u16sPath.pop_back();	// Pops the trailing u'\\'.
						LoadZipRom( fpPath.u16sPath, fpPath.u16sFile );
					}
					else {
						lsn::CStdFile sfFile;
						std::u16string s16File = m_bnEmulator.RecentFiles()[_wId];
						if ( sfFile.Open( s16File.c_str() ) ) {
							std::vector<uint8_t> vExtracted;
							if ( sfFile.LoadToMemory( vExtracted ) ) {
								LoadRom( vExtracted, s16File );
							}
						}
					}
				}
			}
			return LSW_H_CONTINUE;
		}
		switch ( _wId ) {
			case CMainWindowLayout::LSN_MWMI_OPENROM : {
				try {
					OPENFILENAMEW ofnOpenFile = { sizeof( ofnOpenFile ) };
					std::wstring szFileName;
					szFileName.resize( 0xFFFF + 2 );

#define LSN_FILE_OPEN_FORMAT				LSN_LSTR( LSN_ALL_SUPPORTED_FILES___NES____ZIP____NES___ZIP_ ) LSN_LSTR( LSN_NES_FILES____NES____NES_ ) LSN_LSTR( LSN_ZIP_FILES____ZIP____ZIP_ ) LSN_LSTR( LSN_ALL_FILES___________ ) L"\0" //LSN_ALL_SUPPORTED LSN_NES_FILES LSN_ZIP_FILES LSN_ALL_FILES L"\0"
					std::wstring wsFilter = std::wstring( LSN_FILE_OPEN_FORMAT, std::size( LSN_FILE_OPEN_FORMAT ) - 1 );
					ofnOpenFile.hwndOwner = Wnd();
					ofnOpenFile.lpstrFilter = wsFilter.c_str();
					ofnOpenFile.lpstrFile = szFileName.data();
					ofnOpenFile.nMaxFile = DWORD( szFileName.size() );
					ofnOpenFile.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST;
					ofnOpenFile.lpstrInitialDir = m_bnEmulator.Options().wsDefaultRomPath.c_str();

					if ( ::GetOpenFileNameW( &ofnOpenFile ) ) {
						m_bnEmulator.Options().wsDefaultRomPath = std::filesystem::path( ofnOpenFile.lpstrFile ).remove_filename();
						const LPWSTR lpstrExt = &ofnOpenFile.lpstrFile[ofnOpenFile.nFileExtension];
						if ( lpstrExt ) {
							if ( ::StrCmpIW( lpstrExt, L"zip" ) == 0 ) {
								lsn::CZipFile zfFile;
								if ( zfFile.Open( reinterpret_cast<const char16_t *>(ofnOpenFile.lpstrFile) ) ) {
									std::vector<std::u16string> vFiles;
									if ( zfFile.GatherArchiveFiles( vFiles ) ) {
										std::vector<std::u16string> vFinalFiles;
										for ( size_t I = 0; I < vFiles.size(); ++I ) {
											std::u16string s16Ext = lsn::CUtilities::GetFileExtension( vFiles[I] );
											if ( ::StrCmpIW( reinterpret_cast<const wchar_t *>(s16Ext.c_str()), L"nes" ) == 0 ) {
												vFinalFiles.push_back( vFiles[I] );
											}
										}
										std::vector<uint8_t> vExtracted;
										DWORD dwIdx;
										if ( vFinalFiles.size() == 1 ) {
											dwIdx = 0;
											zfFile.ExtractToMemory( vFinalFiles[dwIdx], vExtracted );
										}
										else {
											dwIdx = CSelectRomDialogLayout::CreateSelectRomDialog( this, &vFinalFiles );
											if ( dwIdx < DWORD( vFinalFiles.size() ) ) {
												zfFile.ExtractToMemory( vFinalFiles[dwIdx], vExtracted );
											}
											else { return LSW_H_CONTINUE; }
										}
										std::u16string u16sPath = reinterpret_cast<const char16_t *>(ofnOpenFile.lpstrFile);
										u16sPath += u"{";
										u16sPath.append( vFinalFiles[dwIdx].c_str() );
										u16sPath += u"}";
										LoadRom( vExtracted, u16sPath );

										CUtilities::LSN_FILE_PATHS fpPath;
										CUtilities::DeconstructFilePath( u16sPath, fpPath );
										fpPath.u16sPath.pop_back();	// Pops the trailing u'\\'.
										m_u16sLastZip = fpPath.u16sPath;
										m_u16sLastRom = fpPath.u16sFile;
										return LSW_H_CONTINUE;
									}
								}
								return LSW_H_CONTINUE;
							}
							else if ( ::StrCmpIW( lpstrExt, L"nsf" ) == 0 ) {
								lsw::CBase::MessageBoxError( Wnd(), LSN_LSTR( LSN_NSF_NOT_SUPPORTED ), LSN_LSTR( LSN_ERROR ) );
								return LSW_H_CONTINUE;
							}
							else {
								lsn::CStdFile sfFile;
								std::u16string s16File = reinterpret_cast<const char16_t *>(ofnOpenFile.lpstrFile);
								if ( sfFile.Open( s16File.c_str() ) ) {
									std::vector<uint8_t> vExtracted;
									if ( sfFile.LoadToMemory( vExtracted ) ) {
										LoadRom( vExtracted, s16File );
										return LSW_H_CONTINUE;
									}
								}
							}
						}
					}
				}
				catch ( ... ) {}
#undef LSN_FILE_OPEN_FORMAT
				break;
			}

			case CMainWindowLayout::LSN_MWMI_PAUSE : {
				m_bnEmulator.TogglePauseRom();
				break;
			}
			case CMainWindowLayout::LSN_MWMI_RESET : {
				StopThread();
				m_bnEmulator.ResetRom();
				StartThread();
				break;
			}
			case CMainWindowLayout::LSN_MWMI_POWER_CYCLE : {
				StopThread();
				m_bnEmulator.PowerCycle();
				StartThread();
				break;
			}
			case CMainWindowLayout::LSN_MWMI_RELOAD_ROM : {
				lsn::DebugW( std::format( L"ROM: {}\r\nZIP: {}\r\n\r\n", (wchar_t *)m_u16sLastRom.c_str(), (wchar_t *)m_u16sLastZip.c_str() ).c_str() );
				if ( m_u16sLastRom.empty() ) { break; }
				if ( m_u16sLastZip.empty() ) {
					// Not loaded from a ZIP file.
					lsn::CStdFile sfFile;
					if ( sfFile.Open( m_u16sLastRom.c_str() ) ) {
						std::vector<uint8_t> vExtracted;
						if ( sfFile.LoadToMemory( vExtracted ) ) {
							auto u16sRom = m_u16sLastRom;
							LoadRom( vExtracted, u16sRom );
						}
					}
				}
				else {
					// Loaded from a ZIP file.
					auto u16sZip = m_u16sLastZip;
					auto u16sRom = m_u16sLastRom;
					LoadZipRom( u16sZip, u16sRom );
				}
				break;
			}
			case CMainWindowLayout::LSN_MWMI_POWER_OFF : {
				StopThread();
				m_bnEmulator.CloseRom();
				break;
			}
			case CMainWindowLayout::LSN_MWMI_FULL_SCREEN : {
				ToggleBorderless();
				break;
			}
			
#define LSN_SET_SCALE( CASE, SCALE )																		\
	case CMainWindowLayout::CASE : {																		\
		m_bnEmulator.SetScale( SCALE );																		\
		LSW_RECT rScreen = FinalWindowRect();																\
		::MoveWindow( Wnd(), rScreen.left, rScreen.top, rScreen.Width(), rScreen.Height(), TRUE );			\
		RefreshView();																						\
		break;																								\
	}
			LSN_SET_SCALE( LSN_MWMI_VIDEO_SIZE_1X, 1.0 )
			LSN_SET_SCALE( LSN_MWMI_VIDEO_SIZE_1_75X, 1.75 )
			LSN_SET_SCALE( LSN_MWMI_VIDEO_SIZE_2X, 2.0 )
			LSN_SET_SCALE( LSN_MWMI_VIDEO_SIZE_3X, 3.0 )
			LSN_SET_SCALE( LSN_MWMI_VIDEO_SIZE_3_5X, 3.5 )
			LSN_SET_SCALE( LSN_MWMI_VIDEO_SIZE_4X, 4.0 )
			LSN_SET_SCALE( LSN_MWMI_VIDEO_SIZE_5X, 5.0 )
			LSN_SET_SCALE( LSN_MWMI_VIDEO_SIZE_5_25X, 5.25 )
			LSN_SET_SCALE( LSN_MWMI_VIDEO_SIZE_6X, 6.0 )
			LSN_SET_SCALE( LSN_MWMI_VIDEO_SIZE_7X, 7.0 )
			LSN_SET_SCALE( LSN_MWMI_VIDEO_SIZE_8X, 8.0 )
			LSN_SET_SCALE( LSN_MWMI_VIDEO_SIZE_8_75X, 8.75 )
			LSN_SET_SCALE( LSN_MWMI_VIDEO_SIZE_9X, 9.0 )
			LSN_SET_SCALE( LSN_MWMI_VIDEO_SIZE_10X, 10.0 )
			LSN_SET_SCALE( LSN_MWMI_VIDEO_SIZE_10_5X, 10.5 )
#undef LSN_SET_SCALE

			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_NONE : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_INDEXED );
				break;
			}
#ifdef LSN_DX9
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_PALETTE : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_INDEXED_DX9 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_NTSC_BLARGG_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_NTSC_BLARGG_DX9 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_NTSC_J_BLARGG_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_NTSC_J_BLARGG_DX9 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_NTSC_CRT_FULL : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_NTSC_CRT_FULL_DX9 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_NTSC_J_CRT_FULL : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_NTSC_J_CRT_FULL_DX9 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_PAL_CRT_FULL : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_PAL_CRT_FULL_DX9 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_DENDY_CRT_FULL : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_DENDY_CRT_FULL_DX9 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_NTSC_LSPIRO_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_LSPIRONTSC_DX9 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_NTSC_J_LSPIRO_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_LSPIRONTSC_J_DX9 );
				break;
			}

			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_PAL_LSPIRO_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_LSPIROPAL_DX9 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_DENDY_LSPIRO_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_LSPIRODENDY_DX9 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_PALM_LSPIRO_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_LSPIROPALM_DX9 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_PALN_LSPIRO_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_LSPIROPALN_DX9 );
				break;
			}

			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_AUTO_CRT_FULL : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_AUTO_CRT_FULL_DX9 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_AUTO_LSPIRO_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_LSPIRO_AUTO_DX9 );
				break;
			}
#endif	// #ifdef LSN_DX9

#ifdef LSN_DX12
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_PALETTE : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_INDEXED_DX12 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_NTSC_BLARGG_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_NTSC_BLARGG_DX12 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_NTSC_J_BLARGG_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_NTSC_J_BLARGG_DX12 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_NTSC_LSPIRO_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_LSPIRONTSC_DX12 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_NTSC_J_LSPIRO_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_LSPIRONTSC_J_DX12 );
				break;
			}

			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_PAL_LSPIRO_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_LSPIROPAL_DX12 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_DENDY_LSPIRO_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_LSPIRODENDY_DX12 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_PALM_LSPIRO_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_LSPIROPALM_DX12 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_PALN_LSPIRO_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_LSPIROPALN_DX12 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_NTSC_CRT_FULL : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_NTSC_CRT_FULL_DX12 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_NTSC_J_CRT_FULL : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_NTSC_J_CRT_FULL_DX12 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_PAL_CRT_FULL : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_PAL_CRT_FULL_DX12 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_DENDY_CRT_FULL : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_DENDY_CRT_FULL_DX12 );
				break;
			}
			
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_AUTO_CRT_FULL : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_AUTO_CRT_FULL_DX12 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_AUTO_LSPIRO_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_LSPIRO_AUTO_DX12 );
				break;
			}
#endif	// #ifdef LSN_DX12

#ifdef LSN_VULKAN1
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_PALETTE : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_INDEXED_VULKAN1 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_NTSC_BLARGG_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_NTSC_BLARGG_VULKAN1 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_NTSC_J_BLARGG_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_NTSC_J_BLARGG_VULKAN1 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_NTSC_LSPIRO_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_LSPIRONTSC_VULKAN1 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_NTSC_J_LSPIRO_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_LSPIRONTSC_J_VULKAN1 );
				break;
			}

			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_PAL_LSPIRO_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_LSPIROPAL_VULKAN1 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_DENDY_LSPIRO_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_LSPIRODENDY_VULKAN1 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_PALM_LSPIRO_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_LSPIROPALM_VULKAN1 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_PALN_LSPIRO_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_LSPIROPALN_VULKAN1 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_NTSC_CRT_FULL : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_NTSC_CRT_FULL_VULKAN1 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_NTSC_J_CRT_FULL : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_NTSC_J_CRT_FULL_VULKAN1 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_PAL_CRT_FULL : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_PAL_CRT_FULL_VULKAN1 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_DENDY_CRT_FULL : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_DENDY_CRT_FULL_VULKAN1 );
				break;
			}
			
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_AUTO_CRT_FULL : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_AUTO_CRT_FULL_VULKAN1 );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_AUTO_LSPIRO_UPSCALED : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_LSPIRO_AUTO_VULKAN1 );
				break;
			}
#endif	// #ifdef LSN_VULKAN1

			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_NTSC_BLARGG : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_NTSC_BLARGG );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_NTSC_LSPIRO : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_NTSC_LSPIRO );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_PAL_LSPIRO : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_PAL_LSPIRO );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DENDY_LSPIRO : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_DENDY_LSPIRO );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_PALM_LSPIRO : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_PALM_LSPIRO );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_PALN_LSPIRO : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_PALN_LSPIRO );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_NTSC_CRT_FULL : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_NTSC_CRT_FULL );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_PAL_CRT_FULL : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_PAL_CRT_FULL );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DENDY_CRT_FULL : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_DENDY_CRT_FULL );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_AUTO_CRT_FULL : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_AUTO_CRT_FULL );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_AUTO_LSPIRO : {
				m_bnEmulator.SetCurFilter( CFilterBase::LSN_F_AUTO_LSPIRO );
				break;
			}
			
			case CMainWindowLayout::LSN_MWMI_REGION_AUTO : {
				m_bnEmulator.Options().pmRegion = LSN_PPU_METRICS::LSN_PM_UNKNOWN;
				break;
			}
			case CMainWindowLayout::LSN_MWMI_REGION_NTSC_M : {
				m_bnEmulator.Options().pmRegion = LSN_PPU_METRICS::LSN_PM_NTSC_M;
				break;
			}
			case CMainWindowLayout::LSN_MWMI_REGION_NTSC_J : {
				m_bnEmulator.Options().pmRegion = LSN_PPU_METRICS::LSN_PM_NTSC_J;
				break;
			}
			case CMainWindowLayout::LSN_MWMI_REGION_PAL : {
				m_bnEmulator.Options().pmRegion = LSN_PPU_METRICS::LSN_PM_PAL;
				break;
			}
			case CMainWindowLayout::LSN_MWMI_REGION_DENDY : {
				m_bnEmulator.Options().pmRegion = LSN_PPU_METRICS::LSN_PM_DENDY;
				break;
			}
			case CMainWindowLayout::LSN_MWMI_REGION_PALM : {
				m_bnEmulator.Options().pmRegion = LSN_PPU_METRICS::LSN_PM_PALM;
				break;
			}
			case CMainWindowLayout::LSN_MWMI_REGION_PALN : {
				m_bnEmulator.Options().pmRegion = LSN_PPU_METRICS::LSN_PM_PALN;
				break;
			}

			case CMainWindowLayout::LSN_MWMI_TOOLS_PATCH : {
				ShowPatchWindow();
				break;
			}
			case CMainWindowLayout::LSN_MWMI_TOOLS_WAV_EDIT : {
				ShowWavEditor();
				break;
			}
			case CMainWindowLayout::LSN_MWMI_TOOLS_CHEATS : {
				ShowCheats();
				break;
			}
			case CMainWindowLayout::LSN_MWMI_HELP_ABOUT : {
				ShowAbout();
				break;
			}
			case CMainWindowLayout::LSN_MWMI_TOOLS_RECORD : {
				ToggleVideoRecording();
				break;
			}
			case CMainWindowLayout::LSN_MWMI_TOOLS_RECORDING_SETTINGS : {
				ShowVideoRecordingSettings();
				break;
			}
			case CMainWindowLayout::LSN_MWMI_TOOLS_SCREENSHOT : {
				TakeScreenshot();
				break;
			}
			case CMainWindowLayout::LSN_MWMI_TOOLS_EXPORT_SIGNAL : {
				ExportPpuSignal();
				break;
			}
			case CMainWindowLayout::LSN_MWMI_TOOLS_OPEN_MOVIES_FOLDER : {
				OpenOutputFolder( CBeesNes::LSN_OF_MOVIES );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_TOOLS_OPEN_SCREENSHOTS_FOLDER : {
				OpenOutputFolder( CBeesNes::LSN_OF_SCREENSHOTS );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_TOOLS_OPEN_SIGNALS_FOLDER : {
				OpenOutputFolder( CBeesNes::LSN_OF_SIGNALS );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_TOOLS_OPEN_DATA_FOLDER : {
				OpenOutputFolder( CBeesNes::LSN_OF_DATA );
				break;
			}
			case CMainWindowLayout::LSN_MWMI_TOOLS_PLAY_INPUT_MOVIE : {
				ShowPlayInputMovie();
				break;
			}
			case CMainWindowLayout::LSN_MWMI_TOOLS_STOP_INPUT_MOVIE : {
				StopInputMovie();
				break;
			}
			case CMainWindowLayout::LSN_MWMI_TOOLS_BROWSE_TAS_MOVIES : {
				::ShellExecuteW( Wnd(), L"open", CInputMovieWindowLayout::TasVideosUrl(), nullptr, nullptr, SW_SHOWNORMAL );
				break;
			}

			case CMainWindowLayout::LSN_MWMI_INPUT : {
				CInputWindowLayout::CreateInputDialog( this, m_bnEmulator.Options(), this );
				LockControllers();
				m_bnEmulator.UpdatePeripherals( m_pdi8cControllers );
				UnlockControllers();
				break;
			}
			case CMainWindowLayout::LSN_MWMI_AUDIO : {
				m_bnEmulator.Options().dApuHz = m_bnEmulator.GetSystem()->GetApuHz();
				auto iRet = CAudioOptionsWindowLayout::CreateAudioOptionsDialog( this, m_bnEmulator.Options() );
				if ( iRet ) {
					m_bnEmulator.ApplyAudioOptions();
				}
				break;
			}
			case CMainWindowLayout::LSN_MWMI_VIDEO : {
				bool bGpu = false;
#if defined( LSN_DX9 )
				bGpu = bGpu || lsn::CDirectX9::Supported();
#endif	// #if defined( LSN_DX9 )
#if defined( LSN_DX12 )
				bGpu = bGpu || lsn::CDirectX12::Supported();
#endif	// #if defined( LSN_DX12 )
#if defined( LSN_VULKAN1 )
				bGpu = bGpu || lsn::CVulkan::Supported();
#endif	// #if defined( LSN_VULKAN1 )
				CVideoOptionsFields::SetGpuAvailable( bGpu );
				CVideoOptionsWindowLayout::LSN_VIDEO_OPTIONS_DATA vodData;
				vodData.poOptions = &m_bnEmulator.Options();
				vodData.pmwMainWindow = this;
				vodData.pmActiveRegion = m_bnEmulator.GetSystem() ? m_bnEmulator.GetCurPpuRegion() : LSN_PM_NTSC_M;
				vodData.fActiveFilter = m_bnEmulator.GetCurFilter();
				CVideoOptionsWindowLayout::CreateVideoOptionsDialog( this, vodData );
				break;
			}
		}
		if ( m_bnEmulator.GetCurFilter() != fPrevFilter ) {
			// Show the new filter right away:  the last frame if the new filter takes the same PPU output, otherwise black (see
			//	CBeesNes::ShowFilterChange()).
			ApplyVideoOptions();
		}
		return LSW_H_CONTINUE;
	}

	/**
	 * Handles WM_USER/custom messages.
	 * 
	 * \param _uMsg The message to handle.
	 * \param _wParam Additional message-specific information.
	 * \param _lParam Additional message-specific information.
	 * \return Returns an LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CMainWindow::CustomPrivateMsg( UINT _uMsg, WPARAM /*_wParam*/, LPARAM /*_lParam*/ ) {
		switch ( _uMsg ) {
			case CWinUtilities::LSN_CLOSE_PATCHER : {
				delete m_pwPatchWindow;
				m_pwPatchWindow = nullptr;
				break;
			}
			case CWinUtilities::LSN_CLOSE_WAV_EDITOR : {
				delete m_pwWavEditorWindow;
				m_pwWavEditorWindow = nullptr;
				break;
			}
			case CWinUtilities::LSN_GPU_DRAW : {
				// Clear before rendering so that a frame finished during this one queues its own draw.
				m_abGpuDrawQueued = false;
				m_bInternalPaint = true;
				Paint();
				m_bInternalPaint = false;
				FlushPendingPaints();
				break;
			}
			case CWinUtilities::LSN_VIDEO_EXPORT_ERROR : {
				// The export failed on the emulation thread or reached its end condition.  Stop it (which finishes what can be finished)
				//	and report any error.
				if ( m_bnEmulator.IsExportingVideo() ) {
					bool bWasRunning = m_ptThread.get() != nullptr;
					StopThread();
					std::wstring wsError;
					HCURSOR hOldCursor = ::SetCursor( ::LoadCursorW( NULL, IDC_WAIT ) );
					bool bOk = m_bnEmulator.StopVideoExport( wsError );
					::SetCursor( hOldCursor );
					if ( !bOk || !wsError.empty() ) {
						lsw::CBase::MessageBoxError( Wnd(), wsError.c_str(), LSN_LSTR( LSN_VE_TITLE ) );
					}
					if ( bWasRunning ) { StartThread(); }
				}
				m_abVideoExportErrorPosted = false;
				break;
			}
		}
		return LSW_H_CONTINUE;
	}

	/**
	 * Handles WM_NCDESTROY.
	 * \brief Final cleanup after the non-client area is destroyed.
	 *
	 * This is the last message a window receives. Use to clear pointers stored in GWLP_USERDATA
	 * and to finalize per-window allocations.
	 *
	 * \return Returns LSW_H_CONTINUE to allow default processing; return LSW_H_HANDLED to stop it.
	 */
	CWidget::LSW_HANDLED CMainWindow::NcDestroy() {
		// The window is going away; do not render while stopping the emulation thread.
		m_bExportRenderOnStop = false;
		StopThread();
		if ( m_bnEmulator.IsExportingVideo() ) {
			// Let FFmpeg finish the movie file.
			std::wstring wsError;
			if ( !m_bnEmulator.StopVideoExport( wsError ) ) {
				lsw::CBase::MessageBoxError( NULL, wsError.c_str(), LSN_LSTR( LSN_VE_TITLE ) );
			}
		}
		if ( m_bnEmulator.GetSystem()->IsRomLoaded() ) {
			uint64_t ui64Time = m_cClock.GetRealTick() - m_cClock.GetStartTick();
			double dTime = ui64Time / double( m_cClock.GetResolution() );
			char szBuffer[256];
			::sprintf_s( szBuffer, "Ticks: %llu. Time: %.8f (%.8f hours).\r\n"
				"Master Cycles: %llu (%.8f per second; ideal: %.8f).\r\n"
				"%.8f cycles per Tick().\r\n"
				"%.8f FPS.\r\n",
				m_bnEmulator.GetSystem()->GetTickCount(), dTime, dTime / 60.0 / 60.0,
				m_bnEmulator.GetSystem()->GetMasterCounter(), m_bnEmulator.GetSystem()->GetMasterCounter() / dTime, double( m_bnEmulator.GetSystem()->GetMasterHz() ) / m_bnEmulator.GetSystem()->GetMasterDiv(),
				m_bnEmulator.GetSystem()->GetMasterCounter() / double( m_bnEmulator.GetSystem()->GetTickCount() ),
				m_bnEmulator.GetSystem()->GetPpuFrameCount() / dTime
				);
			::OutputDebugStringA( szBuffer );
		}
		if ( !m_wpPlacement.bInBorderless ) {
			::GetWindowPlacement( Wnd(), &m_bnEmulator.Options().wpMainWindowPlacement );
		}
		::PostQuitMessage( 0 );
		return LSW_H_CONTINUE;
	}

	/**
	 * Handles WM_GETMINMAXINFO.
	 * \brief Provides minimum/maximum tracking sizes.
	 *
	 * Override to fill *(_pmmiInfo) with size constraints.
	 *
	 * \param _pmmiInfo Pointer to a MINMAXINFO structure to populate.
	 * \return Returns a LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CMainWindow::GetMinMaxInfo( MINMAXINFO * _pmmiInfo ) {
		{
			// Minimum.
			LSW_RECT rRect = FinalWindowRect( 1.0 );
			_pmmiInfo->ptMinTrackSize.x = rRect.Width();
			_pmmiInfo->ptMinTrackSize.y = rRect.Height();
		}
		/*{
			// Maximum.
			LSW_RECT rDesktop = CHelpers::UsableDesktopRect();
			LSW_RECT rWindowArea = FinalWindowRect( 0.0 );
			double dScaleW = double( rDesktop.Width() - rWindowArea.Width() ) / FinalWidth( 1.0 );
			double dScaleH = double( rDesktop.Height() - rWindowArea.Height() ) / FinalHeight( 1.0 );
			LSW_RECT rRect = FinalWindowRect( std::min( dScaleW, dScaleH ) );
			_pmmiInfo->ptMaxSize.x = rRect.Width();
			_pmmiInfo->ptMaxSize.y = rRect.Height();

			_pmmiInfo->ptMaxTrackSize.x = rRect.Width() + 5;
			_pmmiInfo->ptMaxTrackSize.y = rRect.Height() + 5;
		}*/
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_PAINT.
	 * \brief Performs painting for the client area.
	 *
	 * \return Returns a LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CMainWindow::Paint() {
		if ( !m_pdcClient ) { return LSW_H_CONTINUE; }
		DWORD dwFinalW = FinalWidth();
		DWORD dwFinalH = FinalHeight();
		bool bMirrored = false;
		const uint8_t * puiBuffer = nullptr;
		

		LONG lWidth = m_rMaxRect.Width();
		LONG lHeight = m_rMaxRect.Height();
		//int iDestX = m_bMaximized ? ((lWidth - dwFinalW) >> 1) : 0;
		int iDestX = (lWidth - int( dwFinalW )) >> 1;
		int iDestY = (lHeight - int( dwFinalH )) >> 1;
		


		// ==== GPU path (if initialized) ==== //
		if ( m_bnEmulator.RenderInfo().pfbPrevFilter && m_bnEmulator.RenderInfo().pfbPrevFilter->IsGpuFilter() ) {
			if ( !m_bInternalPaint && !RomIsRunning() ) {
				// Windows asked for this paint (the window was resized, went full screen, or was uncovered) and no new frames are coming (no
				//	ROM, or paused).  The swap chain holds nothing current for it, and presenting without drawing would show an old or undefined
				//	back buffer, so draw the frame again.  A running ROM draws its next frame soon enough.
				lsw::CCriticalSection::CEnterCrit ecCrit( m_csRenderCrit );
				m_bnEmulator.RefreshFrame();
			}
			switch ( m_bnEmulator.RenderInfo().pfbPrevFilter->GpuApi() ) {
#ifdef LSN_DX9
				case CFilterBase::LSN_GA_DX9 : {
					// If the device is lost, try to recover (non-blocking).
					if ( !CDx9FilterBase::HandleDeviceLoss() || !CDx9FilterBase::ApplyVSync() ) {
						m_bnEmulator.RenderInfo().DeActivate();
						return LSW_H_HANDLED;   // Skip this frame.
					}
					::ValidateRect( Wnd(), NULL );

					if ( IDirect3DDevice9 * pd3d = CDx9FilterBase::Device().GetDirectX9Device() ) {
						const HRESULT hrBegin = pd3d->BeginScene();
						if ( SUCCEEDED( hrBegin ) ) {
							lsw::CCriticalSection::CEnterCrit ecCrit( m_csRenderCrit );
							m_bnEmulator.Render( iDestX, iDestY, dwFinalW, dwFinalH );
							m_biBlitInfo.bmiHeader.biWidth = m_bnEmulator.RenderInfo().ui32Width;
							m_biBlitInfo.bmiHeader.biHeight = m_bnEmulator.RenderInfo().ui32Height;
							m_biBlitInfo.bmiHeader.biBitCount = m_bnEmulator.RenderInfo().ui16Bits;
							m_biBlitInfo.bmiHeader.biSizeImage = CFilterBase::RowStride( m_biBlitInfo.bmiHeader.biWidth, m_biBlitInfo.bmiHeader.biBitCount ) * m_biBlitInfo.bmiHeader.biHeight;
							/*bMirrored = m_bnEmulator.RenderInfo().bMirrored;
							puiBuffer = m_bnEmulator.RenderInfo().pui8LastFilteredResult;*/

							pd3d->EndScene();
							// The back buffer is read after EndScene() and before Present() (does nothing unless recording video).
							static_cast<CDx9FilterBase *>(m_bnEmulator.RenderInfo().pfbPrevFilter)->CaptureBackBuffer();
						}
						const HRESULT hrPresent = pd3d->Present( nullptr, nullptr, nullptr, nullptr );
						if ( FAILED( hrPresent ) ) {
							CDx9FilterBase::HandleDeviceLoss();
						}
					}
					break;
				}
#endif	// #ifdef LSN_DX9

#ifdef LSN_DX12
				case CFilterBase::LSN_GA_DX12 : {
					// Check cooperative level for device removal.
					if ( !CDx12FilterBase::HandleDeviceLoss() ) {
						m_bnEmulator.RenderInfo().DeActivate();
						return LSW_H_HANDLED;   // Skip this frame.
					}
					::ValidateRect( Wnd(), NULL );

					if ( IDXGISwapChain4 * pscSwapChain = CDx12FilterBase::Device().GetSwapChain() ) {
						{
							lsw::CCriticalSection::CEnterCrit ecCrit( m_csRenderCrit );

							m_bnEmulator.Render( iDestX, iDestY, dwFinalW, dwFinalH );
							
							m_biBlitInfo.bmiHeader.biWidth = m_bnEmulator.RenderInfo().ui32Width;
							m_biBlitInfo.bmiHeader.biHeight = m_bnEmulator.RenderInfo().ui32Height;
							m_biBlitInfo.bmiHeader.biBitCount = m_bnEmulator.RenderInfo().ui16Bits;
							m_biBlitInfo.bmiHeader.biSizeImage = CFilterBase::RowStride( m_biBlitInfo.bmiHeader.biWidth, m_biBlitInfo.bmiHeader.biBitCount ) * m_biBlitInfo.bmiHeader.biHeight;
							/*bMirrored = m_bnEmulator.RenderInfo().bMirrored;
							puiBuffer = m_bnEmulator.RenderInfo().pui8LastFilteredResult;*/
						}
						// The back buffer is read after the frame is rendered and before Present() (does nothing unless recording video).
						if ( m_bnEmulator.RenderInfo().pfbPrevFilter ) {
							static_cast<CDx12FilterBase *>(m_bnEmulator.RenderInfo().pfbPrevFilter)->CaptureBackBuffer();
						}
						
						const HRESULT hrPresent = pscSwapChain->Present( CGpuFilterBase::VSync() ? 1 : 0, 0 );
						if ( FAILED( hrPresent ) ) {
							CDx12FilterBase::HandleDeviceLoss();
						}
					}
					break;
				}
#endif	// #ifdef LSN_DX12

#ifdef LSN_VULKAN1
				case CFilterBase::LSN_GA_VULKAN : {
					// Check cooperative level for device removal.
					if ( !CVulkanFilterBase::HandleDeviceLoss() ) {
						m_bnEmulator.RenderInfo().DeActivate();
						return LSW_H_HANDLED;   // Skip this frame.
					}
					::ValidateRect( Wnd(), NULL );

					if ( CVulkanFilterBase::Device().GetSwapChain() != VK_NULL_HANDLE ) {
						{
							lsw::CCriticalSection::CEnterCrit ecCrit( m_csRenderCrit );
							
							m_bnEmulator.Render( iDestX, iDestY, dwFinalW, dwFinalH );
							
							m_biBlitInfo.bmiHeader.biWidth = m_bnEmulator.RenderInfo().ui32Width;
							m_biBlitInfo.bmiHeader.biHeight = m_bnEmulator.RenderInfo().ui32Height;
							m_biBlitInfo.bmiHeader.biBitCount = m_bnEmulator.RenderInfo().ui16Bits;
							m_biBlitInfo.bmiHeader.biSizeImage = CFilterBase::RowStride( m_biBlitInfo.bmiHeader.biWidth, m_biBlitInfo.bmiHeader.biBitCount ) * m_biBlitInfo.bmiHeader.biHeight;
							/*bMirrored = m_bnEmulator.RenderInfo().bMirrored;
							puiBuffer = m_bnEmulator.RenderInfo().pui8LastFilteredResult;*/
						}
						
						if ( m_bnEmulator.RenderInfo().pfbPrevFilter ) {
							static_cast<CVulkanFilterBase *>(m_bnEmulator.RenderInfo().pfbPrevFilter)->Present();
						}
					}
					break;
				}
#endif	// #ifdef LSN_VULKAN1

				case CFilterBase::LSN_GA_METAL : {
					// TODO: Metal path
					break;
				}

				default : {
					break;
				}
			}

			// The frame (and its capture) is done; when exporting, this lets the emulation thread continue.
			m_bnEmulator.FinishScreenshot();
			m_bnEmulator.FinishRenderedFrame();
			m_bnEmulator.RenderInfo().DeActivate();
			return LSW_H_HANDLED;
		}


		//::SetThreadHighPriority();

		LSW_BEGINPAINT bpPaint( Wnd() );
		::SetStretchBltMode( bpPaint.hDc, COLORONCOLOR );
		int iBarDestX = int( iDestX + int( dwFinalW ) );
		int iBarDestY = int( iDestY + int( dwFinalH ) );

		{
			lsw::CCriticalSection::CEnterCrit ecCrit( m_csRenderCrit );
			m_bnEmulator.Render( iDestX, iDestY, dwFinalW, dwFinalH );
			m_biBlitInfo.bmiHeader.biWidth = m_bnEmulator.RenderInfo().ui32Width;
			m_biBlitInfo.bmiHeader.biHeight = m_bnEmulator.RenderInfo().ui32Height;
			m_biBlitInfo.bmiHeader.biBitCount = m_bnEmulator.RenderInfo().ui16Bits;
			m_biBlitInfo.bmiHeader.biSizeImage = CFilterBase::RowStride( m_biBlitInfo.bmiHeader.biWidth, m_biBlitInfo.bmiHeader.biBitCount ) * m_biBlitInfo.bmiHeader.biHeight;
			bMirrored = m_bnEmulator.RenderInfo().bMirrored;
			puiBuffer = m_bnEmulator.RenderInfo().pui8LastFilteredResult;
			m_bnEmulator.FinishScreenshot();
		}
		// The frame (and its capture) is done; when exporting, this lets the emulation thread continue.
		m_bnEmulator.FinishRenderedFrame();

		if ( iDestX ) {
			::StretchDIBits( bpPaint.hDc,
				0, 0,
				iDestX, int( lHeight ),
				0, 0, m_biBarInfo.bmiHeader.biWidth, m_biBarInfo.bmiHeader.biHeight,
				m_vBars.data(),
				&m_biBarInfo,
				DIB_RGB_COLORS,
				SRCCOPY );
		}
		if ( iDestY ) {
			::StretchDIBits( bpPaint.hDc,
				iDestX, 0,
				int( dwFinalW ), iDestY,
				0, 0, m_biBarInfo.bmiHeader.biWidth, m_biBarInfo.bmiHeader.biHeight,
				m_vBars.data(),
				&m_biBarInfo,
				DIB_RGB_COLORS,
				SRCCOPY );
		}

		
		int iBarWidth = int( lWidth ) - iBarDestX;
		if ( iBarWidth > 0 ) {
			::StretchDIBits( bpPaint.hDc,
				iBarDestX, 0,
				iBarWidth, int( lHeight ),
				0, 0, m_biBarInfo.bmiHeader.biWidth, m_biBarInfo.bmiHeader.biHeight,
				m_vBars.data(),
				&m_biBarInfo,
				DIB_RGB_COLORS,
				SRCCOPY );
		}
		int iBarHeight = int( lHeight ) - iBarDestY;
		if ( iBarHeight > 0 ) {
			::StretchDIBits( bpPaint.hDc,
				iDestX, iBarDestY,
				int( dwFinalW ), iBarHeight,
				0, 0, m_biBarInfo.bmiHeader.biWidth, m_biBarInfo.bmiHeader.biHeight,
				m_vBars.data(),
				&m_biBarInfo,
				DIB_RGB_COLORS,
				SRCCOPY );
		}

		if ( dwFinalW != DWORD( m_biBlitInfo.bmiHeader.biWidth ) || dwFinalH != DWORD( m_biBlitInfo.bmiHeader.biHeight ) || !bMirrored ) {
			//::SetStretchBltMode( bpPaint.hDc, HALFTONE );
			::StretchDIBits( bpPaint.hDc,
				iDestX, (bMirrored ? 0 : int( dwFinalH - 1 )) + iDestY,
				int( dwFinalW ), bMirrored ? int( dwFinalH ) : -int( dwFinalH ),
				0, 0, m_biBlitInfo.bmiHeader.biWidth, m_biBlitInfo.bmiHeader.biHeight,
				puiBuffer,
				&m_biBlitInfo,
				DIB_RGB_COLORS,
				SRCCOPY );
		}
		else {
			::SetDIBitsToDevice( bpPaint.hDc,
				iDestX, iDestY,
				m_biBlitInfo.bmiHeader.biWidth, m_biBlitInfo.bmiHeader.biHeight,
				0, 0,
				0, m_biBlitInfo.bmiHeader.biHeight,
				puiBuffer,
				&m_biBlitInfo,
				DIB_RGB_COLORS );
		}

		m_bnEmulator.RenderInfo().DeActivate();
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_ERASEBKGND.
	 * \brief Allows custom background erasing.
	 *
	 * \param _hDc Device context provided for erasing.
	 * \return Returns a LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CMainWindow::EraseBkgnd( HDC /*_hDc*/ ) {
		return LSW_H_HANDLED;
	}

	/**
	 * Handles WM_MOVE.
	 * \brief Notified when the window is moved.
	 *
	 * \param _lX New x-position of the window (screen coordinates).
	 * \param _lY New y-position of the window (screen coordinates).
	 * \return Returns a LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CMainWindow::Move( LONG /*_lX*/, LONG /*_lY*/ ) {
		Tick();
		return LSW_H_CONTINUE;
	}

	/**
	 * Handles WM_ACTIVATE.
	 * \brief Notified when the window is activated or deactivated.  Tells the APU when BeesNES goes to or comes from the background.
	 *
	 * \param _bMinimized Specifies the minimized state of the window being activated or deactivated.
	 * \param _wActivationMode Specifies whether the window is being activated or deactivated.
	 * \param _pwWidget The window being activated or deactivated (the other one), if it is one of ours.
	 * \return Returns a LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CMainWindow::Activate( BOOL /*_bMinimized*/, WORD _wActivationMode, CWidget * _pwWidget ) {
		// Losing activation to one of our own windows (a dialog) does not put BeesNES in the background; losing it to another
		//	application (or to nothing) does.
		m_bnEmulator.SetInBackground( _wActivationMode == WA_INACTIVE && !_pwWidget );
		return LSW_H_CONTINUE;
	}

	/**
	 * The WM_KEYDOWN handler.
	 *
	 * \param _uiKeyCode The virtual-key code of the nonsystem key.
	 * \param _uiFlags The repeat count, scan code, extended-key flag, context code, previous key-state flag, and transition-state flag.
	 * \return Returns an LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CMainWindow::KeyDown( UINT _uiKeyCode, UINT _uiFlags ) {
		WORD wVkCode = LOWORD( _uiKeyCode );	// VK_*
		WORD wKeyFlags = HIWORD( _uiFlags );
		WORD wScanCode = LOBYTE( wKeyFlags );

		bool bHasModifier = (::GetAsyncKeyState( VK_SHIFT ) & 0x8000) || (::GetAsyncKeyState( VK_CONTROL ) & 0x8000) || (::GetAsyncKeyState( VK_MENU ) & 0x8000) ||
			(::GetAsyncKeyState( VK_LCONTROL ) & 0x8000) || (::GetAsyncKeyState( VK_RCONTROL ) & 0x8000) ||
			(::GetAsyncKeyState( VK_LSHIFT ) & 0x8000) || (::GetAsyncKeyState( VK_RSHIFT ) & 0x8000) ||
			(::GetAsyncKeyState( VK_LMENU ) & 0x8000) || (::GetAsyncKeyState( VK_RMENU ) & 0x8000);
		switch ( wVkCode ) {
			case VK_SHIFT : {}
			case VK_CONTROL : {}
			case VK_MENU : {
				wVkCode = LOWORD( ::MapVirtualKeyW( wScanCode, MAPVK_VSC_TO_VK_EX ) );
				break;
			}
		}
		if ( wVkCode == m_woWindowOptions.ukBorderlessExitKey.bKeyCode ) {
			ToggleBorderless();
		}

		else if ( wVkCode == m_woWindowOptions.ukPauseKey.bKeyCode && ((!m_woWindowOptions.ukPauseKey.bKeyModifier && !bHasModifier) || ::GetAsyncKeyState( m_woWindowOptions.ukPauseKey.bKeyModifier ) & 0x8000) ) {
			m_bnEmulator.TogglePauseRom();
		}
		else if ( wVkCode == m_woWindowOptions.ukResetKey.bKeyCode && ((!m_woWindowOptions.ukResetKey.bKeyModifier && !bHasModifier) || ::GetAsyncKeyState( m_woWindowOptions.ukResetKey.bKeyModifier ) & 0x8000) ) {
			// The emulation thread must not be running while the system is reset.
			StopThread();
			m_bnEmulator.ResetRom();
			StartThread();
		}
		else if ( wVkCode == m_woWindowOptions.ukHardResetKey.bKeyCode && ((!m_woWindowOptions.ukHardResetKey.bKeyModifier && !bHasModifier) || ::GetAsyncKeyState( m_woWindowOptions.ukHardResetKey.bKeyModifier ) & 0x8000) ) {
			StopThread();
			m_bnEmulator.PowerCycle();
			StartThread();
		}
		else if ( wVkCode == m_woWindowOptions.ukRecordVideoKey.bKeyCode && ((!m_woWindowOptions.ukRecordVideoKey.bKeyModifier && !bHasModifier) || ::GetAsyncKeyState( m_woWindowOptions.ukRecordVideoKey.bKeyModifier ) & 0x8000) ) {
			if ( !(wKeyFlags & KF_REPEAT) ) { ToggleVideoRecording(); }
		}
		else if ( wVkCode == m_woWindowOptions.ukScreenshotKey.bKeyCode && ((!m_woWindowOptions.ukScreenshotKey.bKeyModifier && !bHasModifier) || ::GetAsyncKeyState( m_woWindowOptions.ukScreenshotKey.bKeyModifier ) & 0x8000) ) {
			if ( !(wKeyFlags & KF_REPEAT) ) { TakeScreenshot(); }
		}
		else if ( wVkCode == m_woWindowOptions.ukExportSignalKey.bKeyCode && ((!m_woWindowOptions.ukExportSignalKey.bKeyModifier && !bHasModifier) || ::GetAsyncKeyState( m_woWindowOptions.ukExportSignalKey.bKeyModifier ) & 0x8000) ) {
			if ( !(wKeyFlags & KF_REPEAT) ) { ExportPpuSignal(); }
		}
		//::OutputDebugStringA( std::format( "{:X}, {:X}, {:X}\r\n", _uiKeyCode, _uiFlags, wVkCode ).c_str() );
		return LSW_H_CONTINUE;
	}

	/**
	 * The WM_INPUT handler.
	 *
	 * \param _iCode The input code. Use GET_RAWINPUT_CODE_WPARAM macro to get the value. Can be one of the following values: RIM_INPUT, RIM_INPUTSINK.
	 * \param _hRawInput A HRAWINPUT handle to the RAWINPUT structure that contains the raw input from the device. To get the raw data, use this handle in the call to GetRawInputData.
	 * \return Returns an LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CMainWindow::Input( INT /*_iCode*/, HRAWINPUT /*_hRawInput*/ ) {
		return LSW_H_CONTINUE;
#if 0
		if ( _iCode == RIM_INPUT ) {
			std::vector<LSW_RAW_INPUT_DEVICE_LIST> vList = CHelpers::GatherRawInputDevices( RIM_TYPEHID );
			// Remove non-game usage pages.
			for ( auto I = vList.size(); I--; ) {
				if ( vList[I].diInfo.hid.usUsage != HID_USAGE_GENERIC_GAMEPAD || vList[I].diInfo.hid.usUsagePage != HID_USAGE_PAGE_GENERIC ) {
					vList.erase( vList.begin() + I );
				}
			}

			std::vector<uint8_t> vInputs = CHelpers::GetRawInputData_Input( _hRawInput );
			if ( vInputs.size() ) {
				RAWINPUT * rihHeader = reinterpret_cast<RAWINPUT *>(vInputs.data());

				// Find the device among our list of devices.
				LSW_RAW_INPUT_DEVICE_LIST * prdilThis = nullptr;
				for ( auto I = vList.size(); I--; ) {
					if ( vList[I].hDevice == rihHeader->header.hDevice ) {
						// Get the stored device's associated preparsed data.
						prdilThis = &vList[I];
						break;
					}
				}
				if ( prdilThis ) {
					HIDP_CAPS cCaps;
					::HidP_GetCaps( reinterpret_cast<PHIDP_PREPARSED_DATA>(prdilThis->vPreparsedData.data()), &cCaps );

					ULONG ulMaLen = ::HidP_MaxUsageListLength( HidP_Input, HID_USAGE_PAGE_GENERIC, reinterpret_cast<PHIDP_PREPARSED_DATA>(prdilThis->vPreparsedData.data()) );
					std::vector<CHAR> vReport;
					vReport.resize( cCaps.OutputReportByteLength );

					ULONG ulLen = 0;
					NTSTATUS hStatus = ::HidP_GetUsages( HidP_Input, HID_USAGE_PAGE_GENERIC,
						0, nullptr, &ulLen,
						reinterpret_cast<PHIDP_PREPARSED_DATA>(prdilThis->vPreparsedData.data()),
						vReport.data(),
						ULONG( vReport.size() ) );
					switch ( hStatus ) {
						case HIDP_STATUS_SUCCESS : {
							ulLen++;
							break;
						}
						case HIDP_STATUS_INVALID_REPORT_LENGTH : {
							ulLen++;
							break;
						}
						case HIDP_STATUS_INVALID_REPORT_TYPE : {
							ulLen++;
							break;
						}
						case HIDP_STATUS_BUFFER_TOO_SMALL : {
							ulLen++;
							break;
						}
						case HIDP_STATUS_INCOMPATIBLE_REPORT_ID : {
							ulLen++;
							break;
						}
						case HIDP_STATUS_INVALID_PREPARSED_DATA : {
							ulLen++;
							break;
						}
						case HIDP_STATUS_USAGE_NOT_FOUND : {
							ulLen++;
							break;
						}
					}
				}


				/*BOOLEAN bPrep = ::HidD_GetPreparsedData( _hRawInput, &pdPreparsed );
				if ( bPrep ) {
					HIDP_CAPS cCaps;
					::HidP_GetCaps( pdPreparsed, &cCaps );
					std::vector<CHAR> vReport;
					vReport.resize( cCaps.OutputReportByteLength );

					ULONG ulLen = 0;
					NTSTATUS hStatus = HidP_GetUsages( HidP_Input, HID_USAGE_PAGE_GENERIC,
						0, nullptr, &ulLen,
						pdPreparsed,
						vReport.data(),
						ULONG( vReport.size() ) );

					::HidD_FreePreparsedData( pdPreparsed );
				}
				else {
					//CBase::PrintError( L"Failed to get preparsed data for HID device." );
				}*/
				return LSW_H_CONTINUE;
			}
		}
		return LSW_H_CONTINUE;
#endif
	}

	/**
	 * The WM_INPUT_DEVICE_CHANGE handler.
	 *
	 * \param _iNotifCode This parameter can be one of the following values: GIDC_ARRIVAL, GIDC_REMOVAL.
	 * \param _hDevice The HANDLE to the raw input device.
	 * \return Returns an LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CMainWindow::InputDeviceChanged( INT _iNotifCode, HANDLE /*_hDevice*/ ) {
		switch ( _iNotifCode ) {
			case GIDC_ARRIVAL : {
				break;
			}
			case GIDC_REMOVAL : {
				break;
			}
		}
		return LSW_H_CONTINUE;
	}

	/**
	 * The WM_SIZE handler.
	 *
	 * \param _wParam The type of resizing requested.
	 * \param _lWidth The new width of the client area.
	 * \param _lHeight The new height of the client area.
	 * \return Returns a LSW_HANDLED enumeration.
	 */
	CWidget::LSW_HANDLED CMainWindow::Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight ) {
		CSystemBase::LSN_TEMP_PAUSE tpPauseMe( (*m_bnEmulator.GetSystem()) );
		Parent::Size( _wParam, _lWidth, _lHeight );
		
		bool bMax = _wParam == SIZE_MAXIMIZED;
		if ( !m_wpPlacement.bIsSizing ) {
			m_bMaximized = bMax;

			if ( bMax && m_woWindowOptions.bGoBorderless && !m_wpPlacement.bIsSizing ) {
				EnterBorderless();
			}
			else if ( !bMax && m_wpPlacement.bInBorderless && !m_wpPlacement.bIsSizing ) {
				LeaveBorderless();
			}
		}
		
		
		m_rMaxRect = VirtualClientRect( this );

		if ( m_bMaximized || _wParam == SIZE_RESTORED ) {
			LSW_RECT rWindowArea = FinalWindowRect( 0.0 );
			double dScaleW = double( _lWidth - rWindowArea.Width() ) / FinalWidth( 1.0 );
			double dScaleH = double( _lHeight - rWindowArea.Height() ) / FinalHeight( 1.0 );
			m_bnEmulator.SetScale( std::round( std::min( dScaleW, dScaleH ) * CBeesNes::LSN_SCALE_STEPS ) / CBeesNes::LSN_SCALE_STEPS );
		}

		if ( !m_bInLiveResize ) {
			m_bnEmulator.WindowResized();
		}
		m_bnEmulator.DirtyRender();
		if ( !RomIsRunning() ) {
			// No new frames are coming (no ROM, or paused), so redraw now:  black if no ROM has made a frame, otherwise the last frame.
			lsw::CCriticalSection::CEnterCrit ecCrit( m_csRenderCrit );
			m_bnEmulator.RefreshFrame();
		}
		return LSW_H_HANDLED;
	}

	/**
	 * The WM_EXITSIZEMOVE handler.
	 * 
	 * \return Returns a LSW_HANDLED enumeration.
	 **/
	CWidget::LSW_HANDLED CMainWindow::ExitSizeMove() {
		m_bnEmulator.WindowResized();
		m_bnEmulator.DirtyRender();
		RefreshView();
		return LSW_H_HANDLED;
	}

	/**
	 * The WM_SIZING handler.
	 *
	 * \param _iEdge The edge of the window that is being sized.
	 * \param _prRect A pointer to a RECT structure with the screen coordinates of the drag rectangle. To change the size or position of the drag rectangle, an application must change the members of this structure.
	 * \return Returns a LSW_HANDLED enumeration.
	 */
	CWidget::LSW_HANDLED CMainWindow::Sizing( INT _iEdge, LSW_RECT * _prRect ) {
		CSystemBase::LSN_TEMP_PAUSE tpPauseMe( (*m_bnEmulator.GetSystem()) );
		if ( m_pdcClient && !m_bMaximized ) {
			LSW_RECT rBorders = FinalWindowRect( 0.0 );
			// Dragging horizontal bars means "expand the width to match."
			if ( _iEdge == WMSZ_BOTTOM || _iEdge == WMSZ_BOTTOMRIGHT || _iEdge == WMSZ_BOTTOMLEFT ||
				_iEdge == WMSZ_TOP || _iEdge == WMSZ_TOPRIGHT || _iEdge == WMSZ_TOPLEFT ) {
				double dScale = double( _prRect->Height() - rBorders.Height() ) / FinalHeight( 1.0 );
				dScale = std::round( dScale * CBeesNes::LSN_SCALE_STEPS ) / CBeesNes::LSN_SCALE_STEPS;

				LSW_RECT rNew = FinalWindowRect( dScale );
				// If the drag was on the top, move the rectangle to maintain the BOTTOM coordinate.
				if ( _iEdge == WMSZ_TOP || _iEdge == WMSZ_TOPRIGHT || _iEdge == WMSZ_TOPLEFT ) {
					rNew.MoveBy( 0, (*_prRect).bottom - rNew.bottom );
				}
				// If the drag was on the left, move the rectangle to maintain the RIGHT coordinate.
				if ( _iEdge == WMSZ_BOTTOMLEFT || _iEdge == WMSZ_TOPLEFT ) {
					rNew.MoveBy( (*_prRect).right - rNew.right, 0 );
				}
				(*_prRect) = rNew;
				m_bnEmulator.SetScale( dScale );
			}
			// dragging verticals expands the height.
			else if ( _iEdge == WMSZ_LEFT || _iEdge == WMSZ_RIGHT ) {
				double dScale = double( _prRect->Width() - rBorders.Width() ) / FinalWidth( 1.0 );
				dScale = std::round( dScale * CBeesNes::LSN_SCALE_STEPS ) / CBeesNes::LSN_SCALE_STEPS;

				LSW_RECT rNew = FinalWindowRect( dScale );
				// If the drag was on the left, move the rectangle to maintain the RIGHT coordinate.
				if ( _iEdge == WMSZ_LEFT ) {
					rNew.MoveBy( (*_prRect).right - rNew.right, 0 );
				}
				(*_prRect) = rNew;
				m_bnEmulator.SetScale( dScale );
			}
			return LSW_H_HANDLED;
		}

		return LSW_H_CONTINUE;
	}

	/**
	 * The WM_INITMENUPOPUP handler.
	 *
	 * \param _hMenu A handle to the drop-down menu or submenu.
	 * \param _wPos The zero-based relative position of the menu item that opens the drop-down menu or submenu.
	 * \param _bIsWindowMenu Indicates whether the drop-down menu is the window menu. If the menu is the window menu, this parameter is TRUE; otherwise, it is FALSE.
	 * \return Returns an LSW_HANDLED code.
	 */
	CWidget::LSW_HANDLED CMainWindow::InitMenuPopup( HMENU _hMenu, WORD /*_wPos*/, BOOL _bIsWindowMenu ) {
		if ( _bIsWindowMenu ) { return LSW_H_CONTINUE; }
		for ( int I = ::GetMenuItemCount( _hMenu ); --I >= 0; ) {
			
			UINT uiId = ::GetMenuItemID( _hMenu, I );
			switch ( uiId ) {
#define LSN_CHECK_SCALE( SCALE )																																						\
	case CMainWindowLayout::LSN_MWMI_VIDEO_SIZE_ ## SCALE ## X : {																														\
		MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetScale() == double( SCALE ) ? MFS_CHECKED : MFS_UNCHECKED ) };	\
		::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );																															\
		break;																																											\
	}
				LSN_CHECK_SCALE( 1 );
				LSN_CHECK_SCALE( 2 );
				LSN_CHECK_SCALE( 3 );
				LSN_CHECK_SCALE( 4 );
				LSN_CHECK_SCALE( 5 );
				LSN_CHECK_SCALE( 6 );
				LSN_CHECK_SCALE( 7 );
				LSN_CHECK_SCALE( 8 );
				LSN_CHECK_SCALE( 9 );
				LSN_CHECK_SCALE( 10 );
#undef LSN_CHECK_SCALE
#define LSN_CHECK_SCALE( CASE, SCALE )																																					\
	case CMainWindowLayout::CASE : {																																					\
		MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetScale() == double( SCALE ) ? MFS_CHECKED : MFS_UNCHECKED ) };	\
		::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );																															\
		break;																																											\
	}
				LSN_CHECK_SCALE( LSN_MWMI_VIDEO_SIZE_1_75X, 1.75 );
				LSN_CHECK_SCALE( LSN_MWMI_VIDEO_SIZE_3_5X, 3.5 );
				LSN_CHECK_SCALE( LSN_MWMI_VIDEO_SIZE_5_25X, 5.25 );
				LSN_CHECK_SCALE( LSN_MWMI_VIDEO_SIZE_8_75X, 8.75 );
				LSN_CHECK_SCALE( LSN_MWMI_VIDEO_SIZE_10_5X, 10.5 );
#undef LSN_CHECK_SCALE
				case CMainWindowLayout::LSN_MWMI_PAUSE : {
					try {
						std::wstring wStr = m_bnEmulator.RomIsPaused() ? LSN_LSTR( LSN_GAME_UNPAUSE ) : LSN_LSTR( LSN_GAME_PAUSE );

						if ( m_woWindowOptions.ukPauseKey.bKeyCode ) {
							wStr += L"\t" + CHelpers::ToString( m_woWindowOptions.ukPauseKey, false );
						}

						MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STRING, .dwTypeData = const_cast<LPWSTR>(wStr.c_str()) };
						::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					} catch ( ... ) {}
					break;
				}
				case CMainWindowLayout::LSN_MWMI_RESET : {
					try {
						std::wstring wStr = LSN_LSTR( LSN_GAME_RESET );

						if ( m_woWindowOptions.ukPauseKey.bKeyCode ) {
							wStr += L"\t" + CHelpers::ToString( m_woWindowOptions.ukResetKey, false );
						}

						MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STRING, .dwTypeData = const_cast<LPWSTR>(wStr.c_str()) };
						::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					} catch ( ... ) {}

					::EnableMenuItem(
						_hMenu, uiId,
						MF_BYCOMMAND | (m_bnEmulator.IsRomLoaded() ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_POWER_CYCLE : {
					try {
						std::wstring wStr = LSN_LSTR( LSN_GAME_POWER_CYCLE );

						if ( m_woWindowOptions.ukPauseKey.bKeyCode ) {
							wStr += L"\t" + CHelpers::ToString( m_woWindowOptions.ukHardResetKey, false );
						}

						MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STRING, .dwTypeData = const_cast<LPWSTR>(wStr.c_str()) };
						::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					} catch ( ... ) {}

					::EnableMenuItem(
						_hMenu, uiId,
						MF_BYCOMMAND | (m_bnEmulator.IsRomLoaded() ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_RELOAD_ROM : {
					::EnableMenuItem(
						_hMenu, uiId,
						MF_BYCOMMAND | (!m_u16sLastRom.empty() ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_POWER_OFF : {
					::EnableMenuItem(
						_hMenu, uiId,
						MF_BYCOMMAND | (m_bnEmulator.IsRomLoaded() ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_FULL_SCREEN : {
					try {
						std::wstring wStr = LSN_LSTR( LSN_FULL_SCREEN );

						if ( m_woWindowOptions.ukBorderlessExitKey.bKeyCode ) {
							wStr += L"\t" + CHelpers::ToString( m_woWindowOptions.ukBorderlessExitKey, false );
						}

						MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STRING, .dwTypeData = const_cast<LPWSTR>(wStr.c_str()) };
						::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					} catch ( ... ) {}

					// Checked while in borderless mode; disabled whenever ToggleBorderless() would do nothing.
					bool bCanToggle = m_bMaximized ? m_wpPlacement.bInBorderless : m_woWindowOptions.bGoBorderless;
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE,
						.fState = UINT( (m_wpPlacement.bInBorderless ? MFS_CHECKED : MFS_UNCHECKED) | (bCanToggle ? MFS_ENABLED : MFS_GRAYED) ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}

				case CMainWindowLayout::LSN_MWMI_TOOLS_RECORD : {
					try {
						// Record when not recording, Recording Pending... while waiting for the start condition (selecting it cancels the
						//	recording), and Stop Recording while recording.
						std::wstring wStr = m_bnEmulator.IsVideoExportPending() ? LSN_LSTR( LSN_TOOLS_RECORDING_PENDING ) :
							(m_bnEmulator.IsExportingVideo() ? LSN_LSTR( LSN_TOOLS_STOP_RECORDING ) : LSN_LSTR( LSN_TOOLS_RECORD ));

						if ( m_woWindowOptions.ukRecordVideoKey.bKeyCode ) {
							wStr += L"\t" + CHelpers::ToString( m_woWindowOptions.ukRecordVideoKey, false );
						}

						MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STRING, .dwTypeData = const_cast<LPWSTR>(wStr.c_str()) };
						::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					} catch ( ... ) {}
					break;
				}

				case CMainWindowLayout::LSN_MWMI_TOOLS_PLAY_INPUT_MOVIE : {
					::EnableMenuItem(
						_hMenu, uiId,
						MF_BYCOMMAND | (m_bnEmulator.IsRomLoaded() ? MF_ENABLED : MF_GRAYED) );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_TOOLS_STOP_INPUT_MOVIE : {
					::EnableMenuItem(
						_hMenu, uiId,
						MF_BYCOMMAND | (m_bnEmulator.IsPlayingInputMovie() ? MF_ENABLED : MF_GRAYED) );
					break;
				}

				case CMainWindowLayout::LSN_MWMI_TOOLS_SCREENSHOT : {}							LSN_FALLTHROUGH
				case CMainWindowLayout::LSN_MWMI_TOOLS_EXPORT_SIGNAL : {
					try {
						const bool bScreenshot = uiId == CMainWindowLayout::LSN_MWMI_TOOLS_SCREENSHOT;
						const CUiKey & ukKey = bScreenshot ? m_woWindowOptions.ukScreenshotKey : m_woWindowOptions.ukExportSignalKey;
						std::wstring wStr = bScreenshot ? LSN_LSTR( LSN_TOOLS_SCREENSHOT ) : LSN_LSTR( LSN_TOOLS_EXPORT_SIGNAL );
						if ( ukKey.bKeyCode ) {
							wStr += L"\t" + CHelpers::ToString( ukKey, false );
						}
						MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STRING, .dwTypeData = const_cast<LPWSTR>(wStr.c_str()) };
						::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					} catch ( ... ) {}
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE,
						.fState = UINT( (m_bnEmulator.GetSystem() && m_bnEmulator.GetSystem()->IsRomLoaded()) ? MFS_ENABLED : MFS_GRAYED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}

				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_NONE : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_INDEXED ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
#ifdef LSN_DX9
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_PALETTE : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_INDEXED_DX9 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_NTSC_BLARGG_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_NTSC_BLARGG_DX9 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_NTSC_J_BLARGG_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_NTSC_J_BLARGG_DX9 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_NTSC_CRT_FULL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_NTSC_CRT_FULL_DX9 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_NTSC_J_CRT_FULL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_NTSC_J_CRT_FULL_DX9 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_PAL_CRT_FULL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_PAL_CRT_FULL_DX9 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_DENDY_CRT_FULL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_DENDY_CRT_FULL_DX9 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_NTSC_LSPIRO_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_LSPIRONTSC_DX9 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_NTSC_J_LSPIRO_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_LSPIRONTSC_J_DX9 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}

				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_PAL_LSPIRO_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_LSPIROPAL_DX9 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_DENDY_LSPIRO_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_LSPIRODENDY_DX9 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_PALM_LSPIRO_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_LSPIROPALM_DX9 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_PALN_LSPIRO_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_LSPIROPALN_DX9 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}

				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_AUTO_CRT_FULL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_AUTO_CRT_FULL_DX9 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX9_AUTO_LSPIRO_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_LSPIRO_AUTO_DX9 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
#endif	// #ifdef LSN_DX9

#ifdef LSN_DX12
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_PALETTE : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_INDEXED_DX12 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_NTSC_BLARGG_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_NTSC_BLARGG_DX12 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_NTSC_J_BLARGG_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_NTSC_J_BLARGG_DX12 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_NTSC_LSPIRO_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_LSPIRONTSC_DX12 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_NTSC_J_LSPIRO_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_LSPIRONTSC_J_DX12 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}

				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_PAL_LSPIRO_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_LSPIROPAL_DX12 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_DENDY_LSPIRO_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_LSPIRODENDY_DX12 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_PALM_LSPIRO_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_LSPIROPALM_DX12 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_PALN_LSPIRO_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_LSPIROPALN_DX12 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_NTSC_CRT_FULL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_NTSC_CRT_FULL_DX12 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_NTSC_J_CRT_FULL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_NTSC_J_CRT_FULL_DX12 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_PAL_CRT_FULL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_PAL_CRT_FULL_DX12 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_DENDY_CRT_FULL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_DENDY_CRT_FULL_DX12 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_AUTO_CRT_FULL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_AUTO_CRT_FULL_DX12 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DX12_AUTO_LSPIRO_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_LSPIRO_AUTO_DX12 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
#endif	// #ifdef LSN_DX12


#ifdef LSN_VULKAN1
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_PALETTE : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_INDEXED_VULKAN1 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_NTSC_BLARGG_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_NTSC_BLARGG_VULKAN1 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_NTSC_J_BLARGG_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_NTSC_J_BLARGG_VULKAN1 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_NTSC_LSPIRO_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_LSPIRONTSC_VULKAN1 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_NTSC_J_LSPIRO_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_LSPIRONTSC_J_VULKAN1 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}

				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_PAL_LSPIRO_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_LSPIROPAL_VULKAN1 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_DENDY_LSPIRO_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_LSPIRODENDY_VULKAN1 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_PALM_LSPIRO_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_LSPIROPALM_VULKAN1 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_PALN_LSPIRO_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_LSPIROPALN_VULKAN1 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_NTSC_CRT_FULL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_NTSC_CRT_FULL_VULKAN1 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_NTSC_J_CRT_FULL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_NTSC_J_CRT_FULL_VULKAN1 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_PAL_CRT_FULL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_PAL_CRT_FULL_VULKAN1 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_DENDY_CRT_FULL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_DENDY_CRT_FULL_VULKAN1 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_AUTO_CRT_FULL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_AUTO_CRT_FULL_VULKAN1 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_VULKAN1_AUTO_LSPIRO_UPSCALED : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_LSPIRO_AUTO_VULKAN1 ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
#endif	// #ifdef LSN_VULKAN1


				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_NTSC_BLARGG : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_NTSC_BLARGG ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				/*case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_PAL_BLARGG : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_PAL_BLARGG ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}*/
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_NTSC_LSPIRO : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_NTSC_LSPIRO ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_PAL_LSPIRO : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_PAL_LSPIRO ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DENDY_LSPIRO : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_DENDY_LSPIRO ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_PALM_LSPIRO : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_PALM_LSPIRO ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_PALN_LSPIRO : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_PALN_LSPIRO ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				
				case CMainWindowLayout::LSN_MWMI_REGION_AUTO : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.Options().pmRegion == LSN_PPU_METRICS::LSN_PM_UNKNOWN ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_REGION_NTSC_M : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.Options().pmRegion == LSN_PPU_METRICS::LSN_PM_NTSC_M ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_REGION_NTSC_J : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.Options().pmRegion == LSN_PPU_METRICS::LSN_PM_NTSC_J ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_REGION_PAL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.Options().pmRegion == LSN_PPU_METRICS::LSN_PM_PAL ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_REGION_DENDY : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.Options().pmRegion == LSN_PPU_METRICS::LSN_PM_DENDY ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_REGION_PALM : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.Options().pmRegion == LSN_PPU_METRICS::LSN_PM_PALM ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_REGION_PALN : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.Options().pmRegion == LSN_PPU_METRICS::LSN_PM_PALN ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}

				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_NTSC_CRT_FULL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_NTSC_CRT_FULL ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_PAL_CRT_FULL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_PAL_CRT_FULL ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_DENDY_CRT_FULL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_DENDY_CRT_FULL ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				/*case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_AUTO_BLARGG : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_AUTO_BLARGG ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}*/
				/*case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_AUTO_CRT : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_AUTO_CRT ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}*/
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_AUTO_CRT_FULL : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_AUTO_CRT_FULL ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
				case CMainWindowLayout::LSN_MWMI_VIDEO_FILTER_AUTO_LSPIRO : {
					MENUITEMINFOW miiInfo = { .cbSize = sizeof( MENUITEMINFOW ), .fMask = MIIM_STATE, .fState = UINT( m_bnEmulator.GetCurFilter() == CFilterBase::LSN_F_AUTO_LSPIRO ? MFS_CHECKED : MFS_UNCHECKED ) };
					::SetMenuItemInfoW( _hMenu, uiId, FALSE, &miiInfo );
					break;
				}
			}
		}
		return LSW_H_CONTINUE;
	}

	/**
	 * The WM_SYSCOMMAND handler.
	 * 
	 * \param _wCommand The type of system command requested.  One of the SC_* values.
	 * \param _iMouseX Specifies the horizontal position of the cursor, in screen coordinates, if a window menu command is chosen with the mouse. Otherwise, this parameter is not used.
	 * \param _iMouseY Specifies the vertical position of the cursor, in screen coordinates, if a window menu command is chosen with the mouse. This parameter is 1 if the command is chosen using a system accelerator, or zero if using a mnemonic.
	 * \return Returns an LSW_HANDLED code.  Return LSW_H_HANDLED to prevent the command from being sent to the default procedure.
	 **/
	CWidget::LSW_HANDLED CMainWindow::SysCommand( WORD _wCommand, int /*_iMouseX*/, int /*_iMouseY*/ ) {
		switch ( _wCommand & 0xFFF0 ) {
			case SC_MONITORPOWER : {}	// Drop through.
			case SC_SCREENSAVE : {
				return LSW_H_HANDLED;
			}
		}
		return LSW_H_CONTINUE;
	}

	/**
	 * Handles WM_HOTKEY.  Hotkeys registered through the hotkey manager (such as cheat hotkeys) are dispatched to it.
	 * 
	 * \param _iIdentifier The identifier of the hotkey that generated the message.
	 * \param _iVirtualKey The virtual-key code of the hotkey.
	 * \param _iMod The modifier keys.
	 * \return Returns an LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CMainWindow::Hotkey( INT _iIdentifier, INT /*_iVirtualKey*/, INT /*_iMod*/ ) {
		if ( m_bnEmulator.HotkeyManager().HandleHotkey( _iIdentifier ) ) { return LSW_H_HANDLED; }
		return LSW_H_CONTINUE;
	}

	/**
	 * Advances the emulation state by the amount of time that has passed since the last advancement.
	 */
	void CMainWindow::Tick() {
		/*if ( m_psbSystem.get() && m_psbSystem->IsRomLoaded() && m_aiThreadState == LSN_TS_INACTIVE ) {
			m_psbSystem->Tick();
		}*/
	}

	/**
	 * Informs the host that a frame has been rendered.  This typically causes a display update and a framebuffer swap.
	 */
	void CMainWindow::Swap() {
		m_bnEmulator.InputMovieFrameEnd();
		if ( m_bnEmulator.IsExportingVideo() ) {
			// Waits for the previous frame to be rendered and exported (and for FFmpeg if it is behind).
			if ( !m_bnEmulator.VideoExportFrameBoundary() ) {
				if ( !m_abVideoExportErrorPosted.exchange( true ) ) {
					if ( !::PostMessageW( Wnd(), CWinUtilities::LSN_VIDEO_EXPORT_ERROR, 0, 0 ) ) {
						m_abVideoExportErrorPosted = false;
					}
				}
			}
		}
		SwapInternal( true );
	}

	/**
	 * Informs the host that a frame has been rendered.  This typically causes a display update and a framebuffer swap.
	 *
	 * \param _bActuallySwap If true, the source buffer is swapped.  Set to false to re-render the previous source buffer. 
	 */
	void CMainWindow::SwapInternal( bool _bActuallySwap ) {
		{
			lsw::CCriticalSection::CEnterCrit ecCrit( m_csRenderCrit );
			m_bnEmulator.Swap( _bActuallySwap );
		}
		RequestDraw();
	}

	/**
	 * Asks for the current frame to be drawn:  posts a draw request for GPU filters or invalidates the window for software filters.
	 *	Can be called from any thread.
	 **/
	void CMainWindow::RequestDraw() {
		if ( (m_bnEmulator.RenderInfo().pfbPrevFilter && m_bnEmulator.RenderInfo().pfbPrevFilter->IsGpuFilter()) ) {
			// Posted messages outrank input and WM_PAINT, so never let draw requests pile up:  one queued draw always renders the newest frame.
			if ( !m_abGpuDrawQueued.exchange( true ) ) {
				if ( !::PostMessageW( Wnd(), CWinUtilities::LSN_GPU_DRAW, 0, 0 ) ) {
					m_abGpuDrawQueued = false;
				}
			}
		}
		else {
			::RedrawWindow( Wnd(), NULL, NULL,
				RDW_INVALIDATE |
				RDW_NOERASE | RDW_NOFRAME | RDW_ALLCHILDREN );
		}
	}

	/**
	 * Called by the emulator (on the emulation thread) while it waits for a frame to be rendered for a recording.
	 *
	 * \param _pvParm A pointer to this object.
	 **/
	void CMainWindow::ExportRedraw( void * _pvParm ) {
		static_cast<CMainWindow *>(_pvParm)->RequestDraw();
	}

	/**
	 * Dispatches the WM_PAINT messages pending for this thread's windows.  Windows generates WM_PAINT only once no posted or input
	 *	messages are waiting, so a steady stream of LSN_GPU_DRAW posts would otherwise defer the repaints of every window on this
	 *	thread (dialogs included) for as long as the stream lasts.
	 **/
	void CMainWindow::FlushPendingPaints() {
		// PM_QS_PAINT limits the peek to paint messages, so posted and input messages stay queued for the real message loop (dialog
		//	navigation and accelerators still apply to them).  Bounded because a window that never validates keeps producing WM_PAINT.
		MSG mMsg;
		for ( size_t I = 0; I < 64 && ::PeekMessageW( &mMsg, NULL, WM_PAINT, WM_PAINT, PM_REMOVE | PM_QS_PAINT ); ++I ) {
			::DispatchMessageW( &mMsg );
		}
	}

	/**
	 * Starts running the rom on a thread.  Tick() no longer becomes useful while the emulator is running in its own thread.
	 */
	void CMainWindow::StartThread() {
		StopThread();
		if ( m_bnEmulator.GetSystem() && m_bnEmulator.GetSystem()->IsRomLoaded() ) {
			m_ptThread = std::make_unique<std::thread>( EmuThread, this );
		}
	}

	/**
	 * Stops the game thread and waits for it to join before returning.
	 */
	void CMainWindow::StopThread() {
		if ( m_ptThread.get() ) {
			if ( m_aiThreadState == LSN_TS_ACTIVE ) {
				m_aiThreadState = LSN_TS_STOP;
				// While a movie is being exported, the emulation thread can be waiting for this thread to render a frame (or for FFmpeg).
				//	Render those frames here so that none is lost; give up on them only if they cannot be rendered or FFmpeg stops responding.
				auto aLastProgress = std::chrono::steady_clock::now();
				bool bAborted = false;
				while ( true ) {
					std::this_thread::sleep_for( std::chrono::milliseconds( 1 ) );
					if ( m_aiThreadState != LSN_TS_STOP ) { break; }
					if ( bAborted ) { continue; }
					if ( !m_bnEmulator.IsExportingVideo() ) {
						m_bnEmulator.SetVideoExportAbort( true );
						bAborted = true;
					}
					else if ( m_bnEmulator.ExportFramePending() && m_bExportRenderOnStop ) {
						m_bInternalPaint = true;
						Paint();
						m_bInternalPaint = false;
						if ( !m_bnEmulator.ExportFramePending() ) { aLastProgress = std::chrono::steady_clock::now(); }
					}
					if ( !bAborted && std::chrono::steady_clock::now() - aLastProgress > std::chrono::seconds( m_bExportRenderOnStop ? 10 : 0 ) ) {
						m_bnEmulator.SetVideoExportAbort( true );
						bAborted = true;
					}
				}
				m_ptThread->join();
				if ( bAborted ) { m_bnEmulator.SetVideoExportAbort( false ); }
			}
			m_ptThread.reset();
		}
	}

	/**
	 * Polls the given port and returns a byte containing the result of polling by combining the LSN_INPUT_BITS values.
	 *
	 * \param _ui8Value The value being written to $4016.
	 * \return Returns the result of polling the given port.
	 */
	void CMainWindow::PollPort( uint8_t _ui8Value ) {
		if ( GetFocus() ) {
			lsw::CCriticalSection::CEnterCrit ecCrit( m_csControllerCrit );
			for ( size_t I = 0; I < m_pdi8cControllers.size(); ++I ) {
				m_pdi8cControllers[I]->Poll();
			}
			m_bnEmulator.Write4016( _ui8Value );
#if 0
			uint8_t ui8Ret = 0;
			if ( m_ptThread.get() ) {
				// We only need to use critical sections on threaded implementations.
				lsw::CCriticalSection::CEnterCrit ecCrit( m_csControllerCrit );

				SHORT sState;
#define LSN_TICK_RAPID( RAPID_IDX, BUTTON )														\
		if ( m_bnEmulator.RapidFire()[RAPID_IDX] & 0b10000000 ) {								\
			ui8Ret |= BUTTON; bFoundInput = true;												\
		}																						\
		m_bnEmulator.RapidFire()[RAPID_IDX] = _rotl8( m_bnEmulator.RapidFire()[RAPID_IDX], 1 );
#define LSN_CKECK( MAIN_KEY, RAPID_KEY, RAPID_IDX, BUTTON )										\
	sState = ::GetAsyncKeyState( RAPID_KEY );													\
	if ( sState & 0x8000 ) {																	\
		LSN_TICK_RAPID( RAPID_IDX, BUTTON );													\
	}																							\
	else {																						\
		m_bnEmulator.RapidFire()[RAPID_IDX] = 0b11110000;										\
		sState = ::GetAsyncKeyState( MAIN_KEY );												\
		if ( sState & 0x8000 ) { ui8Ret |= BUTTON; bFoundInput = true; }						\
	}
				if ( m_pdi8cControllers.size() >= 1 ) {
					m_pdi8cControllers[0]->Poll();
				}
				
				bool bFoundInput = false;
				if ( m_pdi8cControllers.size() >= 1 ) {
					auto & mMap = m_pdi8cControllers[0]->ButtonMap();
					if ( m_pdi8cControllers[0]->PollButton( mMap.ui8RapidMap[CUsbControllerBase::LSN_B_B] ) ) { LSN_TICK_RAPID( 0, LSN_IB_B ); }
					else {
						m_bnEmulator.RapidFire()[0] = 0b11110000;
						if ( m_pdi8cControllers[0]->PollButton( mMap.ui8ButtonMap[CUsbControllerBase::LSN_B_B] ) ) { ui8Ret |= LSN_IB_B; bFoundInput = true; }
					}
				}
				if ( !bFoundInput ) {
					LSN_CKECK( 'L', VK_OEM_PERIOD, 0, LSN_IB_B );
				}

				bFoundInput = false;
				if ( m_pdi8cControllers.size() >= 1 ) {
					auto & mMap = m_pdi8cControllers[0]->ButtonMap();
					if ( m_pdi8cControllers[0]->PollButton( mMap.ui8RapidMap[CUsbControllerBase::LSN_B_A] ) ) { LSN_TICK_RAPID( 1, LSN_IB_A ); }
					else {
						m_bnEmulator.RapidFire()[1] = 0b11110000;
						if ( m_pdi8cControllers[0]->PollButton( mMap.ui8ButtonMap[CUsbControllerBase::LSN_B_A] ) ) { ui8Ret |= LSN_IB_A; bFoundInput = true; }
					}
				}
				if ( !bFoundInput ) {
					LSN_CKECK( VK_OEM_1, VK_OEM_2, 1, LSN_IB_A );
				}

				bFoundInput = false;
				if ( m_pdi8cControllers.size() >= 1 ) {
					auto & mMap = m_pdi8cControllers[0]->ButtonMap();
					if ( m_pdi8cControllers[0]->PollButton( mMap.ui8RapidMap[CUsbControllerBase::LSN_B_SELECT] ) ) { LSN_TICK_RAPID( 2, LSN_IB_SELECT ); }
					else {
						m_bnEmulator.RapidFire()[2] = 0b11110000;
						if ( m_pdi8cControllers[0]->PollButton( mMap.ui8ButtonMap[CUsbControllerBase::LSN_B_SELECT] ) ) { ui8Ret |= LSN_IB_SELECT; bFoundInput = true; }
					}
				}
				if ( !bFoundInput ) {
					LSN_CKECK( 'O', '9', 2, LSN_IB_SELECT );
				}

				bFoundInput = false;
				if ( m_pdi8cControllers.size() >= 1 ) {
					auto & mMap = m_pdi8cControllers[0]->ButtonMap();
					if ( m_pdi8cControllers[0]->PollButton( mMap.ui8RapidMap[CUsbControllerBase::LSN_B_START] ) ) { LSN_TICK_RAPID( 3, LSN_IB_START ); }
					else {
						m_bnEmulator.RapidFire()[3] = 0b11110000;
						if ( m_pdi8cControllers[0]->PollButton( mMap.ui8ButtonMap[CUsbControllerBase::LSN_B_START] ) ) { ui8Ret |= LSN_IB_START; bFoundInput = true; }
					}
				}
				if ( !bFoundInput ) {
					LSN_CKECK( 'P', '0', 3, LSN_IB_START );
				}

				bFoundInput = false;
				auto ui16Pov0 = m_pdi8cControllers.size() >= 1 ? static_cast<int16_t>(m_pdi8cControllers[0]->PollPov( 0 )) : 0xFFFF;
				if ( m_pdi8cControllers.size() >= 1 ) {
					if ( static_cast<int16_t>(m_pdi8cControllers[0]->AxisY()) < -250 ||
						((ui16Pov0 >= 0 && ui16Pov0 <= 4500) ||
						(ui16Pov0 >= 31500 && ui16Pov0 <= 36000)) ) { ui8Ret |= LSN_IB_UP; bFoundInput = true; }
				}
				if ( !bFoundInput ) {
					LSN_CKECK( 'W', '2', 4, LSN_IB_UP );
				}

				bFoundInput = false;
				if ( m_pdi8cControllers.size() >= 1 ) {
					if ( static_cast<int16_t>(m_pdi8cControllers[0]->AxisY()) > 250 ||
						(ui16Pov0 >= 13500 && ui16Pov0 <= 22500)
						/*ui16Pov0 == 18000*/ ) { ui8Ret |= LSN_IB_DOWN; bFoundInput = true; }
				}
				if ( !bFoundInput ) {
					LSN_CKECK( 'S', 'X', 5, LSN_IB_DOWN );
				}

				bFoundInput = false;
				if ( m_pdi8cControllers.size() >= 1 ) {
					if ( static_cast<int16_t>(m_pdi8cControllers[0]->AxisX()) < -250 ||
						(ui16Pov0 >= 22500 && ui16Pov0 <= 31500)
						/*ui16Pov0 == 27000*/ ) { ui8Ret |= LSN_IB_LEFT; bFoundInput = true; }
				}
				if ( !bFoundInput ) {
					LSN_CKECK( 'A', 'Q', 6, LSN_IB_LEFT );
				}

				bFoundInput = false;
				if ( m_pdi8cControllers.size() >= 1 ) {
					if ( static_cast<int16_t>(m_pdi8cControllers[0]->AxisX()) > 250 ||
						(ui16Pov0 >= 4500 && ui16Pov0 <= 13500)
						/*ui16Pov0 == 9000*/ ) { ui8Ret |= LSN_IB_RIGHT; bFoundInput = true; }
				}
				if ( !bFoundInput ) {
					LSN_CKECK( 'D', 'E', 7, LSN_IB_RIGHT );
				}
#undef LSN_CKECK
#undef LSN_TICK_RAPID
			}
			else {
				BYTE bPoll[256];
				::GetKeyboardState( bPoll );
				
				if ( bPoll['L'] & 0x80 ) { ui8Ret |= LSN_IB_B; }
				if ( bPoll[VK_OEM_1] & 0x80 ) { ui8Ret |= LSN_IB_A; }

				if ( bPoll['O'] & 0x80 ) { ui8Ret |= LSN_IB_SELECT; }
				if ( bPoll['P'] & 0x80 ) { ui8Ret |= LSN_IB_START; }

				if ( bPoll['W'] & 0x80 ) { ui8Ret |= LSN_IB_UP; }
				if ( bPoll['S'] & 0x80 ) { ui8Ret |= LSN_IB_DOWN; }
				if ( bPoll['A'] & 0x80 ) { ui8Ret |= LSN_IB_LEFT; }
				if ( bPoll['D'] & 0x80 ) { ui8Ret |= LSN_IB_RIGHT; }
			}

			return ui8Ret;
#endif
		}
		else {
			// Without focus the controllers still see every strobe, but nothing reads as pressed.
			lsw::CCriticalSection::CEnterCrit ecCrit( m_csControllerCrit );
			m_bnEmulator.Write4016( _ui8Value, false );
		}
	}

	/**
	 * Handles a read of $4016/$4017.
	 * 
	 * \param _ui16Address The address being read.
	 * \return Returns the desired read value.
	 **/
	uint8_t CMainWindow::Read( uint16_t _ui16Address ) {
		lsw::CCriticalSection::CEnterCrit ecCrit( m_csControllerCrit );
		if ( _ui16Address == 0x4016 ) {
			return m_bnEmulator.Read4016();
		}
		else {	// _ui16Address == 0x4017
			return m_bnEmulator.Read4017();
		}
	}

	/**
	 * Virtual client rectangle.  Can be used for things that need to be adjusted based on whether or not status bars, toolbars, etc. are present.
	 *
	 * \param _pwChild Optional child control.
	 * \return Returns the virtual client rectangle of this object or of the optional child object.
	 */
	const lsw::LSW_RECT CMainWindow::VirtualClientRect( const CWidget * /*_pwChild*/ ) const {
		LSW_RECT rTemp = ClientRect( this );
		/*const CRebar * plvRebar = static_cast<const CRebar *>(FindChild( CWinUtilities::LSN_MWI_REBAR0 ));
		if ( plvRebar ) {
			LSW_RECT rRebar = plvRebar->ClientRect( this );
			rTemp.top += rRebar.Height();
		}*/

		rTemp.bottom -= m_rStatusBarRect.Height();
		return rTemp;
	}

	/**
	 * Gets the status bar.
	 *
	 * \return the status bar.
	 */
	lsw::CStatusBar * CMainWindow::StatusBar() {
		return static_cast<lsw::CStatusBar *>(FindChild( CWinUtilities::LSN_MWI_STATUSBAR ));
	}

	/**
	 * Gets the status bar.
	 *
	 * \return the status bar.
	 */
	const lsw::CStatusBar * CMainWindow::StatusBar() const {
		return static_cast<const lsw::CStatusBar *>(FindChild( CWinUtilities::LSN_MWI_STATUSBAR ));
	}

	/**
	 * Updates the GPU palette for GPU-enabled palette rendering.
	 **/
	void CMainWindow::UpdateGpuPalette() {
		m_bnEmulator.UpdateGpuPalette();
	}

	/**
	 * Shows the iPatch window.
	 **/
	void CMainWindow::ShowPatchWindow() {
		if ( m_pwPatchWindow ) {
			m_pwPatchWindow->SetFocus();
		}
		else {
			m_pwPatchWindow = CPatchWindowLayout::CreatePatchWindow( nullptr, m_bnEmulator.Options() );
			if ( m_pwPatchWindow ) { m_pwPatchWindow->SetWidgetParent( this ); }
		}
	}

	/**
	 * Shows the Wave Editor.
	 **/
	void CMainWindow::ShowWavEditor() {
		if ( m_pwWavEditorWindow ) {
			m_pwWavEditorWindow->SetFocus();
		}
		else {
			m_pwWavEditorWindow = CWavEditorWindowLayout::CreateWavEditorWindow( nullptr, m_bnEmulator.Options() );
			if ( m_pwWavEditorWindow ) { m_pwWavEditorWindow->SetWidgetParent( this ); }
		}
	}

	/**
	 * Shows the Cheats dialog.
	 **/
	void CMainWindow::ShowCheats() {
		CCheatsWindowLayout::CreateCheatsDialog( this, &m_bnEmulator.CheatManager() );
	}

	/**
	 * Shows the About dialog.
	 **/
	void CMainWindow::ShowAbout() {
		CAboutWindowLayout::CreateAboutDialog( this );
	}

	/**
	 * Takes a screenshot of the next frame that is drawn (the current frame is drawn again if no new frame is coming).  Used by both the
	 *	Take Screenshot menu item and its hotkey.  Does nothing if no ROM is loaded.
	 **/
	void CMainWindow::TakeScreenshot() {
		if ( !m_bnEmulator.GetSystem() || !m_bnEmulator.GetSystem()->IsRomLoaded() ) { return; }
		m_bnEmulator.RequestScreenshot();
		if ( !RomIsRunning() ) {
			{
				lsw::CCriticalSection::CEnterCrit ecCrit( m_csRenderCrit );
				m_bnEmulator.RefreshFrame();
			}
			RequestDraw();
		}
	}

	/**
	 * Exports the composite signal of the last complete frame (every PPU dot, including sync, blanking, color burst, and borders) to
	 *	the Signals folder.  Used by both the Export PPU Signal menu item and its hotkey.  Does nothing if no ROM is loaded.
	 **/
	void CMainWindow::ExportPpuSignal() {
		m_bnEmulator.ExportPpuSignal();
	}

	/**
	 * Opens one of the folders into which the emulator saves files in Explorer, creating it first if nothing has been saved into it yet.
	 * 
	 * \param _ofFolder The folder to open.
	 **/
	void CMainWindow::OpenOutputFolder( CBeesNes::LSN_OUTPUT_FOLDER _ofFolder ) {
		const std::wstring wsFolder = m_bnEmulator.PrepareOutputFolder( _ofFolder );
		if ( wsFolder.empty() ) {
			::MessageBeep( MB_ICONWARNING );
			return;
		}
		::ShellExecuteW( Wnd(), L"open", wsFolder.c_str(), nullptr, nullptr, SW_SHOWNORMAL );
	}

	/**
	 * Starts recording a video if not recording, otherwise stops recording (or cancels a recording that is waiting for its start
	 *	condition).  Used by both the Record menu item and its hotkey.  Any error is shown in a message box.
	 **/
	void CMainWindow::ToggleVideoRecording() {
		// The emulation thread is stopped meanwhile so that it is not in the middle of a frame.
		bool bWasRunning = m_ptThread.get() != nullptr;
		StopThread();
		std::wstring wsError;
		HCURSOR hOldCursor = ::SetCursor( ::LoadCursorW( NULL, IDC_WAIT ) );
		bool bOk = m_bnEmulator.IsExportingVideo() ? m_bnEmulator.StopVideoExport( wsError ) : m_bnEmulator.StartVideoExport( wsError );
		::SetCursor( hOldCursor );
		m_abVideoExportErrorPosted = false;
		if ( !bOk || !wsError.empty() ) {
			lsw::CBase::MessageBoxError( Wnd(), wsError.c_str(), LSN_LSTR( LSN_VE_TITLE ) );
		}
		if ( bWasRunning ) { StartThread(); }
	}

	/**
	 * Shows the Video Recording Settings dialog.  Changes apply to the next recording.
	 **/
	void CMainWindow::ShowVideoRecordingSettings() {
		CVideoRecordingWindowLayout::CreateVideoRecordingDialog( this, m_bnEmulator.Options().veoVideoExport, m_bnEmulator.ConsoleFrameRate(),
			CBeesNes::DefaultMoviesFolder() );
	}

	/**
	 * Shows the Play Input Movie dialog and starts playing the chosen movie (and recording a video of it if asked).  Any error is shown
	 *	in a message box.
	 **/
	void CMainWindow::ShowPlayInputMovie() {
		if ( !m_bnEmulator.IsRomLoaded() ) {
			lsw::CBase::MessageBoxError( Wnd(), LSN_LSTR( LSN_IM_NO_ROM ), LSN_LSTR( LSN_IM_TITLE ) );
			return;
		}
		CInputMovie imMovie;
		if ( !CInputMovieWindowLayout::CreateInputMovieDialog( this, m_imoInputMovie, m_wsInputMoviePath, m_bnEmulator.Options().wsInputMovieFolder, imMovie ) ) { return; }

		bool bWasRunning = m_ptThread.get() != nullptr;
		StopThread();
		std::wstring wsError;
		HCURSOR hOldCursor = ::SetCursor( ::LoadCursorW( NULL, IDC_WAIT ) );
		bool bOk = m_bnEmulator.StartInputMovie( std::move( imMovie ), m_imoInputMovie, wsError );
		::SetCursor( hOldCursor );
		m_abVideoExportErrorPosted = false;
		if ( !wsError.empty() ) {
			lsw::CBase::MessageBoxError( Wnd(), wsError.c_str(), bOk ? LSN_LSTR( LSN_VE_TITLE ) : LSN_LSTR( LSN_IM_TITLE ) );
		}
		if ( bWasRunning || bOk ) { StartThread(); }
	}

	/**
	 * Stops playing the input movie, and stops the video recording that was started with it.
	 **/
	void CMainWindow::StopInputMovie() {
		bool bWasRunning = m_ptThread.get() != nullptr;
		StopThread();
		const bool bStopExport = m_bnEmulator.InputMovieOwnsExport();
		m_bnEmulator.StopInputMovie();
		if ( bStopExport ) {
			std::wstring wsError;
			HCURSOR hOldCursor = ::SetCursor( ::LoadCursorW( NULL, IDC_WAIT ) );
			bool bOk = m_bnEmulator.StopVideoExport( wsError );
			::SetCursor( hOldCursor );
			m_abVideoExportErrorPosted = false;
			if ( !bOk || !wsError.empty() ) {
				lsw::CBase::MessageBoxError( Wnd(), wsError.c_str(), LSN_LSTR( LSN_VE_TITLE ) );
			}
		}
		if ( bWasRunning ) { StartThread(); }
	}

	/**
	 * Applies the video options (filters, palettes, and host display) to the emulator.  Used by the Video Options dialog for live previews.
	 **/
	void CMainWindow::ApplyVideoOptions() {
		// The emulation thread is stopped meanwhile so that it is not in the middle of a frame.
		bool bWasRunning = m_ptThread.get() != nullptr;
		StopThread();
		m_bnEmulator.ApplyFilterOptions();
		m_bnEmulator.ApplyPaletteOptions();
		bool bDraw;
		{
			lsw::CCriticalSection::CEnterCrit ecCrit( m_csRenderCrit );
			// Make a changed filter current now and draw with it:  the last frame if it takes the same PPU output, otherwise black.  The
			//	old filter is deactivated after the next draw, so waiting for the next frame (or forever while paused or with no ROM) would
			//	draw with a deactivated filter.
			bDraw = m_bnEmulator.ShowFilterChange();
		}
		if ( bWasRunning ) { StartThread(); }
		if ( bDraw ) { RequestDraw(); }
		if ( m_bnEmulator.UpdateRatioActual() ) {
			UpdateRatio();
			if ( !m_bMaximized ) {
				LSW_RECT rFinal = FinalWindowRect();
				::MoveWindow( Wnd(), rFinal.left, rFinal.top, rFinal.Width(), rFinal.Height(), TRUE );
			}
		}
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Determines whether a ROM is loaded and running (not paused), in which case new frames are drawn as they are made.
	 *
	 * \return Returns true if a ROM is loaded and not paused.
	 **/
	bool CMainWindow::RomIsRunning() {
		return m_bnEmulator.GetSystem() && m_bnEmulator.GetSystem()->IsRomLoaded() && !m_bnEmulator.RomIsPaused() && m_ptThread.get() != nullptr;
	}

	/**
	 * Draws the frame on screen again after the window changed size, entered or left full screen, or changed scale:  black if no ROM has
	 *	made a frame yet, otherwise the last PPU output through the current filter (see CBeesNes::RefreshFrame()).  GPU filters also
	 *	resize their swap chains first.  Does nothing while a ROM is running (its next frame is drawn soon enough).
	 **/
	void CMainWindow::RefreshView() {
		// A running ROM draws its next frame soon enough; nothing special is done for it.
		if ( RomIsRunning() ) { return; }
		m_bnEmulator.WindowResized();
		bool bDraw;
		{
			lsw::CCriticalSection::CEnterCrit ecCrit( m_csRenderCrit );
			bDraw = m_bnEmulator.RefreshFrame();
		}
		if ( bDraw ) { RequestDraw(); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Gets the window rectangle for correct output at a given scale and ratio.
	 *
	 * \param _dScale A scale override or -1.0 to use m_dScale.
	 * \return Returns the window rectangle for a given client area, derived from the desired output scale and ratio.
	 */
	LSW_RECT CMainWindow::FinalWindowRect( double _dScale ) const {
		
		LONG lHeight = 0L;
		const lsw::CRebar * plvRebar = static_cast<const lsw::CRebar *>(FindChild( CWinUtilities::LSN_MWI_REBAR0 ));
		if ( plvRebar ) {
			lHeight += plvRebar->WindowRect().Height();
		}
		const lsw::CStatusBar * psbStatus = StatusBar();
		if ( psbStatus ) {
			lHeight += psbStatus->WindowRect().Height();
		}
		LSW_RECT rClientRect;
		rClientRect.Zero();
		rClientRect.SetWidth( FinalWidth( _dScale ) );
		rClientRect.SetHeight( FinalHeight( _dScale ) );
		::AdjustWindowRectEx( &rClientRect, ::GetWindowLongW( Wnd(), GWL_STYLE ),
			TRUE, ::GetWindowLongW( Wnd(), GWL_EXSTYLE ) );
		rClientRect.bottom += lHeight;

		LSW_RECT rScreen = rClientRect.ClientToScreen( Wnd() );
		rScreen.SetWidth( rClientRect.Width() );
		rScreen.SetHeight( rClientRect.Height() );
		return rScreen;
	}

	/**
	 * Updates m_dRatio after a change to m_dRatioActual.
	 */
	void CMainWindow::UpdateRatio() {
		if ( m_pdcClient ) {
			m_bnEmulator.SetRatio( (m_bnEmulator.GetRatioActual() * m_pdcClient->DisplayHeight()) / m_pdcClient->DisplayWidth() );
		}
	}

	/**
	 * Loads a ROM given its in-memory image and its file name.
	 *
	 * \param _vRom The in-memory ROM file.
	 * \param _s16Path The full path to the ROM.
	 * \return Returns true if loading of the ROM succeeded.
	 */
	bool CMainWindow::LoadRom( const std::vector<uint8_t> &_vRom, const std::u16string &_s16Path ) {
		StopThread();
		if ( m_bnEmulator.LoadRom( _vRom, _s16Path, m_bnEmulator.Options().pmRegion ) ) {
			UpdatedConsolePointer();

			if ( m_bnEmulator.GetSystem()->GetRom() ) {
				std::u16string u16Name = LSN_U16STR( LSN_BEESNES ) u": " + CUtilities::NoExtension( CUtilities::GetFileName( m_bnEmulator.GetSystem()->GetRom()->riInfo.s16RomName ) );
				uint16_t ui16Mapper = m_bnEmulator.GetSystem()->GetRom()->riInfo.ui16Mapper;
				if ( ui16Mapper == 4 || ui16Mapper == 37 || ui16Mapper == 118 || ui16Mapper == 119 ) {
					u16Name += u" (" LSN_U16STR( LSN_PARTIAL_SUPPORT ) u")";
				}
				else if ( !m_bnEmulator.GetSystem()->GetRom()->riInfo.bMapperSupported ) {
					u16Name += u" (" LSN_U16STR( LSN_BAD_SUPPORT ) u")";
				}
				::SetWindowTextW( Wnd(), reinterpret_cast<LPCWSTR>(u16Name.c_str()) );
				UpdateOpenRecent();
			}

			ResolveCheatsFromOtherRom();

			{
				CMhsXExports::LSN_DEBUG_LOCK dlLock;
				m_bnEmulator.GetSystem()->ResetState( false );
			}
			m_cClock.SetStartingTick();
			StartThread();
			m_u16sLastRom = _s16Path;
			m_u16sLastZip.clear();
			return true;
		}
		::SetWindowTextW( Wnd(), LSN_LSTR( LSN_BEESNES ) );
		return false;
	}

	/**
	 * After a ROM is loaded (with the emulation thread stopped), asks whether the cheats that are still enabled for a different ROM should be
	 *	kept (moved to the new ROM) or disabled, so that switching ROMs never silently applies or later re-applies cheats meant for another
	 *	game.
	 **/
	void CMainWindow::ResolveCheatsFromOtherRom() {
		CCheatManager & cmCheats = m_bnEmulator.CheatManager();
		size_t sOthers = cmCheats.CountEnabledForOtherRoms();
		if ( !sOthers ) { return; }
		try {
			std::wstring wsMsg = std::vformat( std::wstring_view( LSN_LSTR( LSN_STR_CHEATS_OTHER_ROM ) ), std::make_wformat_args( sOthers ) );
			const bool bKeep = ::MessageBoxW( Wnd(), wsMsg.c_str(), LSN_LSTR( LSN_STR_CHEATS_OTHER_ROM_TITLE ), MB_YESNO | MB_ICONQUESTION ) == IDYES;
			std::vector<uint32_t> vConflicts;
			cmCheats.ResolveOtherRomCheats( bKeep, vConflicts );
			cmCheats.CheatsChanged();
			if ( vConflicts.size() ) {
				size_t sConflicts = vConflicts.size();
				wsMsg = std::vformat( std::wstring_view( LSN_LSTR( LSN_STR_CHEATS_OTHER_ROM_CONFLICTS ) ), std::make_wformat_args( sConflicts ) );
				::MessageBoxW( Wnd(), wsMsg.c_str(), LSN_LSTR( LSN_STR_CHEATS_OTHER_ROM_TITLE ), MB_OK | MB_ICONWARNING );
			}
		}
		catch ( ... ) {
			// Without memory for the question, the safe choice is to not apply cheats meant for another game.
			std::vector<uint32_t> vConflicts;
			cmCheats.ResolveOtherRomCheats( false, vConflicts );
			cmCheats.CheatsChanged();
		}
	}

	/**
	 * Loads a ROM file given a path to a ZIP and a file name inside the ZIP.
	 * 
	 * \param _s16ZipPath The path to the ZIP file.
	 * \param _s16File The file name inside the ZIP path to load.
	 * \return Returns true if the file was loaded.
	 **/
	bool CMainWindow::LoadZipRom( const std::u16string &_s16ZipPath, const std::u16string &_s16File ) {
		lsn::CZipFile zfFile;
		if ( zfFile.Open( _s16ZipPath.c_str() ) ) {
			std::vector<std::u16string> vFiles;
			if ( zfFile.GatherArchiveFiles( vFiles ) ) {
				for ( size_t I = 0; I < vFiles.size(); ++I ) {
					if ( CUtilities::Replace( vFiles[I], u'/', u'\\' ) == _s16File ) {
						std::vector<uint8_t> vExtracted;
						zfFile.ExtractToMemory( vFiles[I], vExtracted );
						std::u16string u16sPath = _s16ZipPath;
						u16sPath += u"{";
						u16sPath.append( vFiles[I].c_str() );
						u16sPath += u"}";
						if ( LoadRom( vExtracted, u16sPath ) ) {
							m_u16sLastZip = _s16ZipPath;
							m_u16sLastRom = _s16File;
							return true;
						}
						return false;
					}
				}
			}
		}
		return false;
	}

	/**
	 * Call when changing the m_psbSystem pointer to hook everything (display client, input polling, etc.) back up to the new system.
	 * 
	 * \param _bMoveWindow If true, te window is resized.
	 */
	void CMainWindow::UpdatedConsolePointer( bool _bMoveWindow ) {
		if ( m_bnEmulator.GetSystem() ) {
			m_pdcClient = m_bnEmulator.GetDisplayClient();

			UpdateRatio();

			UpdateGpuPalette();

			if ( _bMoveWindow && !m_bMaximized ) {
				// Update the window (size only).
				LSW_RECT rFinal = FinalWindowRect();
				::MoveWindow( Wnd(), rFinal.left, rFinal.top, rFinal.Width(), rFinal.Height(), TRUE );
			}
		}
	}

	/**
	 * Updates the "Open Recent" menu.
	 **/
	void CMainWindow::UpdateOpenRecent() {
		HMENU hMenu = ::GetSubMenu( ::GetMenu( Wnd() ), 0 );
		HMENU hListMenu = ::GetSubMenu( hMenu, 1 );
		if ( hListMenu != NULL ) {
			if ( ::DestroyMenu( hListMenu ) ) {
				hListMenu = NULL;
			}
		}

		// Store a local copy so that the main list is able to change while we work (should never happen in practice but let's just code safely).
		std::vector<std::u16string> vList = m_bnEmulator.RecentFiles();
		::DeleteMenu( hMenu, 1, MF_BYPOSITION );
		if ( vList.size() ) {
			std::vector<CUtilities::LSN_FILE_PATHS> vPaths = CUtilities::DeconstructFilePaths( vList );
			std::vector<size_t> vIndices;
			while ( CUtilities::DuplicateFiles( vPaths, vIndices ) ) {
				for ( auto I = vIndices.size(); I--; ) {
					CUtilities::CopyLastFolderToFileName( vPaths[vIndices[I]].u16sPath, vPaths[vIndices[I]].u16sFile );
				}
			}

			std::vector<LSW_MENU_ITEM> vMenu;
			LSW_MENU_ITEM miItem = { FALSE, 0, FALSE, FALSE, TRUE };
			for ( size_t I = 0; I < vList.size(); ++I ) {
				miItem.dwId = DWORD( CMainWindowLayout::LSN_MWMI_SHOW_RECENT_BASE + I );
				miItem.lpwcText = reinterpret_cast<LPCWSTR>(vPaths[I].u16sFile.c_str());
				vMenu.push_back( miItem );
			}
			LSW_MENU_LAYOUT miMenus = {
				CMainWindowLayout::LSN_MWMI_OPENRECENT_MENU,
				0,
				0,
				vMenu.size(),
				vMenu.data()
			};
			std::vector<ACCEL> vHotkeys;
			HMENU hThis = lsw::CBase::LayoutManager()->CreateMenu( &miMenus, 1, vHotkeys );
			//if ( !::ModifyMenuW( hMenu, CMainWindowLayout::LSN_MWMI_OPENRECENT, MF_BYCOMMAND | MF_POPUP | MF_STRING,
			//	reinterpret_cast<UINT_PTR>(hThis), LSN_LSTR( LSN_OPEN_REC_ENT ) ) ) {
			if ( ::InsertMenuW( hMenu, 1, MF_BYPOSITION | MF_POPUP | MF_STRING,
				reinterpret_cast<UINT_PTR>(hThis), LSN_LSTR( LSN_OPEN_REC_ENT ) ) ) {
				::DestroyMenu( hThis );
				if ( vHotkeys.size() ) {
					CBase::GetAccelHandler().CreateAndRegister( Wnd(), vHotkeys.data(), int( vHotkeys.size() ) );
				}
			}
			return;
		}
		::InsertMenuW( hMenu, 1, MF_BYPOSITION | MF_GRAYED | MF_STRING,
			static_cast<UINT_PTR>(CMainWindowLayout::LSN_MWMI_OPENRECENT), LSN_LSTR( LSN_OPEN_REC_ENT ) );
	}

	/**
	 * Registers for raw input.
	 * 
	 * \return Returns true if registration for raw input succeeded.
	 */
	bool CMainWindow::RegisterRawInput() {
		RAWINPUTDEVICE ridDevices[1];
        
		ridDevices[0].usUsagePage = HID_USAGE_PAGE_GENERIC;
		ridDevices[0].usUsage = HID_USAGE_GENERIC_GAMEPAD;
		ridDevices[0].dwFlags = RIDEV_DEVNOTIFY;
		ridDevices[0].hwndTarget = Wnd();

		if ( CHelpers::RegisterRawInputDevices( ridDevices, 1 ) == FALSE ) {
			return false;
		}

		UINT uiTotal = 0;
		::GetRegisteredRawInputDevices( NULL, &uiTotal, sizeof( RAWINPUTDEVICE ) );
		std::vector<RAWINPUTDEVICE> vDevs;
		vDevs.resize( uiTotal );
		::GetRegisteredRawInputDevices( vDevs.data(), &uiTotal, sizeof( RAWINPUTDEVICE ) );
		return true;
	}

	/**
	 * Scans for USB controllers.
	 */
	void CMainWindow::ScanInputDevices() {
		DestroyControllers();
		std::vector<DIDEVICEINSTANCEW> vDevices = CDirectInput8::GatherDevices( DI8DEVCLASS_GAMECTRL );
		lsw::CCriticalSection::CEnterCrit ecCrit( m_csControllerCrit );
		for ( size_t I = 0; I < vDevices.size(); ++I ) {
			CDirectInput8Controller * pdi8cController = new CDirectInput8Controller();
			if ( !pdi8cController->CreateController( vDevices[I], m_hWnd /*::GetModuleHandleW( NULL )*/ /*NULL*/ ) ) {
				delete pdi8cController;
			}
			else {
				m_pdi8cControllers.push_back( pdi8cController );
				//uint32_t ui32Buttons = pdi8cController->TotalButtons();
				// Map buttons.
				/*auto & mMap = pdi8cController->ButtonMap();
				mMap.ui8ButtonMap[CUsbControllerBase::LSN_B_A] = 0;
				mMap.ui8RapidMap[CUsbControllerBase::LSN_B_A] = 1;
				
				mMap.ui8ButtonMap[CUsbControllerBase::LSN_B_B] = 2;
				mMap.ui8RapidMap[CUsbControllerBase::LSN_B_B] = 3;

				mMap.ui8ButtonMap[CUsbControllerBase::LSN_B_SELECT] = 6;
				mMap.ui8RapidMap[CUsbControllerBase::LSN_B_SELECT] = 8;

				mMap.ui8ButtonMap[CUsbControllerBase::LSN_B_START] = 7;
				mMap.ui8RapidMap[CUsbControllerBase::LSN_B_START] = 9;*/

				// Xbox 360 controller.
				/*mMap.ui8ButtonMap[CUsbControllerBase::LSN_B_A] = 1;
				mMap.ui8RapidMap[CUsbControllerBase::LSN_B_A] = 2;
				
				mMap.ui8ButtonMap[CUsbControllerBase::LSN_B_B] = 3;
				mMap.ui8RapidMap[CUsbControllerBase::LSN_B_B] = 4;

				mMap.ui8ButtonMap[CUsbControllerBase::LSN_B_SELECT] = 7;
				mMap.ui8RapidMap[CUsbControllerBase::LSN_B_SELECT] = 5;

				mMap.ui8ButtonMap[CUsbControllerBase::LSN_B_START] = 8;
				mMap.ui8RapidMap[CUsbControllerBase::LSN_B_START] = 6;*/

				//Start = 8, Select = 7, A = 1, B = 3, Turbo Start = 6, Turbo Select = 5, Turbo A = 2, Turbo B = 4.


				// My USB NES controller.
				/*if ( ui32Buttons == 10 ) {
					mMap.ui8ButtonMap[CUsbControllerBase::LSN_B_A] = 1;
					mMap.ui8RapidMap[CUsbControllerBase::LSN_B_A] = 127;

					mMap.ui8ButtonMap[CUsbControllerBase::LSN_B_B] = 2;
					mMap.ui8RapidMap[CUsbControllerBase::LSN_B_B] = 127;

					mMap.ui8ButtonMap[CUsbControllerBase::LSN_B_SELECT] = 8;
					mMap.ui8RapidMap[CUsbControllerBase::LSN_B_SELECT] = 127;

					mMap.ui8ButtonMap[CUsbControllerBase::LSN_B_START] = 9;
					mMap.ui8RapidMap[CUsbControllerBase::LSN_B_START] = 127;
				}*/
				
			}
		}
		m_bnEmulator.ApplyInputs( m_pdi8cControllers );
		return;
	}

	/**
	 * Destroys all controller inputs.
	 **/
	void CMainWindow::DestroyControllers() {
		lsw::CCriticalSection::CEnterCrit ecCrit( m_csControllerCrit );
		m_bnEmulator.DestroyControllers();
		for ( auto I = m_pdi8cControllers.size(); I--; ) {
			delete m_pdi8cControllers[I];
		}
		m_pdi8cControllers.clear();
	}

	/**
	 * Informs that a child was removed from a child control (IE this control's child had a child control removed from it).
	 *	Is also called on the control from which a child was removed for convenience.
	 * 
	 * \param _pwChild The child being removed.
	 **/
	void CMainWindow::ChildWasRemoved( const CWidget * _pwChild ) {
		if ( _pwChild == m_pwPatchWindow ) {
			m_pwPatchWindow = nullptr;
		}
		else if ( m_pwWavEditorWindow == _pwChild ) {
			m_pwWavEditorWindow = nullptr;
		}
	}

	/**
	 * The WM_DEVICECHANGE handler.
	 * 
	 * \param _wDbtEvent The event that has occurred.  One of the DBT_* values from the Dbt.h header file.
	 * \param _lParam A pointer to a structure that contains event-specific data. Its format depends on the value of the wParam parameter. For more information, refer to the documentation for each event.
	 * \return Returns an LSW_HANDLED code.
	 **/
	CWidget::LSW_HANDLED CMainWindow::DeviceChange( WORD _wDbtEvent, LPARAM _lParam ) {
		switch ( _wDbtEvent ) {
			case DBT_DEVNODES_CHANGED : {
				ScanInputDevices();
				for ( size_t I = 0; I < m_vChildren.size(); ++I ) {
					m_vChildren[I]->DeviceChange( _wDbtEvent, _lParam );
				}
				break;
			}
		}
		return LSW_H_CONTINUE;
	}

	/**
	 * Enter borderless mode.
	 **/
	void CMainWindow::EnterBorderless() {
		bool bMaxCopy = m_bMaximized;
		m_bMaximized = true;
		auto rRectCopy = m_rStatusBarRect;
		m_rStatusBarRect.Zero();
		if ( m_wpPlacement.EnterBorderless( Wnd(), m_woWindowOptions.bBorderlessHidesMenu ) ) {
			m_bnEmulator.Options().wpMainWindowPlacement = m_wpPlacement.wpPlacement;
			if ( m_psbCachedBar ) {
				m_psbCachedBar->SetVisible( FALSE );
			}
			
			m_rMaxRect = VirtualClientRect( this );
			// The size messages came while the window was changing; draw again at the final size.
			RefreshView();
		}
		else {
			m_bMaximized = bMaxCopy;
			m_rStatusBarRect = rRectCopy;
		}
	}

	/**
	 * Leave borderless mode.
	 **/
	void CMainWindow::LeaveBorderless() {
		bool bMaxCopy = m_bMaximized;
		m_bMaximized = false;
		auto rRectCopy = m_rStatusBarRect;
		if ( m_psbCachedBar ) { m_rStatusBarRect = m_psbCachedBar->WindowRect(); }
		if ( m_wpPlacement.LeaveBorderless( Wnd() ) ) {
			if ( m_psbCachedBar ) {
				m_psbCachedBar->SetVisible( TRUE );
			}
			m_rMaxRect = VirtualClientRect( this );
			// The size messages came while the window was changing; draw again at the final size.
			RefreshView();
		}
		else {
			m_bMaximized = bMaxCopy;
			m_rStatusBarRect = rRectCopy;
		}
	}

	/**
	 * Toggles borderless (full-screen) mode.  Used by both the borderless-exit key and the Full Screen menu item.
	 **/
	void CMainWindow::ToggleBorderless() {
		if ( m_bMaximized ) {
			if ( m_wpPlacement.bInBorderless ) {
				CSystemBase::LSN_TEMP_PAUSE tpPauseMe( (*m_bnEmulator.GetSystem()) );
				LeaveBorderless();
			}
		}
		else {
			if ( m_woWindowOptions.bGoBorderless && !m_wpPlacement.bIsSizing ) {
				CSystemBase::LSN_TEMP_PAUSE tpPauseMe( (*m_bnEmulator.GetSystem()) );
				EnterBorderless();
			}
		}
	}

	/**
	 * The emulator thread.
	 *
	 * \param _pmwWindow Pointer to this object.
	 */
	void CMainWindow::EmuThread( lsn::CMainWindow * _pmwWindow ) {
		if ( !_pmwWindow->m_bnEmulator.GetSystem() || !_pmwWindow->m_bnEmulator.GetSystem()->IsRomLoaded() ) {
			_pmwWindow->m_aiThreadState = LSN_TS_INACTIVE;
			return;
		}
		_pmwWindow->m_aiThreadState = LSN_TS_ACTIVE;

		lsn::CScopedNoSubnormals snsNoSubnormals;
		//::SetThreadAffinity( 1 );

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION				0x00000002
#endif	// #ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
		HANDLE hTimer = ::CreateWaitableTimerExW( NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS );
		constexpr auto LSN_SLICE = std::chrono::microseconds( 1000 );
		LARGE_INTEGER liDue;
		liDue.QuadPart = -LONGLONG( std::chrono::duration_cast<std::chrono::nanoseconds>( LSN_SLICE ).count() / 100 );	// Relative, in 100-nanosecond units.

		CCheatManager & cmCheats = _pmwWindow->m_bnEmulator.CheatManager();
		while ( _pmwWindow->m_aiThreadState != LSN_TS_STOP ) {
			std::chrono::steady_clock::time_point aStart;
			CSystemBase * psbSystem = _pmwWindow->m_bnEmulator.GetSystem();
			if LSN_UNLIKELY( psbSystem->IsPaused() ) {
				{
					CMhsXExports::LSN_DEBUG_LOCK dlLock;
					if LSN_UNLIKELY( cmCheats.SyncPending() ) {
						cmCheats.ProcessPendingSync();
					}
					psbSystem->PausedTick();
				}
				std::this_thread::sleep_for( std::chrono::milliseconds( 16 ) );
				continue;
			}
			{
				CMhsXExports::LSN_DEBUG_LOCK dlLock;
				// Cheat trampolines can only be changed between ticks on this thread.
				if LSN_UNLIKELY( cmCheats.SyncPending() ) {
					cmCheats.ProcessPendingSync();
				}
				_pmwWindow->m_bnEmulator.InputMovieTick();
				aStart = std::chrono::steady_clock::now();
				psbSystem->Tick();
			}
			if LSN_LIKELY( std::chrono::steady_clock::now() - aStart < LSN_SLICE ) {
				if LSN_LIKELY( hTimer ) {
					if LSN_LIKELY( ::SetWaitableTimer( hTimer, &liDue, 0, NULL, NULL, FALSE ) ) {
						::WaitForSingleObject( hTimer, INFINITE );
					}
				}
				else {
					// Without high-resolution timers (before Windows 10 1803), timeBeginPeriod( 1 ) keeps this near 1 millisecond.
					::Sleep( 1 );
				}
			}
		}
		if ( hTimer ) { ::CloseHandle( hTimer ); }
		_pmwWindow->m_aiThreadState = LSN_TS_INACTIVE;
	}

}	// namespace lsn

#endif	// #ifdef LSN_USE_WINDOWS
