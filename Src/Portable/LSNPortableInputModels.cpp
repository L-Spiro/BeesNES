#include "LSNPortableInputModels.h"
#include "../Input/LSNKeyboardState.h"
#include "../Utilities/LSNUtilities.h"
#include "LSNPortableStrings.h"

#include <cstring>
#include <format>

namespace lsn {

	/**
	 * Converts a UTF-16 string to UTF-8.
	 *
	 * \param _u16Text The string to convert.
	 * \return Returns the UTF-8 string, or an empty string on failure.
	 */
	std::string PortableUtf8( const std::u16string &_u16Text ) {
		try {
			std::u8string u8Tmp = CUtilities::Utf16ToUtf8( _u16Text.c_str() );
			return std::string( u8Tmp.begin(), u8Tmp.end() );
		}
		catch ( ... ) { return std::string(); }
	}

	/**
	 * Converts a UTF-8 string to UTF-16.
	 *
	 * \param _sText The string to convert.
	 * \return Returns the UTF-16 string, or an empty string on failure.
	 */
	std::u16string PortableU16( const std::string &_sText ) {
		try {
			return CUtilities::Utf8ToUtf16( reinterpret_cast<const char8_t *>(_sText.c_str()) );
		}
		catch ( ... ) { return std::u16string(); }
	}

	/**
	 * Starts editing a set of input options.  The options are copied and only written back by Save().
	 *
	 * \param _pioOptions The options to edit (global or per-game).  Can be nullptr.
	 */
	void CInputPageModel::Init( LSN_INPUT_OPTIONS * _pioOptions ) {
		m_pioTarget = _pioOptions;
		if ( m_pioTarget ) { m_ioTmp = (*m_pioTarget); }
		Normalize();
	}

	/**
	 * Writes the edited options back to the options passed to Init(), keeping their "use global" setting.
	 */
	void CInputPageModel::Save() {
		if ( m_pioTarget ) {
			const bool bUseGlobal = m_pioTarget->bUseGlobal;
			(*m_pioTarget) = m_ioTmp;
			m_pioTarget->bUseGlobal = bUseGlobal;
		}
	}

	/**
	 * Gets the console types that can be selected.
	 *
	 * \return Returns the console choices (NES and Famicom).
	 */
	std::vector<LSN_UI_CHOICE> CInputPageModel::ConsoleChoices() const {
		return { { CPortableStrings::m_pcNes, LSN_CT_NES }, { CPortableStrings::m_pcFamicom, LSN_CT_FAMICOM } };
	}

	/**
	 * Gets the controllers that can be selected for a player.  Players 1 and 2 on a Famicom always have standard controllers.
	 *
	 * \param _sPlayer The player index (0-3).
	 * \return Returns the controller choices for the player.
	 */
	std::vector<LSN_UI_CHOICE> CInputPageModel::PlayerChoices( size_t _sPlayer ) const {
		if ( IsFamicom() && _sPlayer < 2 ) {
			return { { CPortableStrings::m_pcStandardController, LSN_CT_STANDARD } };
		}
		return { { CPortableStrings::m_pcNone, LSN_CT_NONE }, { CPortableStrings::m_pcStandardController, LSN_CT_STANDARD } };
	}

	/**
	 * Gets the Famicom expansion-port devices that can be selected.
	 *
	 * \return Returns the expansion-port choices.
	 */
	std::vector<LSN_UI_CHOICE> CInputPageModel::ExpansionChoices() const {
		std::vector<LSN_UI_CHOICE> vRet;
		for ( const auto & ciThis : CPortableStrings::m_ciExpansions ) {
			vRet.push_back( { ciThis.pcText, int64_t( ciThis.ui32Value ) } );
		}
		return vRet;
	}

	/**
	 * Determines whether players 3 and 4 are available:  an NES with a Four Score or a Famicom with a four-player adapter.
	 *
	 * \return Returns true if players 3 and 4 should be shown.
	 */
	bool CInputPageModel::ShowPlayers34() const {
		return (!IsFamicom() && m_ioTmp.bUseFourScore) || (IsFamicom() && m_ioTmp.ui8Expansion == LSN_CT_FOUR_PLAYER_ADAPTER);
	}

