#include "LSNLSpiroNes.h"
#include "Utilities/LSNScopedNoSubnormals.h"

#ifdef LSN_WINDOWS
#include "Input/LSNDirectInput8.h"
#include "Audio/LSNAudio.h"
#endif	// #ifdef LSN_WINDOWS

#ifdef LSN_USE_WINDOWS
#include "Windows/Layout/LSNLayoutManager.h"
#include "Windows/MainWindow/LSNMainWindow.h"
#include "Windows/MainWindow/LSNMainWindowLayout.h"
#endif	// #ifdef LSN_USE_WINDOWS

#ifdef LSN_DX9
#include "GPU/DirectX9/LSNDirectX9.h"
#endif	// #ifdef LSN_DX9
#ifdef LSN_DX12
#include "GPU/DirectX12/LSNDirectX12.h"
#endif	// #ifdef LSN_DX12
#ifdef LSN_VULKAN1
#include "GPU/Vulkan/LSNVulkan.h"
#endif	// #ifdef LSN_VULKAN1

#ifdef LSN_CPU_VERIFY
#include "File/LSNStdFile.h"
#endif	// #ifdef LSN_CPU_VERIFY

//#include "ColorSpace/LSNColorSpace.h"
//#include "Time/LSNTimer.h"

#pragma comment( lib, "winmm.lib" )


/**
 * The entry point when built as a console program (unused).
 *
 * \return Returns 0.
 */
int main() {
	return 0;
}

#ifdef LSN_USE_WINDOWS
#if !defined( LSN_CPU_VERIFY )
/**
 * Gives a keyboard message for a modeless window (such as the WAV Editor or the Patch window) to ::IsDialogMessageW(), so that Tab and
 *	Shift+Tab move between its controls, arrow keys move within groups, and Alt+mnemonics work.  Enter and Escape are not routed, so that
 *	they keep going to the window as before (those windows use control IDs that would otherwise collide with IDOK and IDCANCEL).  Modal
 *	dialogs run their own message loops and already get this behavior.
 *
 * \param _mMsg The message to route.
 * \param _hMainWnd The main window, whose keyboard input is never routed (the emulator uses it for game input).
 * \return Returns true if the message was handled and must not be translated or dispatched again.
 */
static bool RouteToModelessWindow( MSG &_mMsg, HWND _hMainWnd ) {
	switch ( _mMsg.message ) {
		case WM_KEYDOWN : {}
		case WM_KEYUP : {}
		case WM_CHAR : {}
		case WM_SYSKEYDOWN : {}
		case WM_SYSCHAR : { break; }
		default : { return false; }
	}
	if ( !_mMsg.hwnd ) { return false; }
	if ( _mMsg.wParam == VK_RETURN || _mMsg.wParam == VK_ESCAPE ) { return false; }
	HWND hRoot = ::GetAncestor( _mMsg.hwnd, GA_ROOT );
	if ( !hRoot || hRoot == _hMainWnd ) { return false; }
	if ( !(::GetWindowLongPtrW( hRoot, GWL_EXSTYLE ) & WS_EX_CONTROLPARENT) ) { return false; }
	return ::IsDialogMessageW( hRoot, &_mMsg ) != FALSE;
}

/**
 * The Windows entry point:  creates the main window and runs the message loop.
 *
 * \param _hInstance The instance of the program.
 * \return Returns the exit code.
 */
