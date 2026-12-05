#ifdef LSN_USE_WINDOWS

/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The Cheats dialog.
 */

#pragma once

#include "../../Cheats/LSNCheatManager.h"
#include "../WinUtilities/LSNWinUtilities.h"

#include <Edit/LSWEdit.h>
#include <ImageList/LSWImageList.h>
#include <Images/LSWBitmap.h>
#include <MainWindow/LSWMainWindow.h>

using namespace lsw;

namespace lsn {

	/**
	 * Class CCheatsWindow
	 * \brief The Cheats dialog.
	 *
	 * Description: The Cheats dialog.
	 */
	class CCheatsWindow : public lsw::CMainWindow {
	public :
		CCheatsWindow( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );


		// == Enumerations.
		// Images.
		enum LSN_IMAGES {
			LSN_I_IMPORT,
			LSN_I_EXPORT,
			LSN_I_ADD,
			LSN_I_DELETE,
			LSN_I_EDIT,
			LSN_I_DUPLICATE,
			LSN_I_FILTER,
			LSN_I_SEARCH,

			LSN_I_TOTAL
		};

		// Menus.
		enum LSN_MENUS {
			LSN_M_CONTEXT_MENU								= 300,
		};


		// == Functions.
		/**
		 * The WM_INITDIALOG handler.
		 *
		 * \return Returns an LSW_HANDLED code.
		 */
		LSW_HANDLED											InitDialog();

		/**
		 * The WM_CLOSE handler.
		 *
		 * \return Returns an LSW_HANDLED code.
		 */
		LSW_HANDLED											Close();

		/**
		 * Handles the WM_COMMAND message.
		 *
		 * \param _wCtrlCode 0 = from menu, 1 = from accelerator, otherwise it is a Control-defined notification code.
		 * \param _wId The ID of the control if _wCtrlCode is not 0 or 1.
		 * \param _pwSrc The source control if _wCtrlCode is not 0 or 1.
		 * \return Returns an LSW_HANDLED code.
		 */
		virtual LSW_HANDLED									Command( WORD _wCtrlCode, WORD _wId, CWidget * _pwSrc );

		/**
		 * Handles WM_COMMAND from a menu.
		 * \brief Invoked for menu command selections.
		 *
		 * \param _wId The menu command identifier.
		 * \return Returns a LSW_HANDLED code.
		 */
		virtual LSW_HANDLED									MenuCommand( WORD _wId );

		/**
		 * The WM_NOTIFY -> LVN_ITEMCHANGED handler.
		 *
		 * \param _lplvParm The notifacation structure.
		 * \return Returns an LSW_HANDLED code.
		 */
		virtual LSW_HANDLED									Notify_ItemChanged( LPNMLISTVIEW _lplvParm );

		/**
		 * The WM_NOTIFY -> LVN_ODSTATECHANGED handler.
		 *
		 * \param _lposcParm The notifacation structure.
		 * \return Returns an LSW_HANDLED code.
		 */
		virtual LSW_HANDLED									Notify_OdStateChange( LPNMLVODSTATECHANGE _lposcParm );

		/**
		 * Handles the WM_CONTEXTMENU message.
		 * 
		 * \param _pwControl The control that was clicked.
		 * \param _iX The horizontal position of the cursor, in screen coordinates, at the time of the mouse click.
		 * \param _iY The vertical position of the cursor, in screen coordinates, at the time of the mouse click.
		 * \return Returns an LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED									ContextMenu( CWidget * _pwControl, INT _iX, INT _iY );

		/**
		 * The WM_SIZE handler.
		 *
		 * \param _wParam The type of resizing requested.
		 * \param _lWidth The new width of the client area.
		 * \param _lHeight The new height of the client area.
		 * \return Returns a LSW_HANDLED enumeration.
		 */
		virtual LSW_HANDLED									Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight );

		/**
		 * The WM_MOVE handler.
		 *
		 * \param _lX The x coordinate of the upper-left corner of the client area of the window.
		 * \param _lY The y coordinate of the upper-left corner of the client area of the window.
		 * \return Returns a LSW_HANDLED enumeration.
		 */
		virtual LSW_HANDLED									Move( LONG _lX, LONG _lY );