	/**
	 * Sets the console type and makes the other selections valid for it.
	 *
	 * \param _ui8Type The console type (an LSN_CONSOLE_TYPE value).
	 */
	void CInputPageModel::SetConsole( uint8_t _ui8Type ) {
		m_ioTmp.ui8ConsoleType = _ui8Type;
		Normalize();
	}

	/**
	 * Sets the controller of a player and makes the other selections valid.
	 *
	 * \param _sPlayer The player index (0-3).
	 * \param _ui8Type The controller type (an LSN_CONTROLLER_TYPE value).
	 */
	void CInputPageModel::SetPlayer( size_t _sPlayer, uint8_t _ui8Type ) {
		m_ioTmp.ui8Player[_sPlayer&3] = _ui8Type;
		Normalize();
	}

	/**
	 * Sets the expansion-port device and makes the other selections valid.
	 *
	 * \param _ui8Type The device type (an LSN_CONTROLLER_TYPE value).
	 */
	void CInputPageModel::SetExpansion( uint8_t _ui8Type ) {
		m_ioTmp.ui8Expansion = _ui8Type;
		Normalize();
	}

	/**
	 * Sets whether the NES uses a Four Score.
	 *
	 * \param _bUse True to use a Four Score.
	 */
	void CInputPageModel::SetFourScore( bool _bUse ) {
		m_ioTmp.bUseFourScore = _bUse;
		Normalize();
	}

	/**
	 * Replaces any selection that is not valid for the console type with the first valid choice.
	 */
	void CInputPageModel::Normalize() {
		if ( m_ioTmp.ui8ConsoleType >= LSN_CT_TOTAL ) { m_ioTmp.ui8ConsoleType = LSN_CT_NES; }
		for ( size_t I = 0; I < std::size( m_ioTmp.ui8Player ); ++I ) {
			auto vChoices = PlayerChoices( I );
			if ( IndexOf( vChoices, m_ioTmp.ui8Player[I] ) < 0 ) { m_ioTmp.ui8Player[I] = uint8_t( vChoices[0].i64Value ); }
		}
		if ( IndexOf( ExpansionChoices(), m_ioTmp.ui8Expansion ) < 0 ) { m_ioTmp.ui8Expansion = LSN_CT_NONE; }
	}

	/**
	 * Finds the choice with a given value.
	 *
	 * \param _vChoices The choices to search.
	 * \param _i64Value The value to find.
	 * \return Returns the index of the choice, or -1 if no choice has the value.
	 */
	int CInputPageModel::IndexOf( const std::vector<LSN_UI_CHOICE> &_vChoices, int64_t _i64Value ) {
		for ( size_t I = 0; I < _vChoices.size(); ++I ) {
			if ( _vChoices[I].i64Value == _i64Value ) { return int( I ); }
		}
		return -1;
	}

	std::function<std::string ( uint32_t )> CStdControllerModel::m_fKeyName;
	LSN_INPUT_EVENT CStdControllerModel::m_ieNormalPresets[LSN_P_TOTAL][IPeripheralBase::LSN_B_TOTAL] = {};
	LSN_INPUT_EVENT CStdControllerModel::m_ieTurboPresets[LSN_P_TOTAL][IPeripheralBase::LSN_B_TOTAL] = {};

	/**
	 * Loads the button and turbo mappings of one configuration of a player.
	 *
	 * \param _pioOptions The input options from which to load the mappings.  Can be nullptr.
	 * \param _sPlayer The player index (0-3).
	 * \param _sConfig The configuration (alternative button set) index (0-7).
	 * \param _fControllers A function that returns the connected USB controllers, used when listening for input.
	 */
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

	/**
	 * Writes the button and turbo mappings and turbo patterns into input options.
	 *
	 * \param _ioOptions The options into which to write the mappings.
	 */
	void CStdControllerModel::Save( LSN_INPUT_OPTIONS &_ioOptions ) const {
		for ( size_t I = 0; I < std::size( m_ieMain ); ++I ) {
			_ioOptions.ieButtonMap[m_sPlayer][m_sConfig][I] = m_ieMain[I];
			_ioOptions.ieTurboButtonMap[m_sPlayer][m_sConfig][I] = m_ieTurbo[I];
			_ioOptions.SetTurboPattern( m_sPlayer, m_sConfig, I, m_u16TurboPatterns[I] );
		}
	}

