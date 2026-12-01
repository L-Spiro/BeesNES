#include "LSNPortableInputModels.h"
#include "../Input/LSNKeyboardState.h"
#include "../Utilities/LSNUtilities.h"
#include "LSNPortableStrings.h"

#include <cstring>
#include <format>

namespace lsn {

	std::string PortableUtf8( const std::u16string &_u16Text ) {
		try {
			std::u8string u8Tmp = CUtilities::Utf16ToUtf8( _u16Text.c_str() );
			return std::string( u8Tmp.begin(), u8Tmp.end() );
		}
		catch ( ... ) { return std::string(); }
	}

	std::u16string PortableU16( const std::string &_sText ) {
		try {
			return CUtilities::Utf8ToUtf16( reinterpret_cast<const char8_t *>(_sText.c_str()) );
		}
		catch ( ... ) { return std::u16string(); }
	}

	void CInputPageModel::Init( LSN_INPUT_OPTIONS * _pioOptions ) {
		m_pioTarget = _pioOptions;
		if ( m_pioTarget ) { m_ioTmp = (*m_pioTarget); }
		Normalize();
	}

	void CInputPageModel::Save() {
		if ( m_pioTarget ) {
			const bool bUseGlobal = m_pioTarget->bUseGlobal;
			(*m_pioTarget) = m_ioTmp;
			m_pioTarget->bUseGlobal = bUseGlobal;
		}
	}

	std::vector<LSN_UI_CHOICE> CInputPageModel::ConsoleChoices() const {
		return { { CPortableStrings::m_pcNes, LSN_CT_NES }, { CPortableStrings::m_pcFamicom, LSN_CT_FAMICOM } };
	}

	std::vector<LSN_UI_CHOICE> CInputPageModel::PlayerChoices( size_t _sPlayer ) const {
		if ( IsFamicom() && _sPlayer < 2 ) {
			return { { CPortableStrings::m_pcStandardController, LSN_CT_STANDARD } };
		}
		return { { CPortableStrings::m_pcNone, LSN_CT_NONE }, { CPortableStrings::m_pcStandardController, LSN_CT_STANDARD } };
	}

	std::vector<LSN_UI_CHOICE> CInputPageModel::ExpansionChoices() const {
		std::vector<LSN_UI_CHOICE> vRet;
		for ( const auto & ciThis : CPortableStrings::m_ciExpansions ) {
			vRet.push_back( { ciThis.pcText, int64_t( ciThis.ui32Value ) } );
		}
		return vRet;
	}

	bool CInputPageModel::ShowPlayers34() const {
		return (!IsFamicom() && m_ioTmp.bUseFourScore) || (IsFamicom() && m_ioTmp.ui8Expansion == LSN_CT_FOUR_PLAYER_ADAPTER);
	}

	void CInputPageModel::SetConsole( uint8_t _ui8Type ) {
		m_ioTmp.ui8ConsoleType = _ui8Type;
		Normalize();
	}

	void CInputPageModel::SetPlayer( size_t _sPlayer, uint8_t _ui8Type ) {
		m_ioTmp.ui8Player[_sPlayer&3] = _ui8Type;
		Normalize();
	}

	void CInputPageModel::SetExpansion( uint8_t _ui8Type ) {
		m_ioTmp.ui8Expansion = _ui8Type;
		Normalize();
	}

	void CInputPageModel::SetFourScore( bool _bUse ) {
		m_ioTmp.bUseFourScore = _bUse;
		Normalize();
	}

	void CInputPageModel::Normalize() {
		if ( m_ioTmp.ui8ConsoleType >= LSN_CT_TOTAL ) { m_ioTmp.ui8ConsoleType = LSN_CT_NES; }
		for ( size_t I = 0; I < std::size( m_ioTmp.ui8Player ); ++I ) {
			auto vChoices = PlayerChoices( I );
			if ( IndexOf( vChoices, m_ioTmp.ui8Player[I] ) < 0 ) { m_ioTmp.ui8Player[I] = uint8_t( vChoices[0].i64Value ); }
		}
		if ( IndexOf( ExpansionChoices(), m_ioTmp.ui8Expansion ) < 0 ) { m_ioTmp.ui8Expansion = LSN_CT_NONE; }
	}

	int CInputPageModel::IndexOf( const std::vector<LSN_UI_CHOICE> &_vChoices, int64_t _i64Value ) {
		for ( size_t I = 0; I < _vChoices.size(); ++I ) {
			if ( _vChoices[I].i64Value == _i64Value ) { return int( I ); }
		}
		return -1;
	}

	std::function<std::string ( uint32_t )> CStdControllerModel::m_fKeyName;
	LSN_INPUT_EVENT CStdControllerModel::m_ieNormalPresets[LSN_P_TOTAL][IPeripheralBase::LSN_B_TOTAL] = {};
	LSN_INPUT_EVENT CStdControllerModel::m_ieTurboPresets[LSN_P_TOTAL][IPeripheralBase::LSN_B_TOTAL] = {};

