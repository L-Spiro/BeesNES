#ifdef __linux__

#include "../Portable/LSNPortableCheatsModel.h"
#include "../Portable/LSNPortableStrings.h"
#include "LSNLinuxDialogs.h"

#include <X11/keysym.h>

#include <algorithm>
#include <format>
#include <string>
#include <vector>

namespace lsn {

	namespace {

		/** The IDs of the controls and context-menu items of the Cheats dialogs. */
		enum LSN_CHEAT_IDS : int {
			LSN_CT_IMPORT										= 1,	/**< The Import button. */
			LSN_CT_EXPORT,												/**< The Export Selected button. */
			LSN_CT_ADD,													/**< The Add button. */
			LSN_CT_DELETE,												/**< The Delete button. */
			LSN_CT_EDIT,												/**< The Edit button. */
			LSN_CT_DUPLICATE,											/**< The Duplicate button. */
			LSN_CT_FILTER,												/**< The Filter field. */
			LSN_CT_SEARCH,												/**< The Search field. */
			LSN_CT_TREE,												/**< The tree of games and cheats. */
			LSN_CT_CODES,												/**< The codes of the selection. */
			LSN_CT_NOTES,												/**< The notes of the selection. */
			LSN_CT_ACTIVATE,											/**< The Activate/Deactivate button. */
			LSN_CT_ACTIVATE_WITH_HOTKEY,								/**< The Activate With Hotkey button. */
			LSN_CT_OK,													/**< The OK button. */
			LSN_CT_CANCEL,												/**< The Cancel button. */
			LSN_CT_CLEAR_HOTKEYS,										/**< Clear Hotkeys (context menu). */
			LSN_CT_DISABLE_ALL,											/**< Disable All Cheats (context menu). */
			LSN_CT_REVEAL_ENABLED,										/**< Reveal Enabled Cheats (context menu). */
			LSN_CT_SELECT_ENABLED,										/**< Select Enabled Cheats (context menu). */
			LSN_CT_EXPAND_SELECTED,										/**< Expand Selected (context menu). */
			LSN_CT_EXPAND_ALL,											/**< Expand All (context menu). */
			LSN_CT_COLLAPSE_SELECTED,									/**< Collapse Selected (context menu). */
			LSN_CT_COLLAPSE_ALL,										/**< Collapse All (context menu). */

			LSN_CE_TITLE										= 100,	/**< The Title field of the edit dialog. */
			LSN_CE_NOTES,												/**< The Description field of the edit dialog. */
			LSN_CE_GAME_GENIE,											/**< The Game Genie codes of the edit dialog. */
			LSN_CE_RAW,													/**< The AAAA:VV:CC codes of the edit dialog. */
			LSN_CE_ENABLED,												/**< The Enabled check box of the edit dialog. */
			LSN_CE_TOGGLE,												/**< The Toggle radio button of the edit dialog. */
			LSN_CE_ENABLE_DISABLE,										/**< The Enable/Disable radio button of the edit dialog. */
			LSN_CE_KEY1_LABEL,											/**< The label of the first key of the edit dialog. */
			LSN_CE_KEY1,												/**< The Toggle/Enable key button of the edit dialog. */
			LSN_CE_KEY2_LABEL,											/**< The label of the Disable key of the edit dialog. */
			LSN_CE_KEY2,												/**< The Disable key button of the edit dialog. */
			LSN_CE_CLEAR,												/**< The Clear Hotkeys button of the edit dialog. */
			LSN_CE_OK,													/**< The OK button of the edit dialog. */
			LSN_CE_CANCEL,												/**< The Cancel button of the edit dialog. */
		};

		/** The color of the rows of custom cheats (0xRRGGBBAA, as on Windows). */
		constexpr uint32_t										LSN_CUSTOM_COLOR = 0xB4C8FF5F;

		/**
		 * Converts a localized string that uses Windows line breaks for display.
		 *
		 * \param _pcText The UTF-8 string.
		 * \return Returns the string with "\n" line breaks.
		 */
		std::string												Localized( const char * _pcText ) {
			return CCheatsModel::Lines( _pcText ? _pcText : "" );
		}

		/**
		 * Shows a message box over a window.
		 *
		 * \param _cContext The application context.
		 * \param _wParent The parent window.
		 * \param _sTitle The UTF-8 title.
		 * \param _sText The UTF-8 message.
		 */
		void													ShowMessage( const CLinuxInputDialogs::LSN_CONTEXT &_cContext, Window _wParent, const std::string &_sTitle, const std::string &_sText ) {
			CLinuxDialog::MessageBox( _cContext.pdDisplay, _wParent, (*_cContext.pfFont), _sTitle, CCheatsModel::Lines( _sText ), { CPortableStrings::m_pcOk },
				_cContext.fAppIdle, _cContext.fOther );
		}

		/**
		 * Asks a Yes/No question over a window.
		 *
		 * \param _cContext The application context.
		 * \param _wParent The parent window.
		 * \param _sTitle The UTF-8 title.
		 * \param _sText The UTF-8 question.
		 * \return Returns true if Yes was pressed.
		 */
		bool													AskYesNo( const CLinuxInputDialogs::LSN_CONTEXT &_cContext, Window _wParent, const std::string &_sTitle, const std::string &_sText ) {
			return CLinuxDialog::MessageBox( _cContext.pdDisplay, _wParent, (*_cContext.pfFont), _sTitle, CCheatsModel::Lines( _sText ),
				{ CPortableStrings::m_pcYes, CPortableStrings::m_pcNo }, _cContext.fAppIdle, _cContext.fOther ) == 0;
		}

		/**
		 * Determines whether a key is only a modifier (which cannot be a hotkey by itself).
		 *
		 * \param _ksKey The key.
		 * \return Returns true for Shift, Control, Alt, Meta, Super, Hyper, Caps Lock, and the other modifier keys.
		 */
		bool													OnlyModifier( KeySym _ksKey ) {
			switch ( _ksKey ) {
				case XK_Shift_L : {}			LSN_FALLTHROUGH
				case XK_Shift_R : {}			LSN_FALLTHROUGH
				case XK_Control_L : {}			LSN_FALLTHROUGH
				case XK_Control_R : {}			LSN_FALLTHROUGH
				case XK_Alt_L : {}				LSN_FALLTHROUGH
				case XK_Alt_R : {}				LSN_FALLTHROUGH
				case XK_Meta_L : {}				LSN_FALLTHROUGH
				case XK_Meta_R : {}				LSN_FALLTHROUGH
				case XK_Super_L : {}			LSN_FALLTHROUGH
				case XK_Super_R : {}			LSN_FALLTHROUGH
				case XK_Hyper_L : {}			LSN_FALLTHROUGH
				case XK_Hyper_R : {}			LSN_FALLTHROUGH
				case XK_Caps_Lock : {}			LSN_FALLTHROUGH
				case XK_Shift_Lock : {}			LSN_FALLTHROUGH
				case XK_ISO_Level3_Shift : {}	LSN_FALLTHROUGH
				case XK_ISO_Level5_Shift : {}	LSN_FALLTHROUGH
				case XK_Mode_switch : { return true; }
				default : { return false; }
			}
		}