	/**
	 * Gets the text shown on a button-mapping button.
	 *
	 * \param _sIdx The button index:  0-7 for the normal buttons, 8-15 for the turbo buttons.
	 * \return Returns the name of the mapped key or controller input, or the "listening" prompt while the button is waiting for input.
	 */
	std::string CStdControllerModel::ButtonText( size_t _sIdx ) const {
		if ( m_bListening && _sIdx == m_sListeningIdx ) { return CPortableStrings::m_pcListening; }
		return EventText( Event( _sIdx ) );
	}

	/**
	 * Starts listening for the input of a button, cancelling any button that was listening.
	 *
	 * \param _sIdx The button index:  0-7 for the normal buttons, 8-15 for the turbo buttons.
	 */
	void CStdControllerModel::ButtonClicked( size_t _sIdx ) {
		if ( m_bListening ) { Cancel(); }
		BeginListening( _sIdx & 15 );
		m_bManualListen = true;
		m_bAutoSet = false;
	}

	/**
	 * Assigns a key to the listening button and moves on to the next button during a quick set.
	 *
	 * \param _ui32NativeKey The native key code of the pressed key.
	 */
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

	/**
	 * Stops listening.  Outside a quick set, the listening button is cleared.
	 */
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

	/**
	 * Checks whether a USB controller input was captured while listening, and if so assigns it to the listening button and moves on to the
	 *	next button during a quick set.
	 *
	 * \return Returns true if an input was assigned.
	 */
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

	/**
	 * Clears every button and turbo mapping.
	 */
	void CStdControllerModel::ClearAll() {
		if ( m_bListening ) { Cancel(); }
		std::memset( m_ieMain, 0, sizeof( m_ieMain ) );
		std::memset( m_ieTurbo, 0, sizeof( m_ieTurbo ) );
		m_bManualListen = false;
		m_bAutoSet = false;
		m_sListeningIdx = 0;
	}

	/**
	 * Starts a quick set:  each button listens in turn, starting after the button last set.
	 *
	 * \param _bTurbo True to set the turbo buttons, false for the normal buttons.
	 */
	void CStdControllerModel::QuickSet( bool _bTurbo ) {
		if ( m_bListening ) { Cancel(); }
		m_sAutoStart = m_sListeningIdx;
		m_sAutoEnd = m_sListeningIdx % IPeripheralBase::LSN_B_TOTAL;
		if ( m_bManualListen ) { ++m_sAutoStart; }
		m_bAutoSet = true;
		m_sAutoStart = m_sAutoStart % IPeripheralBase::LSN_B_TOTAL;
		BeginListening( m_sAutoStart + (_bTurbo ? IPeripheralBase::LSN_B_TOTAL : 0) );
	}

	/**
	 * Finds the preset that matches the current mappings.
	 *
	 * \return Returns the matching LSN_PRESETS value, or -1 if the mappings match no preset.
	 */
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

	/**
	 * Replaces the mappings with a preset.
	 *
	 * \param _i32Preset The preset (an LSN_PRESETS value).  Invalid values are ignored.
	 */
	void CStdControllerModel::ApplyPreset( int32_t _i32Preset ) {
		if ( _i32Preset < 0 || _i32Preset >= LSN_P_TOTAL ) { return; }
		if ( m_bListening ) { Cancel(); }
		std::memcpy( m_ieMain, m_ieNormalPresets[_i32Preset], sizeof( m_ieMain ) );
		std::memcpy( m_ieTurbo, m_ieTurboPresets[_i32Preset], sizeof( m_ieTurbo ) );
	}

	/**
	 * Gets the turbo patterns that can be selected for a turbo button.  A pattern that no longer exists is cleared.
	 *
	 * \param _sButton The button index (0-7).
	 * \param _tpPatterns The turbo patterns.
	 * \param _iSelected Receives the index of the selected choice.
	 * \return Returns the choices:  the standard turbo followed by every pattern.
	 */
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