	void CStdControllerModel::Init( LSN_INPUT_OPTIONS * _pioOptions, size_t _sPlayer, size_t _sConfig, std::function<std::vector<CUsbControllerBase *> ()> _fControllers ) {
		CreatePresets();
		m_fControllers = _fControllers;
		std::memset( m_ieMain, 0, sizeof( m_ieMain ) );
		std::memset( m_ieTurbo, 0, sizeof( m_ieTurbo ) );
		if ( _pioOptions ) {
			for ( size_t I = 0; I < std::size( m_ieMain ); ++I ) {
				m_ieMain[I] = _pioOptions->ieButtonMap[_sPlayer&3][_sConfig&7][I];
				m_ieTurbo[I] = _pioOptions->ieTurboButtonMap[_sPlayer&3][_sConfig&7][I];
				try {
					m_u16TurboPatterns[I] = _pioOptions->TurboPattern( _sPlayer, _sConfig, I );
				}
				catch ( ... ) {}
			}
		}
		m_sPlayer = _sPlayer & 3;
		m_sConfig = _sConfig & 7;
	}

	void CStdControllerModel::Save( LSN_INPUT_OPTIONS &_ioOptions ) const {
		for ( size_t I = 0; I < std::size( m_ieMain ); ++I ) {
			_ioOptions.ieButtonMap[m_sPlayer][m_sConfig][I] = m_ieMain[I];
			_ioOptions.ieTurboButtonMap[m_sPlayer][m_sConfig][I] = m_ieTurbo[I];
			_ioOptions.SetTurboPattern( m_sPlayer, m_sConfig, I, m_u16TurboPatterns[I] );
		}
	}

	std::string CStdControllerModel::ButtonText( size_t _sIdx ) const {
		if ( m_bListening && _sIdx == m_sListeningIdx ) { return CPortableStrings::m_pcListening; }
		return EventText( Event( _sIdx ) );
	}

	void CStdControllerModel::ButtonClicked( size_t _sIdx ) {
		if ( m_bListening ) { Cancel(); }
		BeginListening( _sIdx & 15 );
		m_bManualListen = true;
		m_bAutoSet = false;
	}

	void CStdControllerModel::KeyPressed( uint32_t _ui32NativeKey ) {
		if ( !m_bListening ) { return; }
		const uint16_t ui16Key = CKeyboardState::FromNative( _ui32NativeKey );
		if ( !ui16Key ) { return; }
		StopControllers();
		LSN_INPUT_EVENT & ieThis = Event( m_sListeningIdx );
		std::memset( &ieThis, 0, sizeof( ieThis ) );
		ieThis.dtType = LSN_INPUT_EVENT::LSN_DT_KEYBOARD;
		ieThis.u.kb.kcKey = ui16Key;
		m_bListening = false;
		NextAutoSet();
	}

	void CStdControllerModel::Cancel() {
		if ( !m_bListening ) { return; }
		StopControllers();
		if ( !m_bAutoSet ) {
			LSN_INPUT_EVENT & ieThis = Event( m_sListeningIdx );
			std::memset( &ieThis, 0, sizeof( ieThis ) );
			ieThis.dtType = LSN_INPUT_EVENT::LSN_DT_KEYBOARD;
		}
		m_bAutoSet = false;
		m_bListening = false;
	}

	bool CStdControllerModel::PollCapture() {
		CUsbControllerBase * pucbController = nullptr;
		CUsbControllerBase::LSN_INPUT_EVENT ieEvent = {};
		{
			std::lock_guard<std::mutex> lgLock( m_mCapture );
			pucbController = m_pucbCaptured;
			ieEvent = m_ieCaptured;
			m_pucbCaptured = nullptr;
		}
		if ( !pucbController || !m_bListening ) { return false; }
		StopControllers();
		LSN_INPUT_EVENT & ieThis = Event( m_sListeningIdx );
		std::memset( &ieThis, 0, sizeof( ieThis ) );
		ieThis.dtType = LSN_INPUT_EVENT::LSN_DT_USB_CONTROLLER;
		std::memcpy( ieThis.u.cont.ui8Id, pucbController->UniqueId(), sizeof( ieThis.u.cont.ui8Id ) );
		std::memcpy( ieThis.u.cont.ui8ProductId, pucbController->ProductId(), sizeof( ieThis.u.cont.ui8ProductId ) );
		ieThis.u.cont.ieEvent = ieEvent;
		ieThis.u.cont.fDeadzone = 0.25f;
		m_bListening = false;
		NextAutoSet();
		return true;
	}

	void CStdControllerModel::ClearAll() {
		if ( m_bListening ) { Cancel(); }
		std::memset( m_ieMain, 0, sizeof( m_ieMain ) );
		std::memset( m_ieTurbo, 0, sizeof( m_ieTurbo ) );
		m_bManualListen = false;
		m_bAutoSet = false;
		m_sListeningIdx = 0;
	}

	void CStdControllerModel::QuickSet( bool _bTurbo ) {
		if ( m_bListening ) { Cancel(); }
		m_sAutoStart = m_sListeningIdx;
		m_sAutoEnd = m_sListeningIdx % IPeripheralBase::LSN_B_TOTAL;
		if ( m_bManualListen ) { ++m_sAutoStart; }
		m_bAutoSet = true;
		m_sAutoStart = m_sAutoStart % IPeripheralBase::LSN_B_TOTAL;
		BeginListening( m_sAutoStart + (_bTurbo ? IPeripheralBase::LSN_B_TOTAL : 0) );
	}

