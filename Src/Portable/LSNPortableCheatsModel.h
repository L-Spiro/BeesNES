#pragma once

#include "../Cheats/LSNCheatManager.h"

#include <string>
#include <vector>

namespace lsn {

	/**
	 * Class CCheatsModel
	 * \brief The platform-independent logic of the Cheats dialog.
	 *
	 * Description: The platform-independent logic of the Cheats dialog.  It builds the rows of the tree (games and their cheats, after
	 *	the filter and search), tracks the expanded and selected rows, makes the texts the dialog shows, and performs the actions of the
	 *	dialog (enabling, deleting, importing, exporting, etc.) through the cheat manager.  The front ends show the rows and pass the
	 *	user's actions to it.
	 */
	class CCheatsModel {
	public :
		/**
		 * Struct LSN_ROW
		 * \brief A row of the tree:  a game or a cheat.
		 *
		 * Description: A row of the tree:  a game or a cheat.
		 */
		struct LSN_ROW {
			std::string											sText;								/**< The UTF-8 text of the first column. */
			std::string											sHotkeys;							/**< The UTF-8 text of the Hotkey(s) column. */
			std::u16string										u16sGame;							/**< The game of the row. */
			uint32_t											ui32Idx = LSN_CHEAT_MAN_INVALID_IDX;	/**< The extended index of the cheat, or LSN_CHEAT_MAN_INVALID_IDX for a game row. */
			int													iParent = -1;						/**< The index of the parent row, or -1 for a top-level row. */
			std::vector<int>									vChildren;							/**< The indices of the child rows. */
			bool												bGame = false;						/**< True for a game row. */
			bool												bCustom = false;					/**< True for a custom (user-made) cheat. */
			bool												bExpanded = false;					/**< Whether a game row is expanded. */
			bool												bSelected = false;					/**< Whether the row is selected. */
		};

		/**
		 * Struct LSN_EXPORT_FILE
		 * \brief A file written by Export Selected.
		 *
		 * Description: A file written by Export Selected:  the cheats of one game.
		 */
		struct LSN_EXPORT_FILE {
			std::string											sName;								/**< The UTF-8 file name (with the .json extension). */
			std::vector<LSN_CHEAT_ENTRY>						vCheats;							/**< The cheats to write to the file. */
		};


		// == Functions.
		/**
		 * Sets the cheat manager and builds the rows.
		 *
		 * \param _pcmManager The cheat manager.
		 */
		void													Init( CCheatManager * _pcmManager );

		/**
		 * Gets the cheat manager.
		 *
		 * \return Returns the cheat manager, or nullptr.
		 */
		inline CCheatManager *									Manager() { return m_pcmManager; }

		/**
		 * Gets the rows of the tree.
		 *
		 * \return Returns the rows.
		 */
		inline const std::vector<LSN_ROW> &						Rows() const { return m_vRows; }

		/**
		 * Gets the indices of the top-level rows, in order.
		 *
		 * \return Returns the indices of the top-level rows.
		 */
		inline const std::vector<int> &							Roots() const { return m_vRoots; }

		/**
		 * Rebuilds the rows from the cheat manager, keeping the expanded states of games (by name) and the selected cheats.
		 */
		void													Rebuild();

		/**
		 * Updates the texts of the rows without rebuilding them (after cheats are enabled, disabled, edited, or have their hotkeys changed).
		 */
		void													Refresh();

		/**
		 * Gets the filter (the game filter).
		 *
		 * \return Returns the UTF-8 filter.
		 */
		std::string												Filter() const;

		/**
		 * Sets the filter (the game filter) and rebuilds the rows.
		 *
		 * \param _sFilter The UTF-8 filter.
		 */
		void													SetFilter( const std::string &_sFilter );

		/**
		 * Gets the search text.
		 *
		 * \return Returns the UTF-8 search text.
		 */
		std::string												Search() const;

