#pragma once

#ifdef __linux__

#include "../Input/LSNControllerManager.h"
#include "../Options/LSNOptions.h"
#include "../Portable/LSNPortableAudioLayouts.h"
#include "../Portable/LSNPortableInputLayouts.h"
#include "../Portable/LSNPortableInputModels.h"
#include "../Portable/LSNPortableEmulator.h"
#include "LSNLinuxGui.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace lsn {

	class CLinuxDialog {
	public :
		CLinuxDialog( Display * _pdDisplay, const CLinuxFont &_fFont );
		~CLinuxDialog();

		enum LSN_TYPE {
			LSN_T_LABEL,
			LSN_T_BUTTON,
			LSN_T_CHECK,
			LSN_T_RADIO,
			LSN_T_COMBO,
			LSN_T_EDIT,
			LSN_T_LIST,
			LSN_T_GROUP,
			LSN_T_TABS,
			LSN_T_TRACK,
			LSN_T_SWATCHES,
		};

		enum LSN_EVENT {
			LSN_E_CLICK,
			LSN_E_CHANGE,
			LSN_E_CHECK,
		};

		struct LSN_CONTROL {
			LSN_TYPE											tType = LSN_T_LABEL;
			int													iId = 0;
			int													iX = 0;
			int													iY = 0;
			int													iW = 0;
			int													iH = 0;
			std::string											sText;
			std::vector<std::string>							vItems;
			std::vector<int>									vColumns;
			int													iSel = -1;
			int													iMax = 100;
			int													iClickX = 0;
			int													iAnchor = -1;
			std::vector<uint8_t>								vMarked;
			std::vector<uint32_t>								vRowColors;
			bool												bMulti = false;
			int													iScroll = 0;
			size_t												sCaret = 0;
			size_t												sMaxLen = 256;
			int													iGroup = 0;
			int													iPage = -1;
			int													iTabs = 0;
			int													iCheckTab = -1;
			bool												bTabChecked = false;
			bool												bChecked = false;
			bool												bEnabled = true;
			bool												bVisible = true;
			bool												bSelectAll = false;
			bool												bHot = false;
			bool												bCenter = false;
			bool												bWrap = false;
		};

		LSN_CONTROL &											Add( LSN_TYPE _tType, int _iId, const LSN_UI_RECT &_rRect, const std::string &_sText = std::string(), int _iPage = -1, int _iTabs = 0 );

		LSN_CONTROL *											Find( int _iId );

		void													Create( Window _wParent, const std::string &_sTitle, int _iW, int _iH );

		int														Run();

		void													End( int _iResult ) {
			m_iResult = _iResult;
			m_bDone = true;
		}

		inline void												Dirty() { m_bDirty = true; }

		inline int												Focus() const { return m_iFocus; }

		void													SetFocus( int _iId, bool _bSelectAll = false );

		void													SetText( int _iId, const std::string &_sText );

		void													SetEnabled( int _iId, bool _bEnabled );

		void													SetVisible( int _iId, bool _bVisible );

		void													SetChecked( int _iId, bool _bChecked );

		void													SetItems( int _iId, const std::vector<std::string> &_vItems, int _iSel );

		uint32_t												Popup( const std::vector<LSN_MENU_ITEM> &_vItems, int _iX, int _iY );

		inline Window											Wnd() const { return m_wWindow; }

		static int												MessageBox( Display * _pdDisplay, Window _wParent, const CLinuxFont &_fFont, const std::string &_sTitle,
			const std::string &_sText, const std::vector<std::string> &_vButtons, const std::function<void ()> &_fAppIdle, const std::function<void ( XEvent & )> &_fOther );

		std::function<void ( int, LSN_EVENT )>					fCommand;
		std::function<bool ( XKeyEvent & )>						fKey;
		std::function<void ( int )>								fMouseDown;
		std::function<void ( int, int, int )>					fContext;
		std::function<void ()>									fIdle;
		std::function<void ()>									fAppIdle;
		std::function<void ( XEvent & )>						fOther;
		std::function<void ()>									fClose;
		int														iDefault = 0;
		int														iCancel = 0;

	protected :
		Display *												m_pdDisplay;
		const CLinuxFont &										m_fFont;
		Window													m_wWindow = 0;
		Window													m_wParent = 0;
		Pixmap													m_pBack = 0;
		GC														m_gcGc = nullptr;
		Atom													m_aDelete = 0;
		int														m_iW = 1;
		int														m_iH = 1;
		std::vector<std::unique_ptr<LSN_CONTROL>>				m_vControls;
		int														m_iFocus = 0;
		int														m_iPressed = 0;
		int														m_iDragTrack = 0;
		int														m_iResult = 0;
		bool													m_bDirty = true;
		bool													m_bDone = false;
		static std::vector<CLinuxDialog *>						s_vOpen;

		bool													Visible( const LSN_CONTROL &_cControl );

		LSN_CONTROL *											Hit( int _iX, int _iY );

		void													Draw();

		void													DrawControl( const LSN_CONTROL &_cControl );

		void													DrawText( int _iX, int _iY, int _iW, int _iH, const std::string &_sText, uint32_t _ui32Color, bool _bCenter );

		void													Frame( int _iX, int _iY, int _iW, int _iH, uint32_t _ui32Fill, uint32_t _ui32Border );

		std::vector<XRectangle>									TabRects( const LSN_CONTROL &_cControl );

		int														TabsBottom( const LSN_CONTROL &_cControl );

		void													HandleEvent( XEvent &_eEvent );

		void													Press( const XButtonEvent &_beEvent );

		void													Release( const XButtonEvent &_beEvent );

		void													TrackTo( LSN_CONTROL &_cControl, int _iX );

		void													OnKeyPress( XKeyEvent &_keEvent );

		void													EditKey( LSN_CONTROL &_cControl, XKeyEvent &_keEvent );

		void													OpenCombo( LSN_CONTROL &_cControl );

		void													Notify( int _iId, LSN_EVENT _eEvent );

		void													Route( XEvent &_eEvent );

		int														ListRowH() const { return m_fFont.Height() + 4; }
	};

	class CLinuxInputDialogs {
	public :
		struct LSN_CONTEXT {
			Display *											pdDisplay = nullptr;
			Window												wParent = 0;
			const CLinuxFont *									pfFont = nullptr;
			CControllerManager *								pcmManager = nullptr;
			CTurboPatterns *									ptpPatterns = nullptr;
			std::function<void ()>								fAppIdle;
			std::function<void ( XEvent & )>					fOther;
			std::function<std::string ( const std::string & )>	fSaveWav;
			std::function<std::string ( const std::string &, const std::string &, const std::string &, const std::string & )>
																fOpenFile;
			std::function<std::string ( const std::string &, const std::string &, const std::string &, const std::string &, const std::string & )>
																fSaveFile;
			std::function<std::string ( const std::string &, const std::string & )>
																fPickFolder;
		};

		static bool												ShowInput( const LSN_CONTEXT &_cContext, LSN_INPUT_OPTIONS &_ioGlobal, LSN_INPUT_OPTIONS &_ioGame );

		static bool												ShowControllerSetup( const LSN_CONTEXT &_cContext, Window _wParent, LSN_INPUT_OPTIONS &_ioOptions, size_t _sPlayer );

		static void												ShowTurboConfig( const LSN_CONTEXT &_cContext, Window _wParent, const std::u16string &_u16Select );

		static bool												ShowAudio( const LSN_CONTEXT &_cContext, LSN_OPTIONS &_oOptions, double _dApuHz );

		static void												ShowPatch( const LSN_CONTEXT &_cContext, LSN_OPTIONS &_oOptions );

		static bool												ShowVideo( const LSN_CONTEXT &_cContext, CPortableEmulator &_peEmu );
	};

}

#endif