	int32_t CStdControllerModel::MatchingPreset() const {
		for ( int32_t I = 0; I < LSN_P_TOTAL; ++I ) {
			bool bMatch = true;
			for ( size_t P = 0; P < IPeripheralBase::LSN_B_TOTAL && bMatch; ++P ) {
				bMatch = SameEvent( m_ieMain[P], m_ieNormalPresets[I][P] ) && SameEvent( m_ieTurbo[P], m_ieTurboPresets[I][P] );
			}
			if ( bMatch ) { return I; }
		}
		return -1;
	}

	void CStdControllerModel::ApplyPreset( int32_t _i32Preset ) {
		if ( _i32Preset < 0 || _i32Preset >= LSN_P_TOTAL ) { return; }
		if ( m_bListening ) { Cancel(); }
		std::memcpy( m_ieMain, m_ieNormalPresets[_i32Preset], sizeof( m_ieMain ) );
		std::memcpy( m_ieTurbo, m_ieTurboPresets[_i32Preset], sizeof( m_ieTurbo ) );
	}

	std::vector<LSN_UI_CHOICE> CStdControllerModel::TurboChoices( size_t _sButton, const CTurboPatterns &_tpPatterns, int &_iSelected ) {
		std::vector<LSN_UI_CHOICE> vRet;
		_iSelected = 0;
		try {
			vRet.push_back( { CPortableStrings::m_pcTurboStandard, -1 } );
			const LSN_TURBO_PATTERN * ptpSelected = _tpPatterns.Find( m_u16TurboPatterns[_sButton&7] );
			const auto & vPatterns = _tpPatterns.Patterns();
			for ( size_t J = 0; J < vPatterns.size(); ++J ) {
				vRet.push_back( { PortableUtf8( vPatterns[J].u16Name ), int64_t( J ) } );
				if ( ptpSelected == &vPatterns[J] ) { _iSelected = int( vRet.size() - 1 ); }
			}
			if ( !_iSelected ) { m_u16TurboPatterns[_sButton&7].clear(); }
		}
		catch ( ... ) {}
		return vRet;
	}

	void CStdControllerModel::SetTurboChoice( size_t _sButton, int64_t _i64Value, const CTurboPatterns &_tpPatterns ) {
		try {
			if ( _i64Value >= 0 && size_t( _i64Value ) < _tpPatterns.Patterns().size() ) {
				m_u16TurboPatterns[_sButton&7] = _tpPatterns.Patterns()[size_t( _i64Value )].u16Name;
			}
			else {
				m_u16TurboPatterns[_sButton&7].clear();
			}
		}
		catch ( ... ) {}
	}

	void CStdControllerModel::StopControllers() {
		for ( auto I = m_vListening.size(); I--; ) {
			m_vListening[I]->SignalStop();
		}
		for ( auto I = m_vListening.size(); I--; ) {
			m_vListening[I]->StopThread();
		}
		m_vListening.clear();
	}

	void CStdControllerModel::OnInput( CUsbControllerBase * _pucbController, const CUsbControllerBase::LSN_INPUT_EVENT &_ieEvent ) {
		std::lock_guard<std::mutex> lgLock( m_mCapture );
		if ( m_pucbCaptured ) { return; }
		m_pucbCaptured = _pucbController;
		m_ieCaptured = _ieEvent;
		for ( auto I = m_vListening.size(); I--; ) {
			m_vListening[I]->SignalStop();
		}
	}

	std::string CStdControllerModel::KeyName( uint16_t _ui16Key ) {
		if ( !_ui16Key ) { return std::string(); }
		if ( m_fKeyName ) {
			std::string sRet = m_fKeyName( CKeyboardState::ToNative( _ui16Key ) );
			if ( sRet.size() ) { return sRet; }
		}
		try {
			const uint32_t ui32Native = CKeyboardState::ToNative( _ui16Key );
			return std::vformat( std::string_view( CPortableStrings::m_pcKeyN ), std::make_format_args( ui32Native ) );
		}
		catch ( ... ) { return std::string(); }
	}

	std::string CStdControllerModel::EventText( const LSN_INPUT_EVENT &_ieEvent ) {
		if ( _ieEvent.dtType == LSN_INPUT_EVENT::LSN_DT_KEYBOARD ) {
			return _ieEvent.HasKey() ? KeyName( _ieEvent.u.kb.kcKey ) : std::string();
		}
		if ( _ieEvent.dtType == LSN_INPUT_EVENT::LSN_DT_USB_CONTROLLER ) {
			try {
				std::wstring wsText = CUtilities::InputEventToString( _ieEvent.u.cont.ieEvent );
				return std::string( wsText.begin(), wsText.end() );
			}
			catch ( ... ) {}
		}
		return std::string();
	}

	std::vector<LSN_UI_CHOICE> CStdControllerModel::PresetChoices() {
		std::vector<LSN_UI_CHOICE> vRet;
		for ( int32_t I = 0; I < LSN_P_TOTAL; ++I ) {
			vRet.push_back( { CPortableStrings::m_pcPresetNames[I], I } );
		}
		vRet.push_back( { CPortableStrings::m_pcCustom, -1 } );
		return vRet;
	}

	void CStdControllerModel::BeginListening( size_t _sIdx ) {
		StopControllers();
		m_sListeningIdx = _sIdx;
		m_bListening = true;
		{
			std::lock_guard<std::mutex> lgLock( m_mCapture );
			m_pucbCaptured = nullptr;
		}
		if ( m_fControllers ) {
			try {
				m_vListening = m_fControllers();
			}
			catch ( ... ) { m_vListening.clear(); }
		}
		for ( auto I = m_vListening.size(); I--; ) {
			m_vListening[I]->BeginThread( this );
		}
	}