		/**
		 * Handles the WM_GETMINMAXINFO message.
		 * 
		 * \param _pmmiInfo The min/max info structure to fill out.
		 * \return Returns an LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED									GetMinMaxInfo( MINMAXINFO * _pmmiInfo );


	protected :
		// == Members.
		CCheatManager *										m_pcmCheatManager = nullptr;				/**< The pointer to the cheat manager. */
		/** Set once WM_INITDIALOG has put the controls in their final places (the size expressions work from those places). */
		bool												m_bInit = false;
		CImageList											m_iImages;									/**< the image list for the toolbar. */
		CBitmap												m_bBitmaps24[LSN_I_TOTAL];					/**< Images for the toolbar. */
		INT													m_iImageMap[LSN_I_TOTAL];					/**< Toolbar image mapping. */
		CBitmap												m_bBitmaps16[LSN_I_TOTAL];					/**< Images for the toolbar. */
		CEdit *												m_peFilterEdit = nullptr;					/**< The Filter toolbar edit. */
		CEdit *												m_peSearchEdit = nullptr;					/**< The Search toolbar edit. */
		/** The width of the Search toolbar edit once WM_INITDIALOG has finished (its minimum width). */
		LONG												m_lSearchStartWidth = 0;
		/** The width of the rebar once WM_INITDIALOG has finished (the Search edit grows by as much as the rebar does). */
		LONG												m_lRebarStartWidth = 0;
		std::wstring										m_wsSearch;									/**< The lower-case text of the Search toolbar edit (shown cheats must contain it). */
		std::map<LPARAM, std::wstring>						m_mGameNameAssociation;						/**< Associates an LPARAM ID with a name of a game. */


		// == Functions.
		/**
		 * Fills the TreeListView with filtered cheats.  Games that were already shown keep their expanded/collapsed states.
		 * 
		 * \param _bKeepScroll If true, the list keeps its scroll position (used when cheats are added or deleted), otherwise it scrolls to
		 *	the top (used when the filter or search changes).
		 * \return Returns the number of cheats added to the TreeListView.
		 **/
		size_t												AddCheats( bool _bKeepScroll = false );

		/**
		 * Updates the texts (both columns) of the cheats already in the TreeListView without rebuilding it, so that the scroll position,
		 *	selection, and expanded/collapsed states do not change.  Use after cheats are edited, enabled, or disabled, or have their hotkeys
		 *	changed.
		 **/
		void												RefreshCheatItems();

		/**
		 * Creates the text of the Hotkey(s) column for a cheat.
		 * 
		 * \param _ui32Idx The extended index of the cheat.
		 * \return Returns the text describing the hotkeys of the cheat, or an empty string if it has none.
		 **/
		std::wstring										HotkeyText( uint32_t _ui32Idx ) const;

		/**
		 * Updates the addresses and notes edits based on the TreeListView selection.
		 **/
		void												UpdateSelection();

		/**
		 * Creates the string representation for a given cheat entry intended for use in the TreeListView.
		 * 
		 * \param _ceEntry The cheat entry whose string representation is to be generated.
		 * \param _bEnabled Whether the cheat is enabled.
		 * \param _bCustom Whether the cheat was created by the user (it is then tagged).
		 * \return Returns the string representation of the given cheat entry.
		 **/
		static std::wstring									CheatEntryToString( const LSN_CHEAT_ENTRY &_ceEntry, bool _bEnabled, bool _bCustom = false );

		/**
		 * Reveals enabled cheats.
		 * 
		 * \param _bSelect If true, the items are also selected.
		 **/
		void												RevealEnabled( bool _bSelect = false );
		
		/**
		 * Adds a custom cheat via the Add Cheat dialog.  The cheat goes to the game of the selection, else the only game shown, else the game
		 *	named by the filter.
		 **/
		void												AddCheat();

		/**
		 * Edits the selected custom cheat or duplicates the selected cheat (built-in or custom) via the Edit/Duplicate Cheat dialog.  A
		 *	duplicate is a new custom cheat for the same game.
		 * 
		 * \param _bDuplicate If true, the selected cheat is duplicated, otherwise it is edited.
		 **/
		void												EditCheat( bool _bDuplicate );

		/**
		 * Deletes the selected custom cheats after asking.  Built-in cheats in the selection are left alone.
		 **/
		void												DeleteCheats();

		/**
		 * Imports Mesen .JSON cheat files as custom cheats.  The name of each file (without its extension) is the game of its cheats.
		 **/
		void												ImportCheats();

		/**
		 * Exports the selected cheats to Mesen .JSON files (one per game, named after the game) in a folder chosen by the user.
		 **/
		void												ExportCheats();

		/**
		 * Widens or narrows the outer group box so that it ends where the toolbar ends, moving the controls on the right side and resizing
		 *	the TreeListView and the dialog to match.
		 **/
		void												FitToToolBar();

