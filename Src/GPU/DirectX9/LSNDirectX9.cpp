/**
 * Copyright L. Spiro 2024
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The root of DirectX 9 functionality.
 */


#ifdef LSN_DX9

#include "LSNDirectX9.h"
#include "Helpers/LSWHelpers.h"

#include <wrl/client.h>
#include <cstring>

namespace lsn {

	// == Members.
	BOOL CDirectX9::m_bSupported = 3;																/**< Is Direct3D 9 supported? */
	std::vector<CDirectX9::LSN_ADAPTOR_INFO> CDirectX9::m_vDisplayDevices;							/**< The array of display devices. */

	// == Functions.
	/**
	 * Cleans up any resources used by Direct3D 9.
	 **/
	void CDirectX9::ShutDown() {
		m_vDisplayDevices.clear();
		m_vDisplayDevices = std::vector<LSN_ADAPTOR_INFO>();
		m_bSupported = 3;
	}

	/**
	 * Enumerates display devices via Direct3D 9.
	 * 
	 * \param _pd3d9Dx9 The Direct3D 9 device pointer.
	 * \param _vDevices Display devices are added to _vDevices.
	 * \return Returns true if no allocations issues were encountered while adding display devices to _vDevices.
	 **/
	bool CDirectX9::EnumerateDisplayDevices( IDirect3D9 * _pd3d9Dx9, std::vector<CDirectX9::LSN_ADAPTOR_INFO> &_vDevices ) {
		if ( nullptr == _pd3d9Dx9 ) { return false; }
		// Get the number of adapters.
		UINT uiAdaptorCnt = _pd3d9Dx9->GetAdapterCount();

		// Enumerate through all display adapters.
		for ( UINT I = 0; I < uiAdaptorCnt; ++I ) {
			LSN_ADAPTOR_INFO aiAdapterInfo;
			aiAdapterInfo.uiAdapter = I;
        
			// Get the adapter identifier.
			if ( FAILED( _pd3d9Dx9->GetAdapterIdentifier( I, 0, &aiAdapterInfo.aiIdentifier ) ) ) { continue; }

			// Get the device capabilities.
			if ( FAILED( _pd3d9Dx9->GetDeviceCaps( I, D3DDEVTYPE_HAL, &aiAdapterInfo.cCaps ) ) ) { continue; }

			try {
				_vDevices.push_back( aiAdapterInfo );
			}
			catch ( ... ) { return false; }
		}
		return true;
	}

	/**
	 * Checks for Direct3D 9 support.
	 * 
	 * \return Returns true if Direct3D 9 is supported.
	 **/
	bool CDirectX9::IsSupported() {
		lsw::LSW_HMODULE hLib( "d3d9.dll" );
		if ( !hLib.Valid() ) { return false; }

		
		PFN_Direct3DCreate9 pfDirect3DCreate9 = reinterpret_cast<PFN_Direct3DCreate9>(::GetProcAddress( hLib.hHandle, "Direct3DCreate9" ));
		if ( pfDirect3DCreate9 == nullptr ) { return false; }


		// Create the Direct3D9 object.
		Microsoft::WRL::ComPtr<IDirect3D9> pdD3d;
		pdD3d.Attach( pfDirect3DCreate9( D3D_SDK_VERSION ) );
		if ( pdD3d == nullptr ) { return false; }

		GatherDevices( pdD3d.Get() );
		return m_vDisplayDevices.size() != 0;
	}

	/**
	 * Populates m_vDisplayDevices.
	 * 
	 * \param _pd3d9Dx9 The Direct3D 9 device pointer.
	 **/
	void CDirectX9::GatherDevices( IDirect3D9 * _pd3d9Dx9 ) {
		if ( !m_vDisplayDevices.size() ) {
			EnumerateDisplayDevices( _pd3d9Dx9, m_vDisplayDevices );
		}
	}