	void CStdControllerModel::NextAutoSet() {
		if ( !m_bAutoSet ) { return; }
		const size_t sTotal = IPeripheralBase::LSN_B_TOTAL;
		const bool bTurbo = m_sListeningIdx >= sTotal;
		m_sAutoStart = (m_sAutoStart + 1) % sTotal;
		if ( m_sAutoStart == m_sAutoEnd ) {
			m_bAutoSet = false;
			m_sListeningIdx = m_sAutoEnd;
		}
		else {
			BeginListening( m_sAutoStart + (bTurbo ? sTotal : 0) );
		}
	}

	bool CStdControllerModel::SameEvent( const LSN_INPUT_EVENT &_ieLeft, const LSN_INPUT_EVENT &_ieRight ) {
		if ( _ieLeft.dtType != _ieRight.dtType ) { return false; }
		if ( _ieLeft.dtType == LSN_INPUT_EVENT::LSN_DT_KEYBOARD ) {
			return _ieLeft.u.kb.kcKey == _ieRight.u.kb.kcKey;
		}
		if ( _ieLeft.dtType == LSN_INPUT_EVENT::LSN_DT_USB_CONTROLLER ) {
			if ( _ieLeft.u.cont.ieEvent.icType != _ieRight.u.cont.ieEvent.icType ) { return false; }
			if ( _ieLeft.u.cont.ieEvent.stIdx != _ieRight.u.cont.ieEvent.stIdx ) { return false; }
			if ( std::memcmp( _ieLeft.u.cont.ui8ProductId, _ieRight.u.cont.ui8ProductId, sizeof( _ieLeft.u.cont.ui8ProductId ) ) != 0 ) { return false; }
			switch ( _ieLeft.u.cont.ieEvent.icType ) {
				case CUsbControllerBase::LSN_IC_AXIS : {
					return (_ieLeft.u.cont.ieEvent.u.lAxis > 0) == (_ieRight.u.cont.ieEvent.u.lAxis > 0);
				}
				case CUsbControllerBase::LSN_IC_POV : {
					return _ieLeft.u.cont.ieEvent.u.dwPov == _ieRight.u.cont.ieEvent.u.dwPov;
				}
				default : { return true; }
			}
		}
		return true;
	}