int WINAPI wWinMain( _In_ HINSTANCE _hInstance, _In_opt_ HINSTANCE /*_hPrevInstance*/, _In_ LPWSTR /*_lpCmdLine*/, _In_ int /*_nCmdShow*/ ) {
	lsw::CBase::Initialize( _hInstance, new lsn::CLayoutManager(),
		L"LSNDOCK",
		L"LSNSPLITTER",
		L"LSNMULTISPLITTER",
		L"LSNTREEVIEW",
		L"LSNTREELISTVIEW",
		L"LSNCHILDWINDOW" );
	lsn::CDatabase::Init();
	lsn::CDirectInput8::CreateDirectInput8();
	lsn::CAudio::InitializeAudio();

	std::atomic_bool abIsAlive = false;
	lsn::CMainWindow * pwMainWindow = static_cast<lsn::CMainWindow *>(lsn::CMainWindowLayout::CreateMainWindow( &abIsAlive ));

	//auto mMat =
	//lsn::CColorSpace::ComputeRgbToXyzMatrix( 0.630f, 0.340f,
	//	0.310f, 0.595f,
	//	0.155f, 0.070f,
	//	0.3127f, 0.3290f );

	//auto a1953 = lsn::CColorSpace::ComputeRgbToXyzMatrix( lsn::CColorSpace::m_fSmpte );
	//auto aSrgb = lsn::CColorSpace::ComputeXyzToRgbMatrix( lsn::CColorSpace::m_fsRgb );
	//auto aTmpA_Mat = aSrgb * a1953;
	//auto aTmpB_Mat = lsn::CMatrix4x4<4>::MultiplyMatrix( a1953, aSrgb );

	//lsn::CVector4<0> vColor0( 0.5f, 0.5f, 0.5f, 1.0f );
	//lsn::CVector4<4> vColor1( 0.5f, 0.5f, 0.5f, 1.0f );

	//auto vColor0_Mul = aTmpA_Mat * vColor0;
	//auto vColor1_Mul = aSrgb * (a1953 * vColor1);

	//lsn::CVector4<0> vGamma = vColor0_Mul.XyzFunc( lsn::CUtilities::LinearTosRGB );

	//lsn::CVector4<0> vArray[4] = {
	//	vColor0,
	//	vColor1,
	//	vColor0,
	//	vColor1,
	//};
	//LSN_ALIGN( 64 )
	//float fOut[16];

	//constexpr size_t sTotal = 256 * 8 * 240 * 4;
	//std::vector<lsn::CVector4<0>> vArrayOut( sTotal );
	//std::vector<lsn::CVector4<0>> vArrayIn( sTotal );
	//lsn::CMatrix4x4<4>::MultiplyVec4_2_XYZ( aTmpA_Mat, vArray, vArrayOut.data() );

	//for ( size_t I = 0; I < sTotal; ++I ) {
	//	vArrayIn[I] = vArray[I&3];
	//}
	//
	//lsn::CTimer tTime;
	//auto aAddr = vArrayOut.data();
 //   
	//float fSum = 0.0f;
	//tTime.Start();
	//for ( size_t I = 0; I < sTotal; ++I ) {
	//	(*reinterpret_cast<lsn::CVector4<0> *>(aAddr++)) = lsn::CMatrix4x4<0>::MultiplyVec4_XYZ( aTmpA_Mat, vArrayIn[I] );
	//}
	//::OutputDebugStringA( (std::string( "lsn::CMatrix4x4<0>::MultiplyVec4_XYZ " ) + std::to_string( tTime.ElapsedSeconds() ) + "s. " + std::to_string( fSum ) + "\r\n").c_str() );

	//fSum = 0.0f;
	//aAddr = vArrayOut.data();
	//tTime.Reset();
	//tTime.Start();
	//for ( size_t I = 0; I < sTotal; ++I ) {
	//	(*reinterpret_cast<lsn::CVector4<4> *>(aAddr++)) = lsn::CMatrix4x4<4>::MultiplyVec4_XYZ( aTmpA_Mat, vArrayIn[I] );
	//}
	//::OutputDebugStringA( (std::string( "lsn::CMatrix4x4<4>::MultiplyVec4_XYZ " ) + std::to_string( tTime.ElapsedSeconds() ) + "s. " + std::to_string( fSum ) + "\r\n").c_str() );




	//aAddr = vArrayOut.data();
	//for ( size_t I = 0; I < sTotal; I += 2, aAddr += 2 ) {
	//	lsn::CMatrix4x4<0>::MultiplyVec4_2( aTmpA_Mat, &vArrayIn[I], aAddr );
	//}
	//fSum = 0.0f;
	//aAddr = vArrayOut.data();
	//tTime.Reset();
	//tTime.Start();
	//for ( size_t I = 0; I < sTotal; I += 2, aAddr += 2 ) {
	//	lsn::CMatrix4x4<4>::MultiplyVec4_2( aTmpA_Mat, &vArrayIn[I], aAddr );
	//	fSum++;
	//	//fSum += vArrayOut[0].X() + vArrayOut[1].X();
	//	/*if ( (I & 3) == 0 ) {
	//		LSN_PREFETCH_LINE( aAddr + 4 );
	//	}*/
	//}
	//::OutputDebugStringA( (std::string( "lsn::CMatrix4x4<4>::MultiplyVec4_2 " ) + std::to_string( tTime.ElapsedSeconds() ) + "s. " + std::to_string( fSum ) + "\r\n").c_str() );

	//fSum = 0.0f;
	//aAddr = vArrayOut.data();
	//tTime.Reset();
	//tTime.Start();
	//for ( size_t I = 0; I < sTotal; I += 2, aAddr += 2 ) {
	//	lsn::CMatrix4x4<4>::MultiplyVec4_2_XYZ( aTmpB_Mat, &vArrayIn[I], aAddr );
	//	fSum++;
	//	//fSum += vArrayOut[0].X();// + vArrayOut[1].X();
	//}
	//::OutputDebugStringA( (std::string( "lsn::CMatrix4x4<4>::MultiplyVec4_2_XYZ " ) + std::to_string( tTime.ElapsedSeconds() ) + "s. " + std::to_string( fSum ) + "\r\n").c_str() );

	//fSum = 0.0f;
	//aAddr = vArrayOut.data();
	//tTime.Reset();
	//tTime.Start();
	//for ( size_t I = 0; I < sTotal; I += 4, aAddr += 4 ) {
	//	lsn::CMatrix4x4<4>::MultiplyVec4_4( aTmpB_Mat, &vArrayIn[I], aAddr );
	//	fSum++;
	//	//fSum += vArrayOut[0].X();// + vArrayOut[1].X();
	//}
	//::OutputDebugStringA( (std::string( "lsn::CMatrix4x4<4>::MultiplyVec4_4 " ) + std::to_string( tTime.ElapsedSeconds() ) + "s. " + std::to_string( fSum ) + "\r\n").c_str() );

	//fSum = 0.0f;
	//aAddr = vArrayOut.data();
	//tTime.Reset();
	//tTime.Start();
	//for ( size_t I = 0; I < sTotal; I += 4, aAddr += 4 ) {
	//	lsn::CMatrix4x4<4>::MultiplyVec4_4_XYZ( aTmpB_Mat, &vArrayIn[I], aAddr );
	//	fSum++;
	//	//fSum += vArrayOut[0].X();// + vArrayOut[1].X();
	//}
	//::OutputDebugStringA( (std::string( "lsn::CMatrix4x4<4>::MultiplyVec4_4_XYZ " ) + std::to_string( tTime.ElapsedSeconds() ) + "s. " + std::to_string( fSum ) + "\r\n").c_str() );

	// Controls seconds_since_start(), milliseconds_since_start(), etc., Expression Evaluator.
	// We move it up as close to the start of the loop as possible so that these values most closely mark the actual time that meaningful execution
	//	takes place (clock() returns the time since the EXE actually started (before main() is even called), so we don't need more tickers from that
	//	time).
	// In a way, this allows (clock() - milliseconds_since_start()) to print the time it takes to initialize.

	bool bTimePeriod = ::timeBeginPeriod( 1 );
	ee::CExpEval::InitializeExpressionEvaluatorLibrary();
	MSG mMsg = {};
	::PeekMessageW( &mMsg, NULL, 0U, 0U, PM_NOREMOVE );
	{
		lsn::CScopedNoSubnormals snsNoSubnormals;
		while ( mMsg.message != WM_QUIT ) {
			// Use ::PeekMessage() so we can use idle time to render the scene.
			while ( (::PeekMessageW( &mMsg, NULL, 0U, 0U, PM_REMOVE ) != 0) ) {
				// Translate and dispatch the message.
				if ( !abIsAlive ) { break; }
				if ( RouteToModelessWindow( mMsg, pwMainWindow->Wnd() ) ) { continue; }
				if ( ::TranslateAcceleratorW( pwMainWindow->Wnd(), NULL, &mMsg ) == 0 ) {
					::TranslateMessage( &mMsg );
					::DispatchMessageW( &mMsg );
				}
			}
			if ( !abIsAlive ) { break; }
			if ( mMsg.message != WM_QUIT ) {
				pwMainWindow->Tick();
				::MsgWaitForMultipleObjectsEx( 0, NULL, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE );
			}
		}
	}

#ifdef LSN_DX9
	lsn::CDirectX9::ShutDown();
#endif	// #ifdef LSN_DX9
#ifdef LSN_DX12
	lsn::CDirectX12::ShutDown();
#endif	// #ifdef LSN_DX12
#ifdef LSN_VULKAN1
	lsn::CVulkan::ShutDown();
#endif	// #ifdef LSN_VULKAN1

	lsn::CAudio::ShutdownAudio( true );
	lsw::CBase::ShutDown();
	lsn::CDatabase::Reset();
	lsn::CDirectInput8::Release();

	if ( bTimePeriod ) {
		::timeEndPeriod( 1 );
	}
	return static_cast<int>(mMsg.wParam);
}
#else	// #if !defined( LSN_CPU_VERIFY )
#include "LSONJson.h"
/**
 * The Windows entry point:  creates the main window and runs the message loop.
 *
 * \param _hInstance The instance of the program.
 * \return Returns the exit code.
 */