		/**
		 * Widens the Search toolbar edit by as much as the rebar has grown since WM_INITDIALOG, so that it extends to the right when the
		 *	dialog is resized.
		 **/
		void												FitSearchToRebar();

		/**
		 * Enables the selected cheats, or disables them if they are all enabled already.
		 **/
		void												ActivateCheats();

		/**
		 * Opens the cheat dialog for the selected cheat so that it can be enabled with hotkeys.  The content of built-in cheats is shown but
		 *	cannot be changed.
		 **/
		void												ActivateWithHotkey();

		/**
		 * Removes the hotkeys of the selected cheats (built-in or custom).  Their enabled states are not changed.
		 **/
		void												ClearHotkeys();

		/**
		 * Disables every enabled cheat (including cheats enabled for other ROMs).  Hotkeys are kept.
		 **/
		void												DisableAll();

		/**
		 * Determines whether any of the given cheats has a hotkey.
		 * 
		 * \param _vSelected The extended indices of the cheats to check.
		 * \return Returns true if at least one of the cheats has a hotkey.
		 **/
		bool												HasHotkey( const std::vector<LPARAM> &_vSelected ) const;

		/**
		 * Tells the user which cheats could not be enabled because another enabled cheat uses the same address.
		 * 
		 * \param _vIdx The extended indices of the cheats that could not be enabled.
		 **/
		void												ReportConflicts( const std::vector<uint32_t> &_vIdx );

		/**
		 * Selects a single cheat in the TreeListView, expanding its game if needed.
		 * 
		 * \param _ui32Idx The extended index of the cheat to select.
		 **/
		void												SelectCheat( uint32_t _ui32Idx );

		/**
		 * Gets the game to which a new cheat is added:  the game of the selected cheat or game, else the only game shown, else the filter text.
		 * 
		 * \return Returns the name of the game for a new cheat.
		 **/
		std::u16string										GameForNewCheat() const;

		/**
		 * Gathers selected cheats, omitting the game namess from the return.
		 * 
		 * \return Returns an array of cheat ID's with the game names omitted.
		 **/
		std::vector<LPARAM>									GatherSelectedGames() const;

		/**
		 * Determines if the given array of selected items has a custom cheat in it.
		 * 
		 * \param _vSelection The array to scan for a custom cheat.
		 * \return Returns true if there is a custom cheat among the selection.
		 **/
		static inline bool									HasCustom( const std::vector<LPARAM> &_vSelection ) {
			for ( auto I = _vSelection.size(); I--; ) {
				if ( CCheatManager::IsCustom( uint32_t( _vSelection[I] ) ) ) { return true; }
			}
			return false;
		}

		/**
		 * Determines if the given array of selected items has a built-in cheat in it.
		 * 
		 * \param _vSelection The array to scan for a built-in cheat.
		 * \return Returns true if there is a built-in cheat among the selection.
		 **/
		static inline bool									HasBuiltIn( const std::vector<LPARAM> &_vSelection ) {
			for ( auto I = _vSelection.size(); I--; ) {
				if ( !CCheatManager::IsCustom( uint32_t( _vSelection[I] ) ) ) { return true; }
			}
			return false;
		}

		/**
		 * Determines if the given array of selected items has an active cheat in it.
		 * 
		 * \param _vSelection The array to scan for an active cheat.
		 * \return Returns true if there is an active cheat among the selection.
		 **/
		inline bool											HasActive( const std::vector<LPARAM> &_vSelection ) const {
			for ( auto I = _vSelection.size(); I--; ) {
				//if ( !CCheatManager::IsCustom( uint32_t( _vSelection[I] ) ) ) { return true; }
				// TODO.
			}
			return false;
		}

		/**
		 * Determines if the given array of selected items has an inactive cheat in it.
		 * 
		 * \param _vSelection The array to scan for an inactive cheat.
		 * \return Returns true if there is an inactive cheat among the selection.
		 **/
		inline bool											HasInactive( const std::vector<LPARAM> &_vSelection ) const {
			for ( auto I = _vSelection.size(); I--; ) {
				//if ( !CCheatManager::IsCustom( uint32_t( _vSelection[I] ) ) ) { return true; }
				// TODO.
			}
			return false;
		}


	private :
		typedef CWinUtilities								Layout;
		typedef lsw::CMainWindow							Parent;
	};

}	// namespace lsn

#endif	// #ifdef LSN_USE_WINDOWS