		/**
		 * Sets the search text and rebuilds the rows if it changed.
		 *
		 * \param _sSearch The UTF-8 search text.
		 */
		void													SetSearch( const std::string &_sSearch );

		/**
		 * Sets which rows are selected.
		 *
		 * \param _vRows The indices of the selected rows.
		 */
		void													SetSelectedRows( const std::vector<int> &_vRows );

		/**
		 * Sets whether a game row is expanded.
		 *
		 * \param _iRow The index of the row.
		 * \param _bExpanded Whether the row is expanded.
		 */
		void													SetExpanded( int _iRow, bool _bExpanded );

		/**
		 * Gets the extended indices of the selected cheats (game rows are not included).
		 *
		 * \return Returns the extended indices of the selected cheats.
		 */
		std::vector<uint32_t>									SelectedCheats() const;

		/**
		 * Gets the text of the Codes box for the selection.
		 *
		 * \return Returns the UTF-8 text of the codes of the selected cheats.
		 */
		std::string												CodesText() const;

		/**
		 * Gets the text of the Notes box for the selection.
		 *
		 * \return Returns the UTF-8 text of the notes of the selected cheats.
		 */
		std::string												NotesText() const;

		/**
		 * Determines whether Export Selected can be used.
		 *
		 * \return Returns true if any cheat is selected.
		 */
		bool													CanExport() const;

		/**
		 * Determines whether Delete can be used (from the toolbar).
		 *
		 * \return Returns true if the selection includes a custom cheat.
		 */
		bool													CanDelete() const;

		/**
		 * Determines whether Duplicate can be used.
		 *
		 * \return Returns true if exactly one cheat is selected.
		 */
		bool													CanDuplicate() const;

		/**
		 * Determines whether Edit can be used.
		 *
		 * \return Returns true if exactly one custom cheat is selected.
		 */
		bool													CanEdit() const;

		/**
		 * Determines whether every selected cheat is custom.
		 *
		 * \return Returns true if at least one cheat is selected and all of the selected cheats are custom.
		 */
		bool													AllSelectedCustom() const;

		/**
		 * Determines whether every selected cheat is enabled (Activate then disables them).
		 *
		 * \return Returns true if at least one cheat is selected and all of the selected cheats are enabled.
		 */
		bool													AllSelectedEnabled() const;

		/**
		 * Determines whether any selected cheat has a hotkey.
		 *
		 * \return Returns true if any selected cheat has a hotkey.
		 */
		bool													AnySelectedHasHotkey() const;

		/**
		 * Determines whether any cheat is enabled (for any ROM).
		 *
		 * \return Returns true if any cheat is enabled.
		 */
		bool													AnyEnabled() const;

		/**
		 * Enables the selected cheats, or disables them if they are all enabled already.
		 *
		 * \return Returns the UTF-8 text describing the cheats that could not be enabled, or an empty string.
		 */
		std::string												Activate();

		/**
		 * Removes the hotkeys of the selected cheats.
		 *
		 * \return Returns true if any hotkey was removed.
		 */
		bool													ClearHotkeys();

		/**
		 * Disables every enabled cheat (including cheats enabled for other ROMs).
		 *
		 * \return Returns true if any cheat was disabled.
		 */
		bool													DisableAll();

		/**
		 * Deletes the selected custom cheats (built-in cheats in the selection are left alone).  The caller asks first.
		 *
		 * \return Returns true if any cheat was deleted.
		 */
		bool													DeleteSelected();

		/**
		 * Expands the games that have enabled cheats and collapses the others, optionally selecting the enabled cheats.
		 *
		 * \param _bSelect If true, the enabled cheats become the selection.
		 */
		void													RevealEnabled( bool _bSelect );

		/**
		 * Selects one cheat, expanding its game.
		 *
		 * \param _ui32Idx The extended index of the cheat.
		 * \return Returns the index of the row of the cheat, or -1.
		 */
		int														SelectCheat( uint32_t _ui32Idx );