int WINAPI wWinMain( _In_ HINSTANCE /*_hInstance*/, _In_opt_ HINSTANCE /*_hPrevInstance*/, _In_ LPWSTR /*_lpCmdLine*/, _In_ int /*_nCmdShow*/ ) {
	std::unique_ptr<lsn::CCpuBus> pbBus = std::make_unique<lsn::CCpuBus>();
	pbBus->ApplyMap();
	std::unique_ptr<lsn::CCpu6502> pcCpu = std::make_unique<lsn::CCpu6502>( pbBus.get(), nullptr );

	std::wstring wsBuffer;
	const DWORD dwSize = 0xFFFF;
	wsBuffer.resize( dwSize + 1 ); 
	::GetModuleFileNameW( NULL, wsBuffer.data(), dwSize );
	PWSTR pwsEnd = std::wcsrchr( wsBuffer.data(), L'\\' ) + 1;
	std::wstring wsRoot = wsBuffer.substr( 0, pwsEnd - wsBuffer.data() );
	{
		for ( uint32_t I = 0x00; I < 0x100; ++I ) {
			std::wstring wsFile;
			lson::CJson jSon;
			std::vector<uint8_t> vBytes;
			lsn::CStdFile sfFile;
			wchar_t wcFile[64];
			std::swprintf( wcFile, L"..\\..\\Research\\nes6502\\v1\\%.2X.json", I );
			if ( sfFile.Open( reinterpret_cast<const char16_t *>((wsRoot + wcFile).c_str()) ) ) {
				sfFile.LoadToMemory( vBytes );
				vBytes.push_back( 0 );
				vBytes.push_back( 0 );

				if ( !jSon.SetJson( reinterpret_cast<char *>(vBytes.data()) ) ) {
					lsn::DebugA( "JSON FAIL\r\n" );
				}
				else {
					pcCpu->ResetToKnown();
					pbBus->ApplyMap();

					int32_t i32MinSize = INT32_MAX, i32MaxSize = 0;

					const lson::CJsonContainer::LSON_JSON_VALUE & jvRoot = jSon.GetContainer()->GetValue( jSon.GetContainer()->GetRoot() );
					for ( size_t J = 0; J < jvRoot.vArray.size(); ++J ) {
						if ( J >= 9000 && i32MinSize != lsn::CCpu6502::InstrTable()[I].ui8TotalCycles && lsn::CCpu6502::InstrTable()[I].iInstruction != lsn::CCpu6502::LSN_I_JAM ) {
							lsn::DebugLine( std::format( "\r\n\r\n\r\n*** CHECK CYCLE COUNT {} -> {} ***\r\n\r\n\r\n\r\n\r\n", lsn::CCpu6502::InstrTable()[I].ui8TotalCycles,
								i32MinSize ) );
						}

#ifdef LSN_CYCLES_DOC
						if ( i32MinSize == i32MaxSize ) {
							lsn::DebugLine( std::format( "{} ({:02X})\tCycles: {}\tSize: {}\r\n"
							"\t{}\r\nCycle\tR/W\tDesc.", lsn::CCpu6502::m_smdInstMetaData[lsn::CCpu6502::InstrTable()[I].iInstruction].pcName, I,
								i32MinSize,
								lsn::CCpu6502::InstrTable()[I].ui8Size,
								lsn::CCpu6502::InstrTable()[I].pcTypeString ) );
						}
						else {
							
							lsn::DebugLine( std::format( "{} ({:02X})\tCycles: {}-{}\tSize: {}\r\n"
							"\t{}\r\nCycle\tR/W\tDesc.", lsn::CCpu6502::m_smdInstMetaData[lsn::CCpu6502::InstrTable()[I].iInstruction].pcName, I,
								i32MinSize, i32MaxSize,
								lsn::CCpu6502::InstrTable()[I].ui8Size,
								lsn::CCpu6502::InstrTable()[I].pcTypeString ) );
						}
#endif	// #ifdef LSN_CYCLES_DOC

						const lson::CJsonContainer::LSON_JSON_VALUE & jvThis = jSon.GetContainer()->GetValue( jvRoot.vArray[J] );
						int32_t i32Cycles = pcCpu->RunJsonTest( jSon, jvThis );
						if ( i32Cycles > 0 ) {
							i32MinSize = std::min( i32MinSize, i32Cycles );
							i32MaxSize = std::max( i32MaxSize, i32Cycles );
						}
					}

#ifdef LSN_CYCLES_DOC
					lsn::DebugLine( std::format( "Min: {}\tMax: {}", i32MinSize, i32MaxSize ).c_str() );
#endif	// #ifdef LSN_CYCLES_DOC

					lsn::DebugA( "JSON NOT FAIL\r\n" );
					::OutputDebugStringW( wcFile );
					lsn::DebugA( "\r\n" );
				}
			}
		}
	}
	return 0;
}
#endif	// #if !defined( LSN_CPU_VERIFY )
#else
/**
 * The console entry point of test builds.
 *
 * \return Returns 0.
 */