	void CStdControllerModel::CreatePresets() {
		static bool bSetUp = false;
		if ( bSetUp ) { return; }
		bSetUp = true;
		std::memset( m_ieNormalPresets, 0, sizeof( m_ieNormalPresets ) );
		std::memset( m_ieTurboPresets, 0, sizeof( m_ieTurboPresets ) );
#if defined( __APPLE__ )
		enum : uint32_t {
			LSN_K_A = 0x00, LSN_K_S = 0x01, LSN_K_D = 0x02, LSN_K_X = 0x07, LSN_K_Z = 0x06, LSN_K_Q = 0x0C, LSN_K_W = 0x0D, LSN_K_E = 0x0E,
			LSN_K_2 = 0x13, LSN_K_9 = 0x19, LSN_K_0 = 0x1D, LSN_K_O = 0x1F, LSN_K_U = 0x20, LSN_K_I = 0x22, LSN_K_P = 0x23, LSN_K_L = 0x25,
			LSN_K_J = 0x26, LSN_K_K = 0x28, LSN_K_SEMICOLON = 0x29, LSN_K_SLASH = 0x2C, LSN_K_M = 0x2E, LSN_K_PERIOD = 0x2F,
			LSN_K_LEFT = 0x7B, LSN_K_RIGHT = 0x7C, LSN_K_DOWN = 0x7D, LSN_K_UP = 0x7E,
		};
#else
		enum : uint32_t {
			LSN_K_2 = 11, LSN_K_9 = 18, LSN_K_0 = 19, LSN_K_Q = 24, LSN_K_W = 25, LSN_K_E = 26, LSN_K_U = 30, LSN_K_I = 31, LSN_K_O = 32,
			LSN_K_P = 33, LSN_K_A = 38, LSN_K_S = 39, LSN_K_D = 40, LSN_K_J = 44, LSN_K_K = 45, LSN_K_L = 46, LSN_K_SEMICOLON = 47,
			LSN_K_Z = 52, LSN_K_X = 53, LSN_K_M = 58, LSN_K_PERIOD = 60, LSN_K_SLASH = 61,
			LSN_K_UP = 111, LSN_K_LEFT = 113, LSN_K_RIGHT = 114, LSN_K_DOWN = 116,
		};
#endif
		auto aKey = []( LSN_INPUT_EVENT &_ieEvent, uint32_t _ui32Native ) {
			_ieEvent.dtType = LSN_INPUT_EVENT::LSN_DT_KEYBOARD;
			_ieEvent.u.kb.kcKey = CKeyboardState::FromNative( _ui32Native );
		};
		const size_t sUp = IPeripheralBase::LSN_B_UP, sLeft = IPeripheralBase::LSN_B_LEFT, sRight = IPeripheralBase::LSN_B_RIGHT, sDown = IPeripheralBase::LSN_B_DOWN,
			sSelect = IPeripheralBase::LSN_B_SELECT, sStart = IPeripheralBase::LSN_B_START, sB = IPeripheralBase::LSN_B_B, sA = IPeripheralBase::LSN_B_A;

		auto * pieN = m_ieNormalPresets[LSN_P_WASD_OP_L_];
		auto * pieT = m_ieTurboPresets[LSN_P_WASD_OP_L_];
		aKey( pieN[sUp], LSN_K_W ); aKey( pieN[sLeft], LSN_K_A ); aKey( pieN[sRight], LSN_K_D ); aKey( pieN[sDown], LSN_K_S );
		aKey( pieN[sSelect], LSN_K_O ); aKey( pieN[sStart], LSN_K_P ); aKey( pieN[sB], LSN_K_L ); aKey( pieN[sA], LSN_K_SEMICOLON );
		aKey( pieT[sUp], LSN_K_2 ); aKey( pieT[sLeft], LSN_K_Q ); aKey( pieT[sRight], LSN_K_E ); aKey( pieT[sDown], LSN_K_X );
		aKey( pieT[sSelect], LSN_K_9 ); aKey( pieT[sStart], LSN_K_0 ); aKey( pieT[sB], LSN_K_PERIOD ); aKey( pieT[sA], LSN_K_SLASH );

		pieN = m_ieNormalPresets[LSN_P_WASD_UI_JK];
		pieT = m_ieTurboPresets[LSN_P_WASD_UI_JK];
		aKey( pieN[sUp], LSN_K_W ); aKey( pieN[sLeft], LSN_K_A ); aKey( pieN[sRight], LSN_K_D ); aKey( pieN[sDown], LSN_K_S );
		aKey( pieN[sSelect], LSN_K_U ); aKey( pieN[sStart], LSN_K_I ); aKey( pieN[sB], LSN_K_J ); aKey( pieN[sA], LSN_K_K );
		aKey( pieT[sB], LSN_K_M ); aKey( pieT[sA], LSN_K_SEMICOLON );

		pieN = m_ieNormalPresets[LSN_P_ARROW_KEYS_QW_AS];
		pieT = m_ieTurboPresets[LSN_P_ARROW_KEYS_QW_AS];
		aKey( pieN[sUp], LSN_K_UP ); aKey( pieN[sLeft], LSN_K_LEFT ); aKey( pieN[sRight], LSN_K_RIGHT ); aKey( pieN[sDown], LSN_K_DOWN );
		aKey( pieN[sSelect], LSN_K_Q ); aKey( pieN[sStart], LSN_K_W ); aKey( pieN[sB], LSN_K_A ); aKey( pieN[sA], LSN_K_S );
		aKey( pieT[sB], LSN_K_Z ); aKey( pieT[sA], LSN_K_X );

		static const uint8_t ui8Hori[16] = { 0x0D, 0x0F, 0xC1, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 'P', 'I', 'D', 'V', 'I', 'D' };
		auto aPov = [&]( LSN_INPUT_EVENT &_ieEvent, uint32_t _ui32Pov ) {
			_ieEvent.dtType = LSN_INPUT_EVENT::LSN_DT_USB_CONTROLLER;
			_ieEvent.u.cont.ieEvent.icType = CUsbControllerBase::LSN_IC_POV;
			_ieEvent.u.cont.ieEvent.stIdx = 0;
			_ieEvent.u.cont.ieEvent.u.dwPov = _ui32Pov;
			std::memcpy( _ieEvent.u.cont.ui8ProductId, ui8Hori, sizeof( ui8Hori ) );
		};
		auto aButton = [&]( LSN_INPUT_EVENT &_ieEvent, size_t _sButton ) {
			_ieEvent.dtType = LSN_INPUT_EVENT::LSN_DT_USB_CONTROLLER;
			_ieEvent.u.cont.ieEvent.icType = CUsbControllerBase::LSN_IC_BUTTON;
			_ieEvent.u.cont.ieEvent.stIdx = _sButton;
			std::memcpy( _ieEvent.u.cont.ui8ProductId, ui8Hori, sizeof( ui8Hori ) );
		};
		pieN = m_ieNormalPresets[LSN_P_HORI_SWITCH_Y_B_LAYOUT];
		pieT = m_ieTurboPresets[LSN_P_HORI_SWITCH_Y_B_LAYOUT];
		aPov( pieN[sUp], 0 ); aPov( pieN[sLeft], 27000 ); aPov( pieN[sRight], 9000 ); aPov( pieN[sDown], 18000 );
		aButton( pieN[sSelect], 13 ); aButton( pieN[sStart], 12 ); aButton( pieN[sB], 0 ); aButton( pieN[sA], 1 );
		aButton( pieT[sB], 3 ); aButton( pieT[sA], 2 );

		pieN = m_ieNormalPresets[LSN_P_HORI_SWITCH_B_A_LAYOUT];
		pieT = m_ieTurboPresets[LSN_P_HORI_SWITCH_B_A_LAYOUT];
		aPov( pieN[sUp], 0 ); aPov( pieN[sLeft], 27000 ); aPov( pieN[sRight], 9000 ); aPov( pieN[sDown], 18000 );
		aButton( pieN[sSelect], 13 ); aButton( pieN[sStart], 12 ); aButton( pieN[sB], 1 ); aButton( pieN[sA], 2 );
		aButton( pieT[sB], 0 ); aButton( pieT[sA], 3 );
	}