		/**
		 * Gets the game to which a new cheat is added:  the running game, else the game of the selection, else the only game shown,
		 *	else the filter text.
		 *
		 * \return Returns the name of the game for a new cheat.
		 */
		std::u16string											GameForNewCheat() const;

		/**
		 * Makes the text that describes the cheats that could not be enabled because another enabled cheat uses the same address.
		 *
		 * \param _vIdx The extended indices of the cheats that could not be enabled.
		 * \return Returns the UTF-8 text, or an empty string.
		 */
		std::string												ConflictText( const std::vector<uint32_t> &_vIdx ) const;

		/**
		 * Imports Mesen .JSON cheat files as custom cheats.  The name of each file (without its extension) is the game of its cheats.
		 *
		 * \param _vFiles The UTF-8 paths of the files.
		 * \param _bWarning Set to true if any file could not be read.
		 * \return Returns the UTF-8 report to show the user.
		 */
		std::string												Import( const std::vector<std::string> &_vFiles, bool &_bWarning );

		/**
		 * Groups the selected cheats into the files Export Selected writes (one per game).
		 *
		 * \return Returns the files to write.
		 */
		std::vector<LSN_EXPORT_FILE>							ExportFiles() const;

		/**
		 * Gets the names of the export files that already exist in a folder.
		 *
		 * \param _vFiles The files to write.
		 * \param _sFolder The UTF-8 path of the folder.
		 * \return Returns the UTF-8 names (one per line), or an empty string if none of the files exist.
		 */
		static std::string										ExistingFiles( const std::vector<LSN_EXPORT_FILE> &_vFiles, const std::string &_sFolder );

		/**
		 * Writes export files to a folder.
		 *
		 * \param _vFiles The files to write.
		 * \param _sFolder The UTF-8 path of the folder.
		 * \param _bWarning Set to true if any file could not be written.
		 * \return Returns the UTF-8 report to show the user.
		 */
		std::string												Export( const std::vector<LSN_EXPORT_FILE> &_vFiles, const std::string &_sFolder, bool &_bWarning );

		/**
		 * Gets the folder from which cheats were last imported.
		 *
		 * \return Returns the UTF-8 folder, or an empty string.
		 */
		std::string												ImportFolder() const;

		/**
		 * Gets the folder to which cheats were last exported.
		 *
		 * \return Returns the UTF-8 folder, or an empty string.
		 */
		std::string												ExportFolder() const;

		/**
		 * Sets the folder to which cheats were last exported.
		 *
		 * \param _sFolder The UTF-8 folder.
		 */
		void													SetExportFolder( const std::string &_sFolder );

		/**
		 * Gets the text of a hotkey (the modifiers and the name of the key).
		 *
		 * \param _kKey The hotkey.
		 * \return Returns the UTF-8 text of the hotkey, or an empty string if no key is assigned.
		 */
		static std::string										KeyText( const CCheatManager::LSN_CHEAT_KEY &_kKey );

		/**
		 * Converts a UTF-16 wide string (the strings of the cheats) to UTF-8.
		 *
		 * \param _wsText The string to convert.
		 * \return Returns the UTF-8 string.
		 */
		static std::string										ToUtf8( const std::wstring &_wsText );

		/**
		 * Converts a UTF-16 string to UTF-8.
		 *
		 * \param _u16sText The string to convert.
		 * \return Returns the UTF-8 string.
		 */
		static std::string										ToUtf8( const std::u16string &_u16sText );

		/**
		 * Converts a UTF-8 string to a UTF-16 wide string (the strings of the cheats).
		 *
		 * \param _sText The string to convert.
		 * \return Returns the UTF-16 wide string.
		 */
		static std::wstring										ToWide( const std::string &_sText );

		/**
		 * Converts a UTF-8 string to UTF-16.
		 *
		 * \param _sText The string to convert.
		 * \return Returns the UTF-16 string.
		 */
		static std::u16string									ToU16( const std::string &_sText );