	/**
	 * Sets the turbo pattern of a turbo button.
	 *
	 * \param _sButton The button index (0-7).
	 * \param _i64Value The index of the pattern, or -1 for the standard turbo.
	 * \param _tpPatterns The turbo patterns.
	 */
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

	/**
	 * Stops the threads of the USB controllers that are listening for input.
	 */
	void CStdControllerModel::StopControllers() {
		for ( auto I = m_vListening.size(); I--; ) {
			m_vListening[I]->SignalStop();
		}
		for ( auto I = m_vListening.size(); I--; ) {
			m_vListening[I]->StopThread();
		}
		m_vListening.clear();
	}

	/**
	 * Receives an input from a listening USB controller (on its thread).  The first input is kept for PollCapture() and every controller is
	 *	told to stop.
	 *
	 * \param _pucbController The controller that sent the input.
	 * \param _ieEvent The input.
	 */
	void CStdControllerModel::OnInput( CUsbControllerBase * _pucbController, const CUsbControllerBase::LSN_INPUT_EVENT &_ieEvent ) {
		std::lock_guard<std::mutex> lgLock( m_mCapture );
		if ( m_pucbCaptured ) { return; }
		m_pucbCaptured = _pucbController;
		m_ieCaptured = _ieEvent;
		for ( auto I = m_vListening.size(); I--; ) {
			m_vListening[I]->SignalStop();
		}
	}

	/**
	 * Gets the name of a key, using m_fKeyName if it is set.
	 *
	 * \param _ui16Key The key (an LSN_KEY value).
	 * \return Returns the name of the key, or an empty string for no key.
	 */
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

	/**
	 * Gets the text that describes a mapped input.
	 *
	 * \param _ieEvent The input.
	 * \return Returns the name of the key or controller input, or an empty string if nothing is mapped.
	 */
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

	/**
	 * Gets the presets that can be selected, followed by "Custom".
	 *
	 * \return Returns the preset choices.
	 */
	std::vector<LSN_UI_CHOICE> CStdControllerModel::PresetChoices() {
		std::vector<LSN_UI_CHOICE> vRet;
		for ( int32_t I = 0; I < LSN_P_TOTAL; ++I ) {
			vRet.push_back( { CPortableStrings::m_pcPresetNames[I], I } );
		}
		vRet.push_back( { CPortableStrings::m_pcCustom, -1 } );
		return vRet;
	}

	/**
	 * Starts listening for the input of a button on the keyboard and on every connected USB controller.
	 *
	 * \param _sIdx The button index:  0-7 for the normal buttons, 8-15 for the turbo buttons.
	 */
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

	/**
	 * During a quick set, moves on to the next button, or ends the quick set after the last one.
	 */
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

	/**
	 * Determines whether two mappings refer to the same key or controller input (ignoring the controller instance and dead zone).
	 *
	 * \param _ieLeft The first mapping.
	 * \param _ieRight The second mapping.
	 * \return Returns true if the mappings are the same input.
	 */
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

	/**
	 * Fills in the preset mappings (once).
	 */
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

	/**
	 * Loads every configuration (alternative button set) of a player.
	 *
	 * \param _pioOptions The input options to edit.  Can be nullptr.
	 * \param _sPlayer The player index (0-3).
	 * \param _fControllers A function that returns the connected USB controllers, used when listening for input.
	 */
	void CControllerSetupModel::Init( LSN_INPUT_OPTIONS * _pioOptions, size_t _sPlayer, std::function<std::vector<CUsbControllerBase *> ()> _fControllers ) {
		m_pioOptions = _pioOptions;
		for ( size_t I = 0; I < std::size( m_scmPages ); ++I ) {
			m_scmPages[I].Init( _pioOptions, _sPlayer, I, _fControllers );
		}
		sSpeed = std::to_string( _pioOptions ? _pioOptions->TurboSpeed() : 1 );
	}

	/**
	 * Writes every configuration and the turbo speed (if it is valid) into the input options passed to Init().
	 */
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