	/**
	 * Compiles HLSL with the newest D3DX9 or D3DCompiler library available.
	 *
	 * \param _pcszSource The source code.
	 * \param _pcszEntry The name of the entry point.
	 * \param _pcszProfile The shader profile (for example ps_3_0).
	 * \param _vOutByteCode Receives the byte code.
	 * \param _piInclude The handler for #include, or nullptr.
	 * \return Returns true if the shader was compiled.
	 */
	bool CDirectX9::CompileHlsl( const char * _pcszSource, const char * _pcszEntry, const char * _pcszProfile, std::vector<DWORD> &_vOutByteCode, ID3DXInclude * _piInclude ) {
		typedef HRESULT (WINAPI * PFN_D3DXCOMPILESHADER)( LPCSTR, UINT, CONST D3DXMACRO *, LPD3DXINCLUDE, LPCSTR, LPCSTR, DWORD, LPD3DXBUFFER *, LPD3DXBUFFER *, LPD3DXCONSTANTTABLE * );
		typedef HRESULT (WINAPI * PFN_D3DCOMPILE)( LPCVOID, SIZE_T, LPCSTR, CONST D3DXMACRO *, LPD3DXINCLUDE, LPCSTR, LPCSTR, UINT, UINT, LPD3DXBUFFER *, LPD3DXBUFFER * );
		static const wchar_t * pwcD3dx[] = {
			L"d3dx9_43.dll", L"d3dx9_42.dll", L"d3dx9_41.dll", L"d3dx9_40.dll",
			L"d3dx9_39.dll", L"d3dx9_38.dll", L"d3dx9_37.dll", L"d3dx9_36.dll",
			L"d3dx9_35.dll", L"d3dx9_34.dll", L"d3dx9_33.dll", L"d3dx9_32.dll", L"d3dx9_31.dll",
		};
		static const wchar_t * pwcCompiler[] = {
			L"d3dcompiler_47.dll", L"d3dcompiler_46.dll", L"d3dcompiler_43.dll",
		};
		const UINT uiLen = static_cast<UINT>(std::strlen( _pcszSource ));
		auto aTake = [&]( ID3DXBuffer * _pbCode, ID3DXBuffer * _pbErrs ) {
			if ( _pbErrs ) { _pbErrs->Release(); }
			if ( !_pbCode ) { return false; }
			const size_t stBytes = _pbCode->GetBufferSize();
			_vOutByteCode.resize( stBytes / sizeof( DWORD ) );
			std::memcpy( _vOutByteCode.data(), _pbCode->GetBufferPointer(), _vOutByteCode.size() * sizeof( DWORD ) );
			_pbCode->Release();
			return _vOutByteCode.size() != 0;
		};

		for ( size_t I = 0; I < std::size( pwcD3dx ); ++I ) {
			lsw::LSW_HMODULE hModule( pwcD3dx[I] );
			if ( !hModule.Valid() ) { continue; }
			PFN_D3DXCOMPILESHADER pfnCompile = reinterpret_cast<PFN_D3DXCOMPILESHADER>(::GetProcAddress( hModule.hHandle, "D3DXCompileShader" ));
			if ( !pfnCompile ) { continue; }
			ID3DXBuffer * pbCode = nullptr;
			ID3DXBuffer * pbErrs = nullptr;
			const HRESULT hRes = pfnCompile( _pcszSource, uiLen, nullptr, _piInclude, _pcszEntry, _pcszProfile, 0, &pbCode, &pbErrs, nullptr );
			if ( SUCCEEDED( hRes ) ) { return aTake( pbCode, pbErrs ); }
			if ( pbCode ) { pbCode->Release(); }
			if ( pbErrs ) { pbErrs->Release(); }
			break;
		}

		for ( size_t I = 0; I < std::size( pwcCompiler ); ++I ) {
			lsw::LSW_HMODULE hModule( pwcCompiler[I] );
			if ( !hModule.Valid() ) { continue; }
			PFN_D3DCOMPILE pfnCompile = reinterpret_cast<PFN_D3DCOMPILE>(::GetProcAddress( hModule.hHandle, "D3DCompile" ));
			if ( !pfnCompile ) { continue; }
			ID3DXBuffer * pbCode = nullptr;
			ID3DXBuffer * pbErrs = nullptr;
			const HRESULT hRes = pfnCompile( _pcszSource, uiLen, nullptr, nullptr, _piInclude, _pcszEntry, _pcszProfile, 0, 0, &pbCode, &pbErrs );
			if ( SUCCEEDED( hRes ) ) { return aTake( pbCode, pbErrs ); }
			if ( pbCode ) { pbCode->Release(); }
			if ( pbErrs ) { pbErrs->Release(); }
			return false;
		}
		return false;
	}

}	// namespace lsn

#endif	// #ifdef LSN_DX9