		/**
		 * Replaces the Windows line breaks in a localized string with single line breaks.
		 *
		 * \param _sText The UTF-8 string.
		 * \return Returns the string with "\n" line breaks.
		 */
		static std::string										Lines( std::string _sText );


	protected :
		// == Members.
		CCheatManager *											m_pcmManager = nullptr;				/**< The cheat manager. */
		std::vector<LSN_ROW>									m_vRows;							/**< The rows of the tree. */
		std::vector<int>										m_vRoots;							/**< The indices of the top-level rows. */
		std::wstring											m_wsSearch;							/**< The lower-case search text. */


		// == Functions.
		/**
		 * Creates the text of the first column for a cheat.
		 *
		 * \param _ui32Idx The extended index of the cheat.
		 * \return Returns the UTF-16 text.
		 */
		std::wstring											CheatText( uint32_t _ui32Idx ) const;

		/**
		 * Creates the text of the Hotkey(s) column for a cheat.
		 *
		 * \param _ui32Idx The extended index of the cheat.
		 * \return Returns the UTF-8 text, or an empty string if the cheat has no hotkeys.
		 */
		std::string												HotkeyText( uint32_t _ui32Idx ) const;
	};


	/**
	 * Class CCheatEditModel
	 * \brief The platform-independent logic of the Add/Edit/Duplicate Cheat and Activate With Hotkey dialog.
	 *
	 * Description: The platform-independent logic of the Add/Edit/Duplicate Cheat and Activate With Hotkey dialog:  the texts of the
	 *	fields, keeping the two code boxes in step, the hotkey mode and keys, and validating and storing the result.
	 */
	class CCheatEditModel {
	public :
		/** The fields of the dialog that can be given the focus after an error. */
		enum LSN_FIELDS {
			LSN_F_NONE,															/**< No field. */
			LSN_F_TITLE,														/**< The Title field. */
			LSN_F_RAW,															/**< The AAAA:VV:CC codes. */
			LSN_F_KEY2,															/**< The Disable key. */
		};


		// == Members.
		LSN_CHEAT_ENTRY											ceEntry;							/**< The cheat being edited.  Holds the result after Apply(). */
		CCheatManager::LSN_ACTIVE_CHEAT							acActive;							/**< The enabled state and hotkeys of the cheat.  Holds the result after Apply(). */
		std::string												sTitle;								/**< The UTF-8 title of the dialog. */
		bool													bReadOnlyContent = false;			/**< If true, only the enabled state and hotkeys can change (built-in cheats in Activate With Hotkey). */


		// == Functions.
		/**
		 * Prepares the hotkey state from acActive.  Call after setting ceEntry and acActive.
		 */
		void													Begin();

		/**
		 * Gets the initial text of the Title field.
		 *
		 * \return Returns the UTF-8 title of the cheat.
		 */
		std::string												TitleText() const;

		/**
		 * Gets the initial text of the Description field.
		 *
		 * \return Returns the UTF-8 description (notes) of the cheat.
		 */
		std::string												NotesText() const;

		/**
		 * Gets the initial text of the Game Genie field.
		 *
		 * \return Returns the UTF-8 Game Genie codes, one per line.
		 */
		std::string												GameGenieText() const;

		/**
		 * Gets the initial text of the AAAA:VV:CC field.
		 *
		 * \return Returns the UTF-8 codes, one per line.
		 */
		std::string												RawText() const;

		/**
		 * Makes the text of one code field after the other one changes.  Each line of one field corresponds to the same line of the
		 *	other.  A code that cannot be a Game Genie code (an address below $8000) has a blank line on the Game Genie side, and editing
		 *	the Game Genie side keeps such codes.
		 *
		 * \param _sSrc The text of the field that changed.
		 * \param _sDst The current text of the other field.
		 * \param _bFromGameGenie If true, the Game Genie field changed and the AAAA:VV:CC field is updated, otherwise the reverse.
		 * \return Returns the new text of the other field.
		 */
		static std::string										SyncCodes( const std::string &_sSrc, const std::string &_sDst, bool _bFromGameGenie );