	/**
	 * Stops every configuration page from listening for input.
	 */
	void CControllerSetupModel::StopControllers() {
		for ( auto & scmThis : m_scmPages ) { scmThis.Cancel(); }
	}

	/**
	 * Starts editing turbo patterns, showing a given pattern or the first one.
	 *
	 * \param _ptpPatterns The turbo patterns.
	 * \param _u16Select The name of the pattern to show first.
	 */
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

	/**
	 * Gets the names of the turbo patterns for the list.
	 *
	 * \return Returns the names of the patterns.
	 */
	std::vector<std::string> CTurboConfigModel::ListItems() const {
		std::vector<std::string> vRet;
		if ( !m_ptpPatterns ) { return vRet; }
		for ( const auto & tpThis : m_ptpPatterns->Patterns() ) { vRet.push_back( PortableUtf8( tpThis.u16Name ) ); }
		return vRet;
	}

	/**
	 * Gets the index of the selected pattern in the list.
	 *
	 * \return Returns the index of the selected pattern, or -1 if none is selected.
	 */
	int CTurboConfigModel::ListSelection() const {
		if ( !m_ptpPatterns ) { return -1; }
		const LSN_TURBO_PATTERN * ptpSelect = m_ptpPatterns->Find( m_u16ListSelect );
		const auto & vPatterns = m_ptpPatterns->Patterns();
		for ( size_t I = 0; I < vPatterns.size(); ++I ) {
			if ( ptpSelect == &vPatterns[I] ) { return int( I ); }
		}
		return -1;
	}

	/**
	 * Determines whether the pattern being edited has been saved (and so can be deleted).
	 *
	 * \return Returns true if the pattern can be deleted.
	 */
	bool CTurboConfigModel::DeleteEnabled() const {
		return m_ptpPatterns && m_ptpPatterns->Find( m_u16Editing ) != nullptr;
	}

	/**
	 * Gets the text that describes the timing of the pattern being edited.
	 *
	 * \return Returns the description, or an empty string if the frames per state are not valid.
	 */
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

	/**
	 * Sets the state of one step and updates the text of the states.
	 *
	 * \param _sIdx The step index.
	 * \param _bChecked True if the button is pressed during the step.
	 */
	void CTurboConfigModel::CheckClicked( size_t _sIdx, bool _bChecked ) {
		m_tpCurrent.SetState( uint32_t( _sIdx ), _bChecked );
		UpdateStates( true, false );
	}

	/**
	 * Reads the steps and length from the edited text of the states, if it is valid.
	 */
	void CTurboConfigModel::StatesEdited() {
		LSN_TURBO_PLAYBACK tpTmp = m_tpCurrent;
		if ( CTurboPatterns::FromString( sStates, tpTmp ) ) {
			m_tpCurrent.ui64Bits = tpTmp.ui64Bits;
			m_tpCurrent.ui8Length = tpTmp.ui8Length;
			UpdateStates( false, true );
		}
	}

	/**
	 * Reads the length from its edited text, if it is valid, and updates the text of the states.
	 */
	void CTurboConfigModel::LengthEdited() {
		uint32_t ui32Len;
		if ( ReadNumber( sLength, 1, 64, ui32Len ) ) {
			m_tpCurrent.ui8Length = uint8_t( ui32Len );
			UpdateStates( true, false );
		}
	}

	/**
	 * Sets every step at once and updates the text of the states.
	 *
	 * \param _ui64Bits The states, one bit per step.
	 */
	void CTurboConfigModel::SetAll( uint64_t _ui64Bits ) {
		m_tpCurrent.ui64Bits = _ui64Bits;
		UpdateStates( true, false );
	}

	/**
	 * Validates and saves the pattern being edited, showing an error if it is not valid or its name is taken.
	 *
	 * \return Returns true if the pattern was saved.
	 */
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

	/**
	 * Starts a new pattern with a unique name, after resolving unsaved changes.
	 */
	void CTurboConfigModel::New() {
		if ( !ResolveUnsaved() ) { return; }
		m_u16ListSelect.clear();
		ShowPattern( std::u16string(), UniqueName( std::u16string(), false ), LSN_TURBO_PLAYBACK() );
		m_u16BaselineName.clear();
		iFocus = LSN_F_NAME;
	}