	void CControllerSetupModel::Init( LSN_INPUT_OPTIONS * _pioOptions, size_t _sPlayer, std::function<std::vector<CUsbControllerBase *> ()> _fControllers ) {
		m_pioOptions = _pioOptions;
		for ( size_t I = 0; I < std::size( m_scmPages ); ++I ) {
			m_scmPages[I].Init( _pioOptions, _sPlayer, I, _fControllers );
		}
		sSpeed = std::to_string( _pioOptions ? _pioOptions->TurboSpeed() : 1 );
	}

	void CControllerSetupModel::Save() {
		if ( !m_pioOptions ) { return; }
		for ( size_t I = 0; I < std::size( m_scmPages ); ++I ) {
			m_scmPages[I].Save( (*m_pioOptions) );
		}
		uint32_t ui32Speed = 0;
		bool bValid = sSpeed.size() != 0;
		for ( char cThis : sSpeed ) {
			if ( cThis < '0' || cThis > '9' ) { bValid = false; break; }
			ui32Speed = ui32Speed * 10 + uint32_t( cThis - '0' );
			if ( ui32Speed > LSN_TURBO_SPEED_MAX ) { break; }
		}
		if ( bValid && ui32Speed >= 1 && ui32Speed <= LSN_TURBO_SPEED_MAX ) {
			m_pioOptions->ui8TurboSpeed = uint8_t( ui32Speed );
		}
	}

	void CControllerSetupModel::StopControllers() {
		for ( auto & scmThis : m_scmPages ) { scmThis.Cancel(); }
	}

	void CTurboConfigModel::Init( CTurboPatterns * _ptpPatterns, const std::u16string &_u16Select ) {
		m_ptpPatterns = _ptpPatterns;
		if ( !m_ptpPatterns ) { return; }
		const LSN_TURBO_PATTERN * ptpFirst = m_ptpPatterns->Find( _u16Select );
		if ( !ptpFirst && m_ptpPatterns->Patterns().size() ) { ptpFirst = &m_ptpPatterns->Patterns()[0]; }
		if ( ptpFirst ) {
			const std::u16string u16Name = ptpFirst->u16Name;
			const LSN_TURBO_PLAYBACK tpPlayback = ptpFirst->tpPlayback;
			m_u16ListSelect = u16Name;
			ShowPattern( u16Name, u16Name, tpPlayback );
		}
		else {
			m_u16ListSelect.clear();
			ShowPattern( std::u16string(), UniqueName( std::u16string(), false ), LSN_TURBO_PLAYBACK() );
		}
		iFocus = LSN_F_NONE;
	}

	std::vector<std::string> CTurboConfigModel::ListItems() const {
		std::vector<std::string> vRet;
		if ( !m_ptpPatterns ) { return vRet; }
		for ( const auto & tpThis : m_ptpPatterns->Patterns() ) { vRet.push_back( PortableUtf8( tpThis.u16Name ) ); }
		return vRet;
	}

	int CTurboConfigModel::ListSelection() const {
		if ( !m_ptpPatterns ) { return -1; }
		const LSN_TURBO_PATTERN * ptpSelect = m_ptpPatterns->Find( m_u16ListSelect );
		const auto & vPatterns = m_ptpPatterns->Patterns();
		for ( size_t I = 0; I < vPatterns.size(); ++I ) {
			if ( ptpSelect == &vPatterns[I] ) { return int( I ); }
		}
		return -1;
	}

	bool CTurboConfigModel::DeleteEnabled() const {
		return m_ptpPatterns && m_ptpPatterns->Find( m_u16Editing ) != nullptr;
	}

	std::string CTurboConfigModel::InfoText() const {
		uint32_t ui32Fps;
		if ( !ReadNumber( sFps, 1, 255, ui32Fps ) ) { return std::string(); }
		try {
			uint32_t ui32Frames = m_tpCurrent.Length() * ui32Fps;
			double dSeconds = ui32Frames / 60.0;
			return std::vformat( std::string_view( bGlobal ? CPortableStrings::m_pcTcInfoGlobal : CPortableStrings::m_pcTcInfo ), std::make_format_args( ui32Frames, dSeconds ) );
		}
		catch ( ... ) { return std::string(); }
	}

	void CTurboConfigModel::CheckClicked( size_t _sIdx, bool _bChecked ) {
		m_tpCurrent.SetState( uint32_t( _sIdx ), _bChecked );
		UpdateStates( true, false );
	}

	void CTurboConfigModel::StatesEdited() {
		LSN_TURBO_PLAYBACK tpTmp = m_tpCurrent;
		if ( CTurboPatterns::FromString( sStates, tpTmp ) ) {
			m_tpCurrent.ui64Bits = tpTmp.ui64Bits;
			m_tpCurrent.ui8Length = tpTmp.ui8Length;
			UpdateStates( false, true );
		}
	}

	void CTurboConfigModel::LengthEdited() {
		uint32_t ui32Len;
		if ( ReadNumber( sLength, 1, 64, ui32Len ) ) {
			m_tpCurrent.ui8Length = uint8_t( ui32Len );
			UpdateStates( true, false );
		}
	}

	void CTurboConfigModel::SetAll( uint64_t _ui64Bits ) {
		m_tpCurrent.ui64Bits = _ui64Bits;
		UpdateStates( true, false );
	}