		/**
		 * Gets whether the hotkey is in Toggle mode.
		 *
		 * \return Returns true for Toggle mode, false for Enable/Disable mode.
		 */
		inline bool												ToggleMode() const { return m_bToggleMode; }

		/**
		 * Sets the hotkey mode.  Toggle mode drops the Disable key.
		 *
		 * \param _bToggle True for Toggle mode, false for Enable/Disable mode.
		 */
		void													SetToggleMode( bool _bToggle );

		/**
		 * Gets a hotkey.
		 *
		 * \param _iKey 1 for the Toggle/Enable key, 2 for the Disable key.
		 * \return Returns the key.
		 */
		const CCheatManager::LSN_CHEAT_KEY &					Key( int _iKey ) const { return (_iKey == 2) ? m_kKey2 : m_kKey1; }

		/**
		 * Sets a hotkey.
		 *
		 * \param _iKey 1 for the Toggle/Enable key, 2 for the Disable key.
		 * \param _kKey The key.
		 * \return Returns the UTF-8 error to show if the Enable and Disable keys would be the same, otherwise an empty string.
		 */
		std::string												SetKey( int _iKey, const CCheatManager::LSN_CHEAT_KEY &_kKey );

		/**
		 * Removes both hotkeys.
		 */
		void													ClearKeys();

		/**
		 * Determines whether any hotkey is assigned.
		 *
		 * \return Returns true if any hotkey is assigned.
		 */
		bool													HasKeys() const { return m_kKey1.ui32Code != 0 || m_kKey2.ui32Code != 0; }

		/**
		 * Gets the text of a hotkey button.
		 *
		 * \param _iKey 1 for the Toggle/Enable key, 2 for the Disable key.
		 * \return Returns the UTF-8 text of the key, or "(None)".
		 */
		std::string												KeyButtonText( int _iKey ) const;

		/**
		 * Gets the label of the first key.
		 *
		 * \return Returns "Toggle Key:" or "Enable Key:".
		 */
		std::string												Key1Label() const;

		/**
		 * Validates the fields and stores the cheat into ceEntry and acActive.
		 *
		 * \param _sTitle The UTF-8 text of the Title field.
		 * \param _sNotes The UTF-8 text of the Description field.
		 * \param _sGameGenie The UTF-8 text of the Game Genie field.
		 * \param _sRaw The UTF-8 text of the AAAA:VV:CC field.
		 * \param _bEnabled The state of the Enabled check box.
		 * \param _fFocus Set to the field to focus after an error.
		 * \return Returns the UTF-8 error to show, or an empty string if the cheat was stored.
		 */
		std::string												Apply( const std::string &_sTitle, const std::string &_sNotes, const std::string &_sGameGenie,
			const std::string &_sRaw, bool _bEnabled, LSN_FIELDS &_fFocus );

		/**
		 * Splits text into lines.
		 *
		 * \param _sText The text to split.
		 * \return Returns the lines (without line breaks).
		 */
		static std::vector<std::string>							SplitLines( const std::string &_sText );


	protected :
		// == Members.
		CCheatManager::LSN_CHEAT_KEY							m_kKey1;							/**< The Toggle key, or the Enable key in Enable/Disable mode. */
		CCheatManager::LSN_CHEAT_KEY							m_kKey2;							/**< The Disable key in Enable/Disable mode. */
		bool													m_bToggleMode = true;				/**< Whether the hotkey is in Toggle mode. */


		// == Functions.
		/**
		 * Determines if two hotkeys are the same key and modifiers.
		 *
		 * \param _kLeft The left operand.
		 * \param _kRight The right operand.
		 * \return Returns true if both keys are assigned and the key codes and modifiers match.
		 */
		static bool												SameKey( const CCheatManager::LSN_CHEAT_KEY &_kLeft, const CCheatManager::LSN_CHEAT_KEY &_kRight );
	};

}
