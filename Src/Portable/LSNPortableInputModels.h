#pragma once

#include "../LSNLSpiroNes.h"
#include "../Input/LSNControllerListener.h"
#include "../Input/LSNTurboPattern.h"
#include "../Options/LSNOptions.h"
#include "../Peripherals/LSNPeripheralBase.h"

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace lsn {

	struct LSN_UI_CHOICE {
		std::string												sText;
		int64_t													i64Value = 0;
	};

	class CInputPageModel {
	public :
		void													Init( LSN_INPUT_OPTIONS * _pioOptions );

		inline LSN_INPUT_OPTIONS &								Options() { return m_ioTmp; }

		void													Save();

		std::vector<LSN_UI_CHOICE>								ConsoleChoices() const;

		std::vector<LSN_UI_CHOICE>								PlayerChoices( size_t _sPlayer ) const;

		std::vector<LSN_UI_CHOICE>								ExpansionChoices() const;

		inline bool												IsFamicom() const { return m_ioTmp.ui8ConsoleType == LSN_CT_FAMICOM; }

		inline bool												ShowFourScore() const { return !IsFamicom(); }

		inline bool												ShowExpansion() const { return IsFamicom(); }

		bool													ShowPlayers34() const;

		inline bool												ConfigureEnabled( size_t _sPlayer ) const { return m_ioTmp.ui8Player[_sPlayer&3] != LSN_CT_NONE; }

		inline bool												ExpansionConfigureEnabled() const { return m_ioTmp.ui8Expansion != LSN_CT_NONE; }

		void													SetConsole( uint8_t _ui8Type );

		void													SetPlayer( size_t _sPlayer, uint8_t _ui8Type );

		void													SetExpansion( uint8_t _ui8Type );

		void													SetFourScore( bool _bUse );

		void													Normalize();

		static int												IndexOf( const std::vector<LSN_UI_CHOICE> &_vChoices, int64_t _i64Value );

	protected :
		LSN_INPUT_OPTIONS										m_ioTmp;
		LSN_INPUT_OPTIONS *										m_pioTarget = nullptr;
	};

	class CStdControllerModel : public CControllerListener {
	public :
		enum LSN_PRESETS : int32_t {
			LSN_P_WASD_OP_L_,
			LSN_P_WASD_UI_JK,
			LSN_P_ARROW_KEYS_QW_AS,
			LSN_P_HORI_SWITCH_Y_B_LAYOUT,
			LSN_P_HORI_SWITCH_B_A_LAYOUT,
			LSN_P_TOTAL,
		};

		void													Init( LSN_INPUT_OPTIONS * _pioOptions, size_t _sPlayer, size_t _sConfig, std::function<std::vector<CUsbControllerBase *> ()> _fControllers );

		void													Save( LSN_INPUT_OPTIONS &_ioOptions ) const;

		std::string												ButtonText( size_t _sIdx ) const;

		inline bool												IsListening() const { return m_bListening; }

		inline size_t											ListeningIndex() const { return m_sListeningIdx; }

		void													ButtonClicked( size_t _sIdx );

		void													KeyPressed( uint32_t _ui32NativeKey );

		void													Cancel();

		bool													PollCapture();

		void													ClearAll();

		void													QuickSet( bool _bTurbo );

		int32_t													MatchingPreset() const;

		void													ApplyPreset( int32_t _i32Preset );

		inline bool												TurboEnabled( size_t _sButton ) const {
			return (m_ieTurbo[_sButton&7].dtType == LSN_INPUT_EVENT::LSN_DT_KEYBOARD && m_ieTurbo[_sButton&7].HasKey()) || m_ieTurbo[_sButton&7].dtType == LSN_INPUT_EVENT::LSN_DT_USB_CONTROLLER;
		}

		std::vector<LSN_UI_CHOICE>								TurboChoices( size_t _sButton, const CTurboPatterns &_tpPatterns, int &_iSelected );

		void													SetTurboChoice( size_t _sButton, int64_t _i64Value, const CTurboPatterns &_tpPatterns );

		void													StopControllers();

		std::u16string											FirstTurboPattern() const {
			for ( const auto & u16This : m_u16TurboPatterns ) {
				if ( u16This.size() ) { return u16This; }
			}
			return std::u16string();
		}

		virtual void											OnInput( CUsbControllerBase * _pucbController, const CUsbControllerBase::LSN_INPUT_EVENT &_ieEvent ) override;

		static std::string										KeyName( uint16_t _ui16Key );

		static std::string										EventText( const LSN_INPUT_EVENT &_ieEvent );

		static std::vector<LSN_UI_CHOICE>						PresetChoices();

		static std::function<std::string ( uint32_t )>			m_fKeyName;

	protected :
		LSN_INPUT_EVENT											m_ieMain[IPeripheralBase::LSN_B_TOTAL];
		LSN_INPUT_EVENT											m_ieTurbo[IPeripheralBase::LSN_B_TOTAL];
		std::u16string											m_u16TurboPatterns[IPeripheralBase::LSN_B_TOTAL];
		std::function<std::vector<CUsbControllerBase *> ()>		m_fControllers;
		std::vector<CUsbControllerBase *>						m_vListening;
		std::mutex												m_mCapture;
		CUsbControllerBase *									m_pucbCaptured = nullptr;
		CUsbControllerBase::LSN_INPUT_EVENT						m_ieCaptured = {};
		size_t													m_sPlayer = 0;
		size_t													m_sConfig = 0;
		size_t													m_sListeningIdx = 0;
		size_t													m_sAutoStart = 0;
		size_t													m_sAutoEnd = 0;
		bool													m_bListening = false;
		bool													m_bAutoSet = false;
		bool													m_bManualListen = false;
		static LSN_INPUT_EVENT									m_ieNormalPresets[LSN_P_TOTAL][IPeripheralBase::LSN_B_TOTAL];
		static LSN_INPUT_EVENT									m_ieTurboPresets[LSN_P_TOTAL][IPeripheralBase::LSN_B_TOTAL];

		void													BeginListening( size_t _sIdx );

		void													StopListening();

		void													NextAutoSet();

		LSN_INPUT_EVENT &										Event( size_t _sIdx ) { return _sIdx < 8 ? m_ieMain[_sIdx] : m_ieTurbo[_sIdx&7]; }

		const LSN_INPUT_EVENT &									Event( size_t _sIdx ) const { return _sIdx < 8 ? m_ieMain[_sIdx] : m_ieTurbo[_sIdx&7]; }

		static void												CreatePresets();

		static bool												SameEvent( const LSN_INPUT_EVENT &_ieLeft, const LSN_INPUT_EVENT &_ieRight );
	};

	class CControllerSetupModel {
	public :
		void													Init( LSN_INPUT_OPTIONS * _pioOptions, size_t _sPlayer, std::function<std::vector<CUsbControllerBase *> ()> _fControllers );

		void													Save();

		void													StopControllers();

		inline CStdControllerModel &							Page( size_t _sIdx ) { return m_scmPages[_sIdx&7]; }

		std::string												sSpeed;

	protected :
		CStdControllerModel										m_scmPages[IPeripheralBase::LSN_IS_INPUT_SETS];
		LSN_INPUT_OPTIONS *										m_pioOptions = nullptr;
	};

	class CTurboConfigModel {
	public :
		enum LSN_ANSWER {
			LSN_A_YES,
			LSN_A_NO,
			LSN_A_CANCEL,
		};

		void													Init( CTurboPatterns * _ptpPatterns, const std::u16string &_u16Select );

		std::vector<std::string>								ListItems() const;

		int														ListSelection() const;

		inline bool												CheckState( size_t _sIdx ) const { return m_tpCurrent.State( uint32_t( _sIdx ) ); }

		inline bool												CheckEnabled( size_t _sIdx ) const { return _sIdx < m_tpCurrent.Length(); }

		inline bool												RestartEnabled() const { return bLoop; }

		inline bool												HoldEnabled() const { return !bLoop; }

		bool													DeleteEnabled() const;

		std::string												InfoText() const;

		void													CheckClicked( size_t _sIdx, bool _bChecked );

		void													StatesEdited();

		void													LengthEdited();

		void													SetAll( uint64_t _ui64Bits );

		bool													Save();

		void													New();

		void													Duplicate();

		void													Delete();

		void													SelectPreset( int _iIdx );

		bool													ResolveUnsaved();

		std::u16string											sName;
		std::u16string											sStates;
		std::u16string											sLength;
		std::u16string											sFps;
		bool													bLoop = true;
		bool													bRestart = false;
		bool													bHold = false;
		bool													bGlobal = true;
		int														iFocus = -1;
		std::function<LSN_ANSWER ( const std::string & )>		fAskYesNoCancel;
		std::function<bool ( const std::string & )>				fAskYesNo;
		std::function<void ( const std::string & )>				fError;

		enum LSN_FIELDS {
			LSN_F_NONE = -1,
			LSN_F_NAME,
			LSN_F_STATES,
			LSN_F_LENGTH,
			LSN_F_FPS,
		};

	protected :
		CTurboPatterns *										m_ptpPatterns = nullptr;
		LSN_TURBO_PLAYBACK										m_tpCurrent;
		LSN_TURBO_PLAYBACK										m_tpBaseline;
		std::u16string											m_u16Editing;
		std::u16string											m_u16BaselineName;
		std::u16string											m_u16ListSelect;

		void													ShowPattern( const std::u16string &_u16Editing, const std::u16string &_u16Name, const LSN_TURBO_PLAYBACK &_tpPlayback );

		bool													ReadPattern( LSN_TURBO_PATTERN &_tpPattern, bool _bShowErrors );

		bool													IsDirty();

		void													UpdateStates( bool _bStatesEdit, bool _bLengthEdit );

		std::u16string											UniqueName( const std::u16string &_u16Base, bool _bCopy ) const;

		static bool												ReadNumber( const std::u16string &_u16Text, uint32_t _ui32Min, uint32_t _ui32Max, uint32_t &_ui32Ret );

		void													ShowError( LSN_FIELDS _fField, const char * _pcError );
	};

	std::string													PortableUtf8( const std::u16string &_u16Text );

	std::u16string												PortableU16( const std::string &_sText );

}