	/**
	 * Starts a copy of the pattern being edited with a unique name, after resolving unsaved changes.
	 */
	void CTurboConfigModel::Duplicate() {
		if ( !ResolveUnsaved() ) { return; }
		LSN_TURBO_PATTERN tpPattern;
		if ( !ReadPattern( tpPattern, true ) ) { return; }
		m_u16ListSelect.clear();
		ShowPattern( std::u16string(), UniqueName( tpPattern.u16Name, true ), tpPattern.tpPlayback );
		m_u16BaselineName.clear();
		iFocus = LSN_F_NAME;
	}

	/**
	 * Deletes the pattern being edited after confirmation, then shows the first remaining pattern.  An unsaved pattern is just discarded.
	 */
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

	/**
	 * Shows another pattern from the list, after resolving unsaved changes.
	 *
	 * \param _iIdx The index of the pattern in the list.
	 */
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

	/**
	 * If the pattern being edited has unsaved changes, asks whether to save them.
	 *
	 * \return Returns true if editing can move on (saved, discarded, or nothing to save), false if cancelled or saving failed.
	 */
	bool CTurboConfigModel::ResolveUnsaved() {
		if ( !IsDirty() ) { return true; }
		const LSN_ANSWER aAnswer = fAskYesNoCancel ? fAskYesNoCancel( CPortableStrings::m_pcTcUnsaved ) : LSN_A_NO;
		switch ( aAnswer ) {
			case LSN_A_YES : { return Save(); }
			case LSN_A_NO : { return true; }
			default : { return false; }
		}
	}

	/**
	 * Shows a pattern in the editor and records it as the unchanged state.
	 *
	 * \param _u16Editing The name of the saved pattern being edited, or an empty string for a new pattern.
	 * \param _u16Name The name to show.
	 * \param _tpPlayback The pattern to show.
	 */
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

	/**
	 * Reads the pattern from the edited fields.
	 *
	 * \param _tpPattern Receives the pattern.
	 * \param _bShowErrors True to show an error for the first field that is not valid.
	 * \return Returns true if every field is valid.
	 */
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

	/**
	 * Determines whether the pattern being edited differs from its saved state.
	 *
	 * \return Returns true if there are unsaved changes.
	 */
	bool CTurboConfigModel::IsDirty() {
		if ( sName != m_u16BaselineName ) { return true; }
		LSN_TURBO_PATTERN tpRead;
		if ( !ReadPattern( tpRead, false ) ) { return true; }
		LSN_TURBO_PLAYBACK tpBase = m_tpBaseline;
		if ( tpBase.Length() < 64 ) { tpBase.ui64Bits &= (1ULL << tpBase.Length()) - 1ULL; }
		return !(tpRead.tpPlayback == tpBase);
	}

	/**
	 * Updates the text of the states and/or of the length from the pattern being edited.
	 *
	 * \param _bStatesEdit True to update the text of the states.
	 * \param _bLengthEdit True to update the text of the length.
	 */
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

	/**
	 * Makes a pattern name that is not in use.
	 *
	 * \param _u16Base The name on which to base the new name, or an empty string for the default name.
	 * \param _bCopy True to make the name of a copy of _u16Base.
	 * \return Returns the unique name.
	 */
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

	/**
	 * Reads a decimal number within a range.
	 *
	 * \param _u16Text The text to read.
	 * \param _ui32Min The lowest valid value.
	 * \param _ui32Max The highest valid value.
	 * \param _ui32Ret Receives the number.
	 * \return Returns true if the text is a number within the range.
	 */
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

	/**
	 * Shows an error and focuses the field that caused it.
	 *
	 * \param _fField The field that is not valid.
	 * \param _pcError The UTF-8 error message.
	 */
	void CTurboConfigModel::ShowError( LSN_FIELDS _fField, const char * _pcError ) {
		if ( fError ) { fError( _pcError ); }
		iFocus = _fField;
	}

}