	bool CTurboConfigModel::Save() {
		if ( !m_ptpPatterns ) { return false; }
		LSN_TURBO_PATTERN tpPattern;
		if ( !ReadPattern( tpPattern, true ) ) { return false; }
		const LSN_TURBO_PATTERN * ptpSame = m_ptpPatterns->Find( tpPattern.u16Name );
		if ( ptpSame && ptpSame != m_ptpPatterns->Find( m_u16Editing ) ) {
			ShowError( LSN_F_NAME, CPortableStrings::m_pcTcErrNameTaken );
			return false;
		}
		if ( !m_ptpPatterns->Save( tpPattern, m_u16Editing ) ) {
			if ( fError ) { fError( CPortableStrings::m_pcTcErrSave ); }
			return false;
		}
		m_u16ListSelect = tpPattern.u16Name;
		ShowPattern( tpPattern.u16Name, tpPattern.u16Name, tpPattern.tpPlayback );
		return true;
	}

	void CTurboConfigModel::New() {
		if ( !ResolveUnsaved() ) { return; }
		m_u16ListSelect.clear();
		ShowPattern( std::u16string(), UniqueName( std::u16string(), false ), LSN_TURBO_PLAYBACK() );
		m_u16BaselineName.clear();
		iFocus = LSN_F_NAME;
	}

	void CTurboConfigModel::Duplicate() {
		if ( !ResolveUnsaved() ) { return; }
		LSN_TURBO_PATTERN tpPattern;
		if ( !ReadPattern( tpPattern, true ) ) { return; }
		m_u16ListSelect.clear();
		ShowPattern( std::u16string(), UniqueName( tpPattern.u16Name, true ), tpPattern.tpPlayback );
		m_u16BaselineName.clear();
		iFocus = LSN_F_NAME;
	}

	void CTurboConfigModel::Delete() {
		if ( !m_ptpPatterns ) { return; }
		if ( !m_ptpPatterns->Find( m_u16Editing ) ) {
			m_u16ListSelect.clear();
			ShowPattern( std::u16string(), UniqueName( std::u16string(), false ), LSN_TURBO_PLAYBACK() );
			iFocus = LSN_F_NAME;
			return;
		}
		try {
			std::string sEditing = PortableUtf8( m_u16Editing );
			std::string sMsg = std::vformat( std::string_view( CPortableStrings::m_pcTcConfirmDelete ), std::make_format_args( sEditing ) );
			if ( fAskYesNo && !fAskYesNo( sMsg ) ) { return; }
		}
		catch ( ... ) { return; }
		if ( !m_ptpPatterns->Delete( m_u16Editing ) ) {
			if ( fError ) { fError( CPortableStrings::m_pcTcErrDelete ); }
			return;
		}
		const auto & vPatterns = m_ptpPatterns->Patterns();
		if ( vPatterns.size() ) {
			const std::u16string u16Name = vPatterns[0].u16Name;
			const LSN_TURBO_PLAYBACK tpPlayback = vPatterns[0].tpPlayback;
			m_u16ListSelect = u16Name;
			ShowPattern( u16Name, u16Name, tpPlayback );
		}
		else {
			m_u16ListSelect.clear();
			ShowPattern( std::u16string(), UniqueName( std::u16string(), false ), LSN_TURBO_PLAYBACK() );
		}
	}

	void CTurboConfigModel::SelectPreset( int _iIdx ) {
		if ( !m_ptpPatterns || _iIdx < 0 ) { return; }
		const auto & vPatterns = m_ptpPatterns->Patterns();
		if ( size_t( _iIdx ) >= vPatterns.size() ) { return; }
		std::u16string u16Name = vPatterns[size_t( _iIdx )].u16Name;
		if ( u16Name == m_u16Editing ) { return; }
		if ( !ResolveUnsaved() ) { return; }
		const LSN_TURBO_PATTERN * ptpPattern = m_ptpPatterns->Find( u16Name );
		if ( !ptpPattern ) { return; }
		const LSN_TURBO_PLAYBACK tpPlayback = ptpPattern->tpPlayback;
		m_u16ListSelect = u16Name;
		ShowPattern( u16Name, u16Name, tpPlayback );
	}

	bool CTurboConfigModel::ResolveUnsaved() {
		if ( !IsDirty() ) { return true; }
		const LSN_ANSWER aAnswer = fAskYesNoCancel ? fAskYesNoCancel( CPortableStrings::m_pcTcUnsaved ) : LSN_A_NO;
		switch ( aAnswer ) {
			case LSN_A_YES : { return Save(); }
			case LSN_A_NO : { return true; }
			default : { return false; }
		}
	}

	void CTurboConfigModel::ShowPattern( const std::u16string &_u16Editing, const std::u16string &_u16Name, const LSN_TURBO_PLAYBACK &_tpPlayback ) {
		m_u16Editing = _u16Editing;
		m_tpCurrent = _tpPlayback;
		sName = _u16Name;
		sFps = PortableU16( std::to_string( std::max<uint32_t>( _tpPlayback.ui8FramesPerState, 1 ) ) );
		bLoop = _tpPlayback.bLoop;
		bRestart = _tpPlayback.bRestartOnPress;
		bHold = _tpPlayback.bHoldAfterEnd;
		bGlobal = _tpPlayback.bUseGlobalSpeed;
		UpdateStates( true, true );
		LSN_TURBO_PATTERN tpRead;
		m_u16BaselineName = _u16Name;
		m_tpBaseline = ReadPattern( tpRead, false ) ? tpRead.tpPlayback : _tpPlayback;
	}