		/**
		 * Gets the width of a button that fits its text.
		 *
		 * \param _fFont The font.
		 * \param _pcText The UTF-8 text.
		 * \param _iMin The smallest width.
		 * \return Returns the width.
		 */
		int														ButtonW( const CLinuxFont &_fFont, const char * _pcText, int _iMin ) {
			return std::max( _fFont.TextWidth( _pcText ) + 24, _iMin );
		}

		/**
		 * Shows the Add/Edit/Duplicate Cheat and Activate With Hotkey dialog.
		 *
		 * \param _cContext The application context.
		 * \param _wParent The parent window.
		 * \param _cemModel The model of the dialog.  Holds the result if true is returned.
		 * \return Returns true if the dialog was closed with OK.
		 */
		bool													EditCheat( const CLinuxInputDialogs::LSN_CONTEXT &_cContext, Window _wParent, CCheatEditModel &_cemModel ) {
			const CLinuxFont & fFont = (*_cContext.pfFont);
			const int iM = CPortableInputLayouts::LSN_M;
			const int iCtrl = CPortableInputLayouts::LSN_CTRL;
			const int iLabelH = CPortableInputLayouts::LSN_LABEL;
			const int iTitle = CPortableInputLayouts::LSN_TITLE;
			const int iBtnW = CPortableInputLayouts::LSN_BUTTON_W;
			_cemModel.Begin();
			CLinuxDialog dDlg( _cContext.pdDisplay, fFont );
			const int iW = 620;
			const int iInX = iM * 2;
			const int iInW = iW - iM * 4;
			const int iLabelW = std::max( fFont.TextWidth( CPortableStrings::m_pcCheatTitleLabel ) + 8, 90 );
			int iY = iM + iTitle;
			auto & cCheatGroup = dDlg.Add( CLinuxDialog::LSN_T_GROUP, 0, { iM, iM, iW - iM * 2, 1 }, CPortableStrings::m_pcCheatsTitle );
			dDlg.Add( CLinuxDialog::LSN_T_LABEL, 0, { iInX, iY + 4, iLabelW, iLabelH }, CPortableStrings::m_pcCheatTitleLabel );
			auto & cTitle = dDlg.Add( CLinuxDialog::LSN_T_EDIT, LSN_CE_TITLE, { iInX + iLabelW, iY, iInW - iLabelW, iCtrl }, _cemModel.TitleText() );
			cTitle.Anchor( 0.0f, 0.0f, 1.0f, 0.0f );
			cTitle.sMaxLen = 4096;
			iY += iCtrl + iM;
			dDlg.Add( CLinuxDialog::LSN_T_LABEL, 0, { iInX, iY, iInW, iLabelH }, CPortableStrings::m_pcCheatDescriptionLabel ).Anchor( 0.0f, 0.0f, 1.0f, 0.0f );
			iY += iLabelH + 4;
			auto & cNotes = dDlg.Add( CLinuxDialog::LSN_T_EDIT, LSN_CE_NOTES, { iInX, iY, iInW, 90 }, CCheatsModel::Lines( _cemModel.NotesText() ) );
			cNotes.bMultiLine = true;
			cNotes.sMaxLen = 65536;
			cNotes.Anchor( 0.0f, 0.0f, 1.0f, 1.0f );
			iY += 90 + iM;
			const int iCodeW = (iInW - iM) / 2;
			dDlg.Add( CLinuxDialog::LSN_T_LABEL, 0, { iInX, iY, iCodeW, iLabelH }, CPortableStrings::m_pcCheatGameGenie ).Anchor( 0.0f, 1.0f, 0.5f, 1.0f );
			dDlg.Add( CLinuxDialog::LSN_T_LABEL, 0, { iInX + iCodeW + iM, iY, iCodeW, iLabelH }, CPortableStrings::m_pcCheatRawFormat ).Anchor( 0.5f, 1.0f, 1.0f, 1.0f );
			iY += iLabelH + 4;
			auto & cGameGenie = dDlg.Add( CLinuxDialog::LSN_T_EDIT, LSN_CE_GAME_GENIE, { iInX, iY, iCodeW, 120 }, CCheatsModel::Lines( _cemModel.GameGenieText() ) );
			cGameGenie.bMultiLine = true;
			cGameGenie.sMaxLen = 65536;
			cGameGenie.Anchor( 0.0f, 1.0f, 0.5f, 1.0f );
			auto & cRaw = dDlg.Add( CLinuxDialog::LSN_T_EDIT, LSN_CE_RAW, { iInX + iCodeW + iM, iY, iCodeW, 120 }, CCheatsModel::Lines( _cemModel.RawText() ) );
			cRaw.bMultiLine = true;
			cRaw.sMaxLen = 65536;
			cRaw.Anchor( 0.5f, 1.0f, 1.0f, 1.0f );
			iY += 120 + 4;
			const std::string sHint = Localized( CPortableStrings::m_pcCheatEditHint );
			const int iHintH = std::max( int( CLinuxDialog::WrapText( fFont, sHint, iInW ).size() ), 1 ) * fFont.Height() + 2;
			auto & cHint = dDlg.Add( CLinuxDialog::LSN_T_LABEL, 0, { iInX, iY, iInW, iHintH }, sHint );
			cHint.bWrap = true;
			cHint.Anchor( 0.0f, 1.0f, 1.0f, 1.0f );
			iY += iHintH + 6;
			auto & cEnabled = dDlg.Add( CLinuxDialog::LSN_T_CHECK, LSN_CE_ENABLED, { iInX, iY, iInW, iCtrl }, CPortableStrings::m_pcCheatEnabled );
			cEnabled.bChecked = _cemModel.acActive.bEnabled;
			cEnabled.Anchor( 0.0f, 1.0f, 0.0f, 1.0f );
			iY += iCtrl + iM;
			cCheatGroup.iH = iY - iM;
			cCheatGroup.Anchor( 0.0f, 0.0f, 1.0f, 1.0f );

			const int iHotkeyY = iY + 4;
			iY = iHotkeyY + iTitle;
			auto & cHotkeyGroup = dDlg.Add( CLinuxDialog::LSN_T_GROUP, 0, { iM, iHotkeyY, iW - iM * 2, 1 }, CPortableStrings::m_pcCheatHotkeysGroup );
			const int iToggleW = fFont.TextWidth( CPortableStrings::m_pcCheatToggle ) + 30;
			auto & cToggle = dDlg.Add( CLinuxDialog::LSN_T_RADIO, LSN_CE_TOGGLE, { iInX, iY, iToggleW, iCtrl }, CPortableStrings::m_pcCheatToggle );
			cToggle.iGroup = 1;
			cToggle.Anchor( 0.0f, 1.0f, 0.0f, 1.0f );
			auto & cEnableDisable = dDlg.Add( CLinuxDialog::LSN_T_RADIO, LSN_CE_ENABLE_DISABLE, { iInX + iToggleW + iM, iY, fFont.TextWidth( CPortableStrings::m_pcCheatEnableDisable ) + 30, iCtrl },
				CPortableStrings::m_pcCheatEnableDisable );
			cEnableDisable.iGroup = 1;
			cEnableDisable.Anchor( 0.0f, 1.0f, 0.0f, 1.0f );
			const int iClearW = ButtonW( fFont, CPortableStrings::m_pcCheatClearHotkeys, 140 );
			dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_CE_CLEAR, { iInX + iInW - iClearW, iY, iClearW, iCtrl }, CPortableStrings::m_pcCheatClearHotkeys ).Anchor( 1.0f, 1.0f, 1.0f, 1.0f );
			iY += iCtrl + iM;
			const int iKeyLabelW = std::max( { fFont.TextWidth( CPortableStrings::m_pcCheatDisableKey ), fFont.TextWidth( _cemModel.Key1Label() ), 90 } ) + 8;
			const int iKeyW = (iInW - iM * 2) / 2 - iKeyLabelW;
			dDlg.Add( CLinuxDialog::LSN_T_LABEL, LSN_CE_KEY1_LABEL, { iInX, iY + 4, iKeyLabelW, iLabelH }, _cemModel.Key1Label() ).Anchor( 0.0f, 1.0f, 0.0f, 1.0f );
			dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_CE_KEY1, { iInX + iKeyLabelW, iY, iKeyW, iCtrl } ).Anchor( 0.0f, 1.0f, 0.5f, 1.0f );
			const int iKey2X = iInX + iKeyLabelW + iKeyW + iM * 2;
			dDlg.Add( CLinuxDialog::LSN_T_LABEL, LSN_CE_KEY2_LABEL, { iKey2X, iY + 4, iKeyLabelW, iLabelH }, CPortableStrings::m_pcCheatDisableKey ).Anchor( 0.5f, 1.0f, 0.5f, 1.0f );
			dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_CE_KEY2, { iKey2X + iKeyLabelW, iY, iKeyW, iCtrl } ).Anchor( 0.5f, 1.0f, 1.0f, 1.0f );
			iY += iCtrl + iM;
			cHotkeyGroup.iH = iY - iHotkeyY;
			cHotkeyGroup.Anchor( 0.0f, 1.0f, 1.0f, 1.0f );

			iY += 4;
			dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_CE_OK, { iW - iM - iBtnW * 2 - iM, iY, iBtnW, iCtrl }, CPortableStrings::m_pcOk ).Anchor( 1.0f, 1.0f, 1.0f, 1.0f );
			dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_CE_CANCEL, { iW - iM - iBtnW, iY, iBtnW, iCtrl }, CPortableStrings::m_pcCancel ).Anchor( 1.0f, 1.0f, 1.0f, 1.0f );
			const int iH = iY + iCtrl + iM;
			dDlg.iDefault = LSN_CE_OK;
			dDlg.iCancel = LSN_CE_CANCEL;
			if ( _cemModel.bReadOnlyContent ) {
				for ( int iId : { int( LSN_CE_TITLE ), int( LSN_CE_NOTES ), int( LSN_CE_GAME_GENIE ), int( LSN_CE_RAW ) } ) {
					if ( auto * pcEdit = dDlg.Find( iId ) ) { pcEdit->bReadOnly = true; }
				}
			}

			int iListening = 0;
			bool bOk = false;
			auto aUpdateHotkeys = [&]() {
				const bool bToggle = _cemModel.ToggleMode();
				dDlg.SetChecked( LSN_CE_TOGGLE, bToggle );
				dDlg.SetChecked( LSN_CE_ENABLE_DISABLE, !bToggle );
				dDlg.SetText( LSN_CE_KEY1_LABEL, _cemModel.Key1Label() );
				dDlg.SetText( LSN_CE_KEY1, (iListening == 1) ? std::string( CPortableStrings::m_pcCheatPressAKey ) : _cemModel.KeyButtonText( 1 ) );
				dDlg.SetText( LSN_CE_KEY2, (iListening == 2) ? std::string( CPortableStrings::m_pcCheatPressAKey ) : _cemModel.KeyButtonText( 2 ) );
				if ( auto * pcKey = dDlg.Find( LSN_CE_KEY1 ) ) { pcKey->bHot = iListening == 1; }
				if ( auto * pcKey = dDlg.Find( LSN_CE_KEY2 ) ) { pcKey->bHot = iListening == 2; }
				dDlg.SetVisible( LSN_CE_KEY2, !bToggle );
				dDlg.SetVisible( LSN_CE_KEY2_LABEL, !bToggle );
				dDlg.SetEnabled( LSN_CE_CLEAR, _cemModel.HasKeys() );
				dDlg.Dirty();
			};
			auto aText = [&]( int _iId ) {
				const auto * pcCtrl = dDlg.Find( _iId );
				return pcCtrl ? pcCtrl->sText : std::string();
			};
			dDlg.fAppIdle = _cContext.fAppIdle;
			dDlg.fOther = _cContext.fOther;
			dDlg.fClose = [&]() { dDlg.End( 0 ); };
			dDlg.fKey = [&]( XKeyEvent &_keEvent ) {
				if ( !iListening ) { return false; }
				const KeySym ksKey = ::XLookupKeysym( &_keEvent, 0 );
				if ( OnlyModifier( ksKey ) ) { return true; }
				const int iKey = iListening;
				iListening = 0;
				if ( ksKey != XK_Escape ) {
					CCheatManager::LSN_CHEAT_KEY kKey;
					kKey.ui32Code = uint32_t( _keEvent.keycode ) + 1;
					kKey.ui8Modifiers = CLinuxInputDialogs::CheatModifiers( _keEvent.state );
					const std::string sError = _cemModel.SetKey( iKey, kKey );
					if ( sError.size() ) {
						aUpdateHotkeys();
						ShowMessage( _cContext, dDlg.Wnd(), CPortableStrings::m_pcError, sError );
						return true;
					}
				}
				aUpdateHotkeys();
				return true;
			};
			dDlg.fMouseDown = [&]( int _iId ) {
				if ( !iListening ) { return; }
				if ( _iId != ((iListening == 2) ? LSN_CE_KEY2 : LSN_CE_KEY1) ) {
					iListening = 0;
					aUpdateHotkeys();
				}
			};
			dDlg.fCommand = [&]( int _iId, CLinuxDialog::LSN_EVENT _eEvent ) {
				switch ( _iId ) {
					case LSN_CE_GAME_GENIE : {}				LSN_FALLTHROUGH
					case LSN_CE_RAW : {
						if ( _eEvent != CLinuxDialog::LSN_E_CHANGE ) { break; }
						const bool bFromGameGenie = _iId == LSN_CE_GAME_GENIE;
						const int iDst = bFromGameGenie ? LSN_CE_RAW : LSN_CE_GAME_GENIE;
						const std::string sDst = aText( iDst );
						const std::string sNew = CCheatEditModel::SyncCodes( aText( _iId ), sDst, bFromGameGenie );
						if ( sNew != sDst ) { dDlg.SetText( iDst, sNew ); }
						break;
					}
					case LSN_CE_TOGGLE : {}					LSN_FALLTHROUGH
					case LSN_CE_ENABLE_DISABLE : {
						_cemModel.SetToggleMode( _iId == LSN_CE_TOGGLE );
						aUpdateHotkeys();
						break;
					}
					case LSN_CE_KEY1 : {}					LSN_FALLTHROUGH
					case LSN_CE_KEY2 : {
						if ( iListening == 0 ) {
							iListening = (_iId == LSN_CE_KEY1) ? 1 : 2;
							aUpdateHotkeys();
						}
						break;
					}
					case LSN_CE_CLEAR : {
						iListening = 0;
						_cemModel.ClearKeys();
						aUpdateHotkeys();
						break;
					}
					case LSN_CE_OK : {
						iListening = 0;
						CCheatEditModel::LSN_FIELDS fFocus = CCheatEditModel::LSN_F_NONE;
						const auto * pcEnabled = dDlg.Find( LSN_CE_ENABLED );
						const std::string sError = _cemModel.Apply( aText( LSN_CE_TITLE ), aText( LSN_CE_NOTES ), aText( LSN_CE_GAME_GENIE ), aText( LSN_CE_RAW ),
							pcEnabled && pcEnabled->bChecked, fFocus );
						if ( sError.size() ) {
							aUpdateHotkeys();
							ShowMessage( _cContext, dDlg.Wnd(), CPortableStrings::m_pcError, sError );
							switch ( fFocus ) {
								case CCheatEditModel::LSN_F_TITLE : { dDlg.SetFocus( LSN_CE_TITLE, true ); break; }
								case CCheatEditModel::LSN_F_RAW : { dDlg.SetFocus( LSN_CE_RAW ); break; }
								case CCheatEditModel::LSN_F_KEY2 : { dDlg.SetFocus( LSN_CE_KEY2 ); break; }
								default : {}
							}
							break;
						}
						bOk = true;
						dDlg.End( 1 );
						break;
					}
					case LSN_CE_CANCEL : {
						dDlg.End( 0 );
						break;
					}
					default : {}
				}
			};
			aUpdateHotkeys();
			dDlg.SetFocus( LSN_CE_TITLE );
			dDlg.Create( _wParent, _cemModel.sTitle, iW, iH, true );
			dDlg.Run();
			return bOk;
		}

	}

	/**
	 * Shows the Cheats dialog.
	 *
	 * \param _cContext The application context.
	 * \param _cmManager The cheat manager.
	 */
	void CLinuxInputDialogs::ShowCheats( const LSN_CONTEXT &_cContext, CCheatManager &_cmManager ) {
		const CLinuxFont & fFont = (*_cContext.pfFont);
		const int iM = CPortableInputLayouts::LSN_M;
		const int iCtrl = CPortableInputLayouts::LSN_CTRL;
		const int iTitle = CPortableInputLayouts::LSN_TITLE;
		const int iBtnW = CPortableInputLayouts::LSN_BUTTON_W;
		CLinuxDialog dDlg( _cContext.pdDisplay, fFont );
		CCheatsModel cmModel;
		const int iW = 960;
		const int iH = 600;
		const int iRightW = 330;

		int iX = iM;
		const int iToolY = iM;
		const struct {
			const char *										pcText;
			int													iId;
			int													iMinW;
			int													iGapAfter;
		} sTools[] = {
			{ CPortableStrings::m_pcCheatImport, LSN_CT_IMPORT, 80, 4 },
			{ CPortableStrings::m_pcCheatExportSelected, LSN_CT_EXPORT, 130, 16 },
			{ CPortableStrings::m_pcCheatAdd, LSN_CT_ADD, 70, 4 },
			{ CPortableStrings::m_pcCheatDelete, LSN_CT_DELETE, 76, 16 },
			{ CPortableStrings::m_pcCheatEdit, LSN_CT_EDIT, 70, 4 },
			{ CPortableStrings::m_pcCheatDuplicate, LSN_CT_DUPLICATE, 92, 16 },
		};
		for ( const auto & tThis : sTools ) {
			const int iThisW = ButtonW( fFont, tThis.pcText, tThis.iMinW );
			dDlg.Add( CLinuxDialog::LSN_T_BUTTON, tThis.iId, { iX, iToolY, iThisW, iCtrl }, tThis.pcText );
			iX += iThisW + tThis.iGapAfter;
		}
		const int iFieldW = (iW - iM - iX - 8) / 2;
		auto & cFilter = dDlg.Add( CLinuxDialog::LSN_T_EDIT, LSN_CT_FILTER, { iX, iToolY, iFieldW, iCtrl } );
		cFilter.sCue = CPortableStrings::m_pcCheatFilter;
		cFilter.sMaxLen = 1024;
		cFilter.Anchor( 0.0f, 0.0f, 0.5f, 0.0f );
		auto & cSearch = dDlg.Add( CLinuxDialog::LSN_T_EDIT, LSN_CT_SEARCH, { iX + iFieldW + 8, iToolY, iW - iM - (iX + iFieldW + 8), iCtrl } );
		cSearch.sCue = CPortableStrings::m_pcCheatSearch;
		cSearch.sMaxLen = 1024;
		cSearch.Anchor( 0.5f, 0.0f, 1.0f, 0.0f );

		const int iGroupY = iToolY + iCtrl + iM;
		const int iButtonsY = iH - iM - iCtrl;
		const int iGroupBottom = iButtonsY - iM;
		dDlg.Add( CLinuxDialog::LSN_T_GROUP, 0, { iM, iGroupY, iW - iM * 2, iGroupBottom - iGroupY }, CPortableStrings::m_pcCheatsManage ).Anchor( 0.0f, 0.0f, 1.0f, 1.0f );
		const int iInY = iGroupY + iTitle;
		const int iInBottom = iGroupBottom - iM;
		const int iInX = iM * 2;
		const int iRightX = iW - iM * 2 - iRightW;
		const int iTreeW = iRightX - iM - iInX;
		auto & cTree = dDlg.Add( CLinuxDialog::LSN_T_LIST, LSN_CT_TREE, { iInX, iInY, iTreeW, iInBottom - iInY },
			std::string( CPortableStrings::m_pcCheatCodes ) + "\t" + CPortableStrings::m_pcCheatHotkeys );
		cTree.vColumns = { iTreeW * 72 / 100, iTreeW * 28 / 100 };
		cTree.bMulti = true;
		cTree.bDoubleClick = true;
		cTree.Anchor( 0.0f, 0.0f, 1.0f, 1.0f );

		const int iCodesH = 96;
		auto & cCodes = dDlg.Add( CLinuxDialog::LSN_T_EDIT, LSN_CT_CODES, { iRightX, iInY, iRightW, iCodesH } );
		cCodes.bMultiLine = true;
		cCodes.bReadOnly = true;
		cCodes.sMaxLen = 1 << 20;
		cCodes.Anchor( 1.0f, 0.0f, 1.0f, 0.0f );
		const int iActivateY = iInBottom - iCtrl;
		const int iNotesY = iInY + iCodesH + 8;
		auto & cNotes = dDlg.Add( CLinuxDialog::LSN_T_EDIT, LSN_CT_NOTES, { iRightX, iNotesY, iRightW, iActivateY - 8 - iNotesY } );
		cNotes.bMultiLine = true;
		cNotes.bReadOnly = true;
		cNotes.sMaxLen = 1 << 20;
		cNotes.Anchor( 1.0f, 0.0f, 1.0f, 1.0f );
		const int iActivateW = (iRightW - 8) / 2;
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_CT_ACTIVATE, { iRightX, iActivateY, iActivateW, iCtrl }, CPortableStrings::m_pcCheatActivate ).Anchor( 1.0f, 1.0f, 1.0f, 1.0f );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_CT_ACTIVATE_WITH_HOTKEY, { iRightX + iActivateW + 8, iActivateY, iRightW - iActivateW - 8, iCtrl },
			CPortableStrings::m_pcCheatActivateWithHotkey ).Anchor( 1.0f, 1.0f, 1.0f, 1.0f );

		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_CT_OK, { iW - iM - iBtnW * 2 - iM, iButtonsY, iBtnW, iCtrl }, CPortableStrings::m_pcOk ).Anchor( 1.0f, 1.0f, 1.0f, 1.0f );
		dDlg.Add( CLinuxDialog::LSN_T_BUTTON, LSN_CT_CANCEL, { iW - iM - iBtnW, iButtonsY, iBtnW, iCtrl }, CPortableStrings::m_pcCancel ).Anchor( 1.0f, 1.0f, 1.0f, 1.0f );
		dDlg.iCancel = LSN_CT_CANCEL;

		cmModel.Init( &_cmManager );
		cFilter.sText = cmModel.Filter();
		cFilter.sCaret = cFilter.sText.size();
		cSearch.sText = cmModel.Search();
		cSearch.sCaret = cSearch.sText.size();

		std::vector<int> vVisible;
		std::string sNotesSource;
		int iNotesWidth = 0;

		auto aWrapNotes = [&]() {
			const auto * pcNotes = dDlg.Find( LSN_CT_NOTES );
			if ( !pcNotes ) { return; }
			iNotesWidth = pcNotes->iW;
			std::string sWrapped;
			const auto vLines = CLinuxDialog::WrapText( fFont, sNotesSource, pcNotes->iW - 12 );
			for ( size_t I = 0; I < vLines.size(); ++I ) {
				if ( I ) { sWrapped.push_back( '\n' ); }
				sWrapped += vLines[I];
			}
			dDlg.SetText( LSN_CT_NOTES, sWrapped );
		};
		auto aRefresh = [&]() {
			dDlg.SetText( LSN_CT_CODES, CCheatsModel::Lines( cmModel.CodesText() ) );
			sNotesSource = CCheatsModel::Lines( cmModel.NotesText() );
			aWrapNotes();
			const auto vSelected = cmModel.SelectedCheats();
			dDlg.SetEnabled( LSN_CT_EXPORT, cmModel.CanExport() );
			dDlg.SetEnabled( LSN_CT_DELETE, cmModel.CanDelete() );
			dDlg.SetEnabled( LSN_CT_DUPLICATE, cmModel.CanDuplicate() );
			dDlg.SetEnabled( LSN_CT_EDIT, cmModel.CanEdit() );
			dDlg.SetEnabled( LSN_CT_ACTIVATE, !vSelected.empty() );
			dDlg.SetText( LSN_CT_ACTIVATE, cmModel.AllSelectedEnabled() ? CPortableStrings::m_pcCheatDeactivate : CPortableStrings::m_pcCheatActivate );
			dDlg.SetEnabled( LSN_CT_ACTIVATE_WITH_HOTKEY, vSelected.size() == 1 );
			auto * pcTree = dDlg.Find( LSN_CT_TREE );
			if ( !pcTree ) { return; }
			const auto & vRows = cmModel.Rows();
			std::vector<std::string> vItems;
			pcTree->vRowColors.clear();
			pcTree->vMarked.clear();
			int iSel = -1;
			for ( size_t I = 0; I < vVisible.size(); ++I ) {
				const auto & rThis = vRows[size_t( vVisible[I] )];
				std::string sRow;
				if ( rThis.bGame ) { sRow = rThis.vChildren.size() ? (rThis.bExpanded ? "[-] " : "[+] ") : "    "; }
				else { sRow = (rThis.iParent >= 0) ? "        " : "    "; }
				sRow += rThis.sText + "\t" + rThis.sHotkeys;
				vItems.push_back( sRow );
				pcTree->vRowColors.push_back( rThis.bCustom ? LSN_CUSTOM_COLOR : 0 );
				pcTree->vMarked.push_back( rThis.bSelected ? 1 : 0 );
				if ( rThis.bSelected && iSel < 0 ) { iSel = int( I ); }
			}
			pcTree->vItems = vItems;
			if ( pcTree->iSel >= int( vItems.size() ) || pcTree->iSel < 0 || !pcTree->vMarked[size_t( pcTree->iSel )] ) { pcTree->iSel = iSel; }
			const int iRowH = fFont.Height() + 4;
			const int iVisibleRows = std::max( (pcTree->iH - 2 - iRowH) / iRowH, 1 );
			pcTree->iScroll = std::clamp( pcTree->iScroll, 0, std::max( int( vItems.size() ) - iVisibleRows, 0 ) );
			dDlg.Dirty();
		};
		auto aReload = [&]( bool _bScroll ) {
			vVisible.clear();
			const auto & vRows = cmModel.Rows();
			for ( int iRoot : cmModel.Roots() ) {
				vVisible.push_back( iRoot );
				const auto & rRoot = vRows[size_t( iRoot )];
				if ( rRoot.bGame && rRoot.bExpanded ) {
					for ( int iChild : rRoot.vChildren ) { vVisible.push_back( iChild ); }
				}
			}
			aRefresh();
			if ( _bScroll ) {
				auto * pcTree = dDlg.Find( LSN_CT_TREE );
				for ( size_t I = 0; pcTree && I < vVisible.size(); ++I ) {
					if ( !vRows[size_t( vVisible[I] )].bSelected ) { continue; }
					const int iRowH = fFont.Height() + 4;
					const int iVisibleRows = std::max( (pcTree->iH - 2 - iRowH) / iRowH, 1 );
					if ( int( I ) < pcTree->iScroll || int( I ) >= pcTree->iScroll + iVisibleRows ) {
						pcTree->iScroll = std::clamp( int( I ) - iVisibleRows / 2, 0, std::max( int( vVisible.size() ) - iVisibleRows, 0 ) );
					}
					pcTree->iSel = int( I );
					break;
				}
				dDlg.Dirty();
			}
		};
		auto aSyncSelection = [&]() {
			auto * pcTree = dDlg.Find( LSN_CT_TREE );
			if ( !pcTree ) { return; }
			std::vector<int> vSelected;
			for ( size_t I = 0; I < vVisible.size() && I < pcTree->vMarked.size(); ++I ) {
				if ( pcTree->vMarked[I] ) { vSelected.push_back( vVisible[I] ); }
			}
			cmModel.SetSelectedRows( vSelected );
			aRefresh();
		};
		auto aSetExpanded = [&]( int _iRow, bool _bExpanded ) {
			cmModel.SetExpanded( _iRow, _bExpanded );
			if ( !_bExpanded ) {
				const auto & rRow = cmModel.Rows()[size_t( _iRow )];
				std::vector<int> vSelected;
				const auto & vRows = cmModel.Rows();
				for ( size_t I = 0; I < vRows.size(); ++I ) {
					if ( !vRows[I].bSelected ) { continue; }
					if ( std::find( rRow.vChildren.begin(), rRow.vChildren.end(), int( I ) ) != rRow.vChildren.end() ) { continue; }
					vSelected.push_back( int( I ) );
				}
				cmModel.SetSelectedRows( vSelected );
			}
		};
		auto aAnyGame = [&]( bool _bSelectedOnly, bool _bExpanded ) {
			for ( const auto & rThis : cmModel.Rows() ) {
				if ( !rThis.bGame || rThis.vChildren.empty() ) { continue; }
				if ( _bSelectedOnly && !rThis.bSelected ) { continue; }
				if ( rThis.bExpanded == _bExpanded ) { return true; }
			}
			return false;
		};
		auto aActivate = [&]() {
			const std::string sConflicts = cmModel.Activate();
			aRefresh();
			if ( sConflicts.size() ) { ShowMessage( _cContext, dDlg.Wnd(), CPortableStrings::m_pcError, sConflicts ); }
		};
		auto aEditCheat = [&]( int _iId ) {
			CCheatManager * pcmManager = cmModel.Manager();
			if ( !pcmManager ) { return; }
			try {
				CCheatEditModel cemModel;
				uint32_t ui32Idx = LSN_CHEAT_MAN_INVALID_IDX;
				if ( _iId == LSN_CT_ADD ) {
					cemModel.ceEntry.u16sFile = cmModel.GameForNewCheat();
					cemModel.sTitle = CPortableStrings::m_pcCheatAddCheat;
				}
				else {
					const auto vSelected = cmModel.SelectedCheats();
					if ( vSelected.size() != 1 ) { return; }
					ui32Idx = vSelected[0];
					const bool bCustom = CCheatManager::IsCustom( ui32Idx );
					if ( _iId == LSN_CT_EDIT && !bCustom ) { return; }
					cemModel.ceEntry = pcmManager->CheatByIdx( ui32Idx );
					pcmManager->GetActiveCheat( ui32Idx, cemModel.acActive );
					switch ( _iId ) {
						case LSN_CT_EDIT : { cemModel.sTitle = CPortableStrings::m_pcCheatEditCheat; break; }
						case LSN_CT_DUPLICATE : { cemModel.sTitle = CPortableStrings::m_pcCheatDuplicateCheat; break; }
						default : {
							cemModel.sTitle = CPortableStrings::m_pcCheatActivateWithHotkey;
							cemModel.acActive.bEnabled = true;
							cemModel.bReadOnlyContent = !bCustom;
						}
					}
				}
				if ( !EditCheat( _cContext, dDlg.Wnd(), cemModel ) ) { return; }

				bool bNew = false;
				switch ( _iId ) {
					case LSN_CT_ADD : {}							LSN_FALLTHROUGH
					case LSN_CT_DUPLICATE : {
						ui32Idx = pcmManager->AddCustomCheat( cemModel.ceEntry, &cemModel.acActive );
						if ( ui32Idx == LSN_CHEAT_MAN_INVALID_IDX ) {
							ShowMessage( _cContext, dDlg.Wnd(), CPortableStrings::m_pcError, CPortableStrings::m_pcOutOfMemory );
							return;
						}
						bNew = true;
						break;
					}
					case LSN_CT_EDIT : {
						if ( !pcmManager->UpdateCustomCheat( ui32Idx, cemModel.ceEntry, &cemModel.acActive ) ) {
							ShowMessage( _cContext, dDlg.Wnd(), CPortableStrings::m_pcError, CPortableStrings::m_pcOutOfMemory );
							return;
						}
						break;
					}
					default : {
						cemModel.acActive.ui32Idx = ui32Idx;
						if ( CCheatManager::IsCustom( ui32Idx ) ) {
							if ( !pcmManager->UpdateCustomCheat( ui32Idx, cemModel.ceEntry, &cemModel.acActive ) ) {
								ShowMessage( _cContext, dDlg.Wnd(), CPortableStrings::m_pcError, CPortableStrings::m_pcOutOfMemory );
								return;
							}
						}
						else {
							pcmManager->SetActiveCheat( cemModel.acActive );
						}
					}
				}
				pcmManager->CheatsChanged();
				if ( bNew ) {
					cmModel.Rebuild();
					cmModel.SelectCheat( ui32Idx );
					aReload( true );
				}
				else {
					cmModel.Refresh();
					aRefresh();
				}
				if ( cemModel.acActive.bEnabled && !pcmManager->IsEnabled( ui32Idx ) ) {
					const std::string sConflicts = cmModel.ConflictText( { ui32Idx } );
					if ( sConflicts.size() ) { ShowMessage( _cContext, dDlg.Wnd(), CPortableStrings::m_pcError, sConflicts ); }
				}
			}
			catch ( ... ) {
				ShowMessage( _cContext, dDlg.Wnd(), CPortableStrings::m_pcError, CPortableStrings::m_pcOutOfMemory );
			}
		};
		auto aImport = [&]() {
			if ( !_cContext.fOpenFiles ) { return; }
			const std::vector<std::string> vFiles = _cContext.fOpenFiles( CPortableStrings::m_pcCheatImportTitle, "JSON", "*.json *.JSON", cmModel.ImportFolder() );
			if ( vFiles.empty() ) { return; }
			bool bWarning = false;
			const std::string sReport = cmModel.Import( vFiles, bWarning );
			aReload( false );
			if ( sReport.size() ) { ShowMessage( _cContext, dDlg.Wnd(), CPortableStrings::m_pcCheatImportTitle, sReport ); }
		};
		auto aExport = [&]() {
			const auto vFiles = cmModel.ExportFiles();
			if ( vFiles.empty() || !_cContext.fPickFolder ) { return; }
			const std::string sFolder = _cContext.fPickFolder( CPortableStrings::m_pcCheatExportFolder, cmModel.ExportFolder() );
			if ( sFolder.empty() ) { return; }
			cmModel.SetExportFolder( sFolder );
			const std::string sExisting = CCheatsModel::ExistingFiles( vFiles, sFolder );
			if ( sExisting.size() ) {
				std::string sQuestion;
				try {
					const std::string sFormat = Localized( CPortableStrings::m_pcCheatExportOverwrite );
					sQuestion = std::vformat( std::string_view( sFormat ), std::make_format_args( sExisting ) );
				}
				catch ( ... ) { sQuestion = sExisting; }
				if ( !AskYesNo( _cContext, dDlg.Wnd(), CPortableStrings::m_pcCheatExportSelected, sQuestion ) ) { return; }
			}
			bool bWarning = false;
			const std::string sReport = cmModel.Export( vFiles, sFolder, bWarning );
			ShowMessage( _cContext, dDlg.Wnd(), CPortableStrings::m_pcCheatExportSelected, sReport );
		};
		auto aExpandCollapse = [&]( int _iId ) {
			const bool bExpand = _iId == LSN_CT_EXPAND_SELECTED || _iId == LSN_CT_EXPAND_ALL;
			const bool bSelectedOnly = _iId == LSN_CT_EXPAND_SELECTED || _iId == LSN_CT_COLLAPSE_SELECTED;
			const auto & vRows = cmModel.Rows();
			for ( size_t I = 0; I < vRows.size(); ++I ) {
				if ( !vRows[I].bGame || (bSelectedOnly && !vRows[I].bSelected) ) { continue; }
				aSetExpanded( int( I ), bExpand );
			}
			aReload( false );
		};
		auto aAction = [&]( int _iId ) {
			switch ( _iId ) {
				case LSN_CT_IMPORT : { aImport(); break; }
				case LSN_CT_EXPORT : { aExport(); break; }
				case LSN_CT_ADD : {}								LSN_FALLTHROUGH
				case LSN_CT_EDIT : {}								LSN_FALLTHROUGH
				case LSN_CT_DUPLICATE : {}							LSN_FALLTHROUGH
				case LSN_CT_ACTIVATE_WITH_HOTKEY : { aEditCheat( _iId ); break; }
				case LSN_CT_DELETE : {
					if ( !cmModel.CanDelete() ) { break; }
					if ( !AskYesNo( _cContext, dDlg.Wnd(), CPortableStrings::m_pcCheatDeleteCheat, Localized( CPortableStrings::m_pcCheatDeleteConfirm ) ) ) { break; }
					cmModel.DeleteSelected();
					aReload( false );
					break;
				}
				case LSN_CT_ACTIVATE : { aActivate(); break; }
				case LSN_CT_CLEAR_HOTKEYS : {
					if ( cmModel.ClearHotkeys() ) { aRefresh(); }
					break;
				}
				case LSN_CT_DISABLE_ALL : {
					if ( cmModel.DisableAll() ) { aRefresh(); }
					break;
				}
				case LSN_CT_REVEAL_ENABLED : {
					cmModel.RevealEnabled( false );
					aReload( false );
					break;
				}
				case LSN_CT_SELECT_ENABLED : {
					cmModel.RevealEnabled( true );
					aReload( true );
					break;
				}
				case LSN_CT_EXPAND_SELECTED : {}					LSN_FALLTHROUGH
				case LSN_CT_EXPAND_ALL : {}							LSN_FALLTHROUGH
				case LSN_CT_COLLAPSE_SELECTED : {}					LSN_FALLTHROUGH
				case LSN_CT_COLLAPSE_ALL : { aExpandCollapse( _iId ); break; }
				case LSN_CT_OK : {}									LSN_FALLTHROUGH
				case LSN_CT_CANCEL : {
					dDlg.End( _iId == LSN_CT_OK ? 1 : 0 );
					break;
				}
				default : {}
			}
		};

		dDlg.fAppIdle = _cContext.fAppIdle;
		dDlg.fOther = _cContext.fOther;
		dDlg.fClose = [&]() { dDlg.End( 0 ); };
		dDlg.fIdle = [&]() {
			const auto * pcNotes = dDlg.Find( LSN_CT_NOTES );
			if ( pcNotes && pcNotes->iW != iNotesWidth ) { aWrapNotes(); }
		};
		dDlg.fContext = [&]( int _iId, int _iX, int _iY ) {
			if ( _iId != LSN_CT_TREE ) { return; }
			auto * pcTree = dDlg.Find( LSN_CT_TREE );
			if ( !pcTree ) { return; }
			const int iRowH = fFont.Height() + 4;
			const int iRowY = _iY - pcTree->iY - 1 - iRowH;
			const int iRow = (iRowY >= 0) ? pcTree->iScroll + iRowY / iRowH : -1;
			if ( iRow >= 0 && iRow < int( vVisible.size() ) && (size_t( iRow ) >= pcTree->vMarked.size() || !pcTree->vMarked[size_t( iRow )]) ) {
				pcTree->vMarked.assign( vVisible.size(), 0 );
				pcTree->vMarked[size_t( iRow )] = 1;
				pcTree->iSel = iRow;
				pcTree->iAnchor = iRow;
				aSyncSelection();
				dDlg.Dirty();
			}
			auto aItem = []( const char * _pcText, uint32_t _ui32Id, bool _bEnabled ) {
				LSN_MENU_ITEM miItem;
				miItem.sText = _pcText;
				miItem.ui32Id = _ui32Id;
				miItem.bEnabled = _bEnabled;
				return miItem;
			};
			LSN_MENU_ITEM miSep;
			miSep.bSeparator = true;
			const auto vSelected = cmModel.SelectedCheats();
			const bool bSelected = !vSelected.empty();
			const bool bHasItems = !cmModel.Rows().empty();
			const std::vector<LSN_MENU_ITEM> vMenu = {
				aItem( CPortableStrings::m_pcCheatMenuAdd, LSN_CT_ADD, true ),
				aItem( CPortableStrings::m_pcCheatMenuDelete, LSN_CT_DELETE, bSelected && cmModel.AllSelectedCustom() ),
				aItem( CPortableStrings::m_pcCheatMenuDuplicate, LSN_CT_DUPLICATE, cmModel.CanDuplicate() ),
				aItem( CPortableStrings::m_pcCheatMenuEdit, LSN_CT_EDIT, cmModel.CanEdit() ),
				miSep,
				aItem( cmModel.AllSelectedEnabled() ? CPortableStrings::m_pcCheatMenuDisable : CPortableStrings::m_pcCheatMenuEnable, LSN_CT_ACTIVATE, bSelected ),
				aItem( CPortableStrings::m_pcCheatMenuEnableWithHotkey, LSN_CT_ACTIVATE_WITH_HOTKEY, vSelected.size() == 1 ),
				aItem( CPortableStrings::m_pcCheatMenuClearHotkeys, LSN_CT_CLEAR_HOTKEYS, bSelected && cmModel.AnySelectedHasHotkey() ),
				aItem( CPortableStrings::m_pcCheatMenuDisableAll, LSN_CT_DISABLE_ALL, cmModel.AnyEnabled() ),
				miSep,
				aItem( CPortableStrings::m_pcCheatMenuReveal, LSN_CT_REVEAL_ENABLED, bHasItems ),
				aItem( CPortableStrings::m_pcCheatMenuSelect, LSN_CT_SELECT_ENABLED, bHasItems ),
				miSep,
				aItem( CPortableStrings::m_pcPatchExpandSelected, LSN_CT_EXPAND_SELECTED, aAnyGame( true, false ) ),
				aItem( CPortableStrings::m_pcPatchExpandAll, LSN_CT_EXPAND_ALL, aAnyGame( false, false ) ),
				aItem( CPortableStrings::m_pcPatchCollapseSelected, LSN_CT_COLLAPSE_SELECTED, aAnyGame( true, true ) ),
				aItem( CPortableStrings::m_pcPatchCollapseAll, LSN_CT_COLLAPSE_ALL, aAnyGame( false, true ) ),
			};
			const uint32_t ui32Choice = dDlg.Popup( vMenu, _iX, _iY );
			if ( ui32Choice ) { aAction( int( ui32Choice ) ); }
		};
		dDlg.fCommand = [&]( int _iId, CLinuxDialog::LSN_EVENT _eEvent ) {
			auto * pcCtrl = dDlg.Find( _iId );
			switch ( _iId ) {
				case LSN_CT_FILTER : {
					if ( _eEvent != CLinuxDialog::LSN_E_CHANGE || !pcCtrl ) { break; }
					cmModel.SetFilter( pcCtrl->sText );
					if ( auto * pcTree = dDlg.Find( LSN_CT_TREE ) ) { pcTree->iScroll = 0; }
					aReload( false );
					break;
				}
				case LSN_CT_SEARCH : {
					if ( _eEvent != CLinuxDialog::LSN_E_CHANGE || !pcCtrl ) { break; }
					cmModel.SetSearch( pcCtrl->sText );
					if ( auto * pcTree = dDlg.Find( LSN_CT_TREE ) ) { pcTree->iScroll = 0; }
					aReload( false );
					break;
				}
				case LSN_CT_TREE : {
					if ( !pcCtrl ) { break; }
					const int iRow = pcCtrl->iSel;
					const bool bValid = iRow >= 0 && size_t( iRow ) < vVisible.size();
					if ( _eEvent == CLinuxDialog::LSN_E_CLICK ) {
						if ( !bValid ) { break; }
						const int iModelRow = vVisible[size_t( iRow )];
						const auto & rThis = cmModel.Rows()[size_t( iModelRow )];
						if ( rThis.bGame && rThis.vChildren.size() ) {
							aSetExpanded( iModelRow, !rThis.bExpanded );
							aReload( false );
						}
						else if ( !rThis.bGame ) {
							aActivate();
						}
						break;
					}
					if ( bValid ) {
						const int iModelRow = vVisible[size_t( iRow )];
						const auto & rThis = cmModel.Rows()[size_t( iModelRow )];
						const int iToggleW = 4 + fFont.TextWidth( "[-] " );
						if ( rThis.bGame && rThis.vChildren.size() && pcCtrl->iClickX < iToggleW ) {
							aSyncSelection();
							aSetExpanded( iModelRow, !rThis.bExpanded );
							aReload( false );
							break;
						}
					}
					aSyncSelection();
					break;
				}
				default : {
					if ( _eEvent == CLinuxDialog::LSN_E_CLICK ) { aAction( _iId ); }
				}
			}
		};
		aReload( false );
		dDlg.SetFocus( LSN_CT_TREE );
		dDlg.Create( _cContext.wParent, CPortableStrings::m_pcCheatsTitle, iW, iH, true );
		dDlg.Run();
	}

	/**
	 * After a ROM is loaded, asks whether to keep the cheats that are still enabled for the previous ROM (as on Windows).
	 *
	 * \param _cContext The application context.
	 * \param _cmManager The cheat manager.
	 */
	void CLinuxInputDialogs::ResolveCheatsFromOtherRom( const LSN_CONTEXT &_cContext, CCheatManager &_cmManager ) {
		size_t sOthers = _cmManager.CountEnabledForOtherRoms();
		if ( !sOthers ) { return; }
		try {
			const std::string sFormat = Localized( CPortableStrings::m_pcCheatOtherRom );
			const std::string sQuestion = std::vformat( std::string_view( sFormat ), std::make_format_args( sOthers ) );
			const bool bKeep = AskYesNo( _cContext, _cContext.wParent, CPortableStrings::m_pcCheatOtherRomTitle, sQuestion );
			std::vector<uint32_t> vConflicts;
			_cmManager.ResolveOtherRomCheats( bKeep, vConflicts );
			_cmManager.CheatsChanged();
			if ( vConflicts.size() ) {
				size_t sConflicts = vConflicts.size();
				const std::string sConflictFormat = Localized( CPortableStrings::m_pcCheatOtherRomConflicts );
				ShowMessage( _cContext, _cContext.wParent, CPortableStrings::m_pcCheatOtherRomTitle,
					std::vformat( std::string_view( sConflictFormat ), std::make_format_args( sConflicts ) ) );
			}
		}
		catch ( ... ) {
			std::vector<uint32_t> vConflicts;
			_cmManager.ResolveOtherRomCheats( false, vConflicts );
			_cmManager.CheatsChanged();
		}
	}

	/**
	 * Converts the modifier state of an X key event to the modifiers of a cheat hotkey.
	 *
	 * \param _uiState The state of the event.
	 * \return Returns the CCheatManager::LSN_KEY_MODIFIERS held.
	 */
	uint8_t CLinuxInputDialogs::CheatModifiers( unsigned int _uiState ) {
		uint8_t ui8Ret = 0;
		if ( _uiState & ShiftMask ) { ui8Ret |= CCheatManager::LSN_KM_SHIFT; }
		if ( _uiState & ControlMask ) { ui8Ret |= CCheatManager::LSN_KM_CONTROL; }
		if ( _uiState & Mod1Mask ) { ui8Ret |= CCheatManager::LSN_KM_ALT; }
		if ( _uiState & Mod4Mask ) { ui8Ret |= CCheatManager::LSN_KM_SUPER; }
		return ui8Ret;
	}

}

#endif