int wmain( int /*_iArgC*/, wchar_t * /*_pwcArgv*/[] ) {
#define LSN_PATH				u"J:\\My Projects\\L. Spiro NES\\Tests\\nestest.nes"
	std::unique_ptr<lsn::CNtscSystem> pnsSystem = std::make_unique<lsn::CNtscSystem>();
	std::vector<uint8_t> vExtracted;
	std::u16string s16Path;
	{
		lsn::CZipFile fbFile;
		fbFile.Open( LSN_PATH );
		/*std::vector<uint8_t> vData;
		fbFile.LoadToMemory( vData );*/
		std::vector<std::u16string> vFiles;
		fbFile.GatherArchiveFiles( vFiles );
		if ( vFiles.size() ) {
			for ( auto I = vFiles.size(); I--; ) {
				std::u16string s16Ext = lsn::CUtilities::GetFileExtension( vFiles[I] );
				if ( ::_wcsicmp( reinterpret_cast<const wchar_t *>(s16Ext.c_str()), L"NES" ) == 0 ) {
					s16Path = lsn::CUtilities::GetFileName( vFiles[I] );
					fbFile.ExtractToMemory( vFiles[I], vExtracted );
					break;
				}
			}
		}
		else {
			s16Path = LSN_PATH;
			fbFile.LoadToMemory( vExtracted );
		}
	}
#undef LSN_PATH

	lsn::CClock cClock;
	pnsSystem->LoadRom( vExtracted, s16Path );
	pnsSystem->ResetState( false );
	uint64_t ui64TickCount = 0;
#define LSN_TIME								(1ULL * 10)
	while ( pnsSystem->GetAccumulatedRealTime() / pnsSystem->GetClockResolution() < LSN_TIME ) {
		pnsSystem->Tick();
		++ui64TickCount;
	}
	uint64_t ui64Time = cClock.GetRealTick() - cClock.GetStartTick();
	// If there are more Tick()'s than cycles then we definitely didn't go slower than the real system, so we can shave off excess time.

	double dTime = (ui64TickCount >= pnsSystem->GetMasterCounter()) ?
		double( LSN_TIME ) :
		ui64Time / double( cClock.GetResolution() );
	char szBuffer[256];
	::sprintf_s( szBuffer, "Ticks: %llu. Time: %.8f.\r\n"
		"Master Cycles: %llu (%.8f per second; ideal: %.8f).\r\n"
		"%.8f cycles per Tick().\r\n"
		"%.8f FPS.\r\n",
		ui64TickCount, dTime,
		pnsSystem->GetMasterCounter(), pnsSystem->GetMasterCounter() / dTime, double( pnsSystem->MasterHz() ) / pnsSystem->MasterDiv(),
		pnsSystem->GetMasterCounter() / double( ui64TickCount ),
		pnsSystem->GetPpu().FrameCount() / dTime
		);
	::OutputDebugStringA( szBuffer );
	return 0;
}
#endif	// #ifdef LSN_USE_WINDOWS