	bool CTurboConfigModel::ReadPattern( LSN_TURBO_PATTERN &_tpPattern, bool _bShowErrors ) {
		try {
			_tpPattern.u16Name = sName;
			while ( _tpPattern.u16Name.size() && _tpPattern.u16Name.back() == u' ' ) { _tpPattern.u16Name.pop_back(); }
			while ( _tpPattern.u16Name.size() && _tpPattern.u16Name.front() == u' ' ) { _tpPattern.u16Name.erase( _tpPattern.u16Name.begin() ); }
			if ( !CTurboPatterns::ValidName( _tpPattern.u16Name ) ) {
				if ( _bShowErrors ) { ShowError( LSN_F_NAME, CPortableStrings::m_pcTcErrName ); }
				return false;
			}
			LSN_TURBO_PLAYBACK tpStates = m_tpCurrent;
			if ( !CTurboPatterns::FromString( sStates, tpStates ) ) {
				if ( _bShowErrors ) { ShowError( LSN_F_STATES, CPortableStrings::m_pcTcErrStates ); }
				return false;
			}
			uint32_t ui32Len;
			if ( !ReadNumber( sLength, 1, 64, ui32Len ) ) {
				if ( _bShowErrors ) { ShowError( LSN_F_LENGTH, CPortableStrings::m_pcTcErrLength ); }
				return false;
			}
			uint32_t ui32Fps;
			if ( !ReadNumber( sFps, 1, 255, ui32Fps ) ) {
				if ( _bShowErrors ) { ShowError( LSN_F_FPS, CPortableStrings::m_pcTcErrFps ); }
				return false;
			}
			LSN_TURBO_PLAYBACK & tpOut = _tpPattern.tpPlayback;
			tpOut = LSN_TURBO_PLAYBACK();
			tpOut.ui64Bits = m_tpCurrent.ui64Bits;
			tpOut.ui8Length = uint8_t( ui32Len );
			if ( ui32Len < 64 ) { tpOut.ui64Bits &= (1ULL << ui32Len) - 1ULL; }
			tpOut.ui8FramesPerState = uint8_t( ui32Fps );
			tpOut.bLoop = bLoop;
			tpOut.bRestartOnPress = bRestart;
			tpOut.bHoldAfterEnd = bHold;
			tpOut.bUseGlobalSpeed = bGlobal;
			return true;
		}
		catch ( ... ) { return false; }
	}

	bool CTurboConfigModel::IsDirty() {
		if ( sName != m_u16BaselineName ) { return true; }
		LSN_TURBO_PATTERN tpRead;
		if ( !ReadPattern( tpRead, false ) ) { return true; }
		LSN_TURBO_PLAYBACK tpBase = m_tpBaseline;
		if ( tpBase.Length() < 64 ) { tpBase.ui64Bits &= (1ULL << tpBase.Length()) - 1ULL; }
		return !(tpRead.tpPlayback == tpBase);
	}

	void CTurboConfigModel::UpdateStates( bool _bStatesEdit, bool _bLengthEdit ) {
		if ( _bStatesEdit ) {
			try {
				sStates = CTurboPatterns::ToString( m_tpCurrent );
			}
			catch ( ... ) {}
		}
		if ( _bLengthEdit ) {
			sLength = PortableU16( std::to_string( m_tpCurrent.Length() ) );
		}
	}

	std::u16string CTurboConfigModel::UniqueName( const std::u16string &_u16Base, bool _bCopy ) const {
		try {
			std::string sBase = PortableUtf8( _u16Base.substr( 0, LSN_TURBO_NAME_MAX - 12 ) );
			for ( uint32_t I = 1; I < 100000; ++I ) {
				std::string sTry;
				if ( _bCopy ) {
					if ( I == 1 ) { sTry = std::vformat( std::string_view( CPortableStrings::m_pcTcCopyName ), std::make_format_args( sBase ) ); }
					else { sTry = std::vformat( std::string_view( CPortableStrings::m_pcTcCopyNameN ), std::make_format_args( sBase, I ) ); }
				}
				else {
					sTry = std::vformat( std::string_view( CPortableStrings::m_pcTcNewName ), std::make_format_args( I ) );
				}
				std::u16string u16Name = PortableU16( sTry );
				if ( !m_ptpPatterns || !m_ptpPatterns->Find( u16Name ) ) { return u16Name; }
			}
		}
		catch ( ... ) {}
		return std::u16string();
	}

	bool CTurboConfigModel::ReadNumber( const std::u16string &_u16Text, uint32_t _ui32Min, uint32_t _ui32Max, uint32_t &_ui32Ret ) {
		uint64_t ui64Val = 0;
		size_t sDigits = 0;
		for ( auto cThis : _u16Text ) {
			if ( cThis == u' ' ) { continue; }
			if ( cThis < u'0' || cThis > u'9' ) { return false; }
			ui64Val = ui64Val * 10 + uint64_t( cThis - u'0' );
			if ( ++sDigits > 9 ) { return false; }
		}
		if ( !sDigits || ui64Val < _ui32Min || ui64Val > _ui32Max ) { return false; }
		_ui32Ret = uint32_t( ui64Val );
		return true;
	}

	void CTurboConfigModel::ShowError( LSN_FIELDS _fField, const char * _pcError ) {
		if ( fError ) { fError( _pcError ); }
		iFocus = _fField;
	}

}
