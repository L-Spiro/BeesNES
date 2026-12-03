#include "LSNPortableCheatsModel.h"
#include "LSNPortableInputModels.h"
#include "LSNPortableStrings.h"
#include "../File/LSNStdFile.h"
#include "../Utilities/LSNUtilities.h"

#include <EEExpEval.h>

#include <algorithm>
#include <cwchar>
#include <filesystem>
#include <format>
#include <map>
#include <set>

namespace lsn {

	namespace {

		/**
		 * Converts the text of a code (ASCII) from a UTF-8 field, replacing other characters with '?'.
		 *
		 * \param _sText The text to convert.
		 * \return Returns the ASCII text.
		 */
		std::string												Ascii( const std::string &_sText ) {
			std::string sRet;
			sRet.reserve( _sText.size() );
			for ( auto cThis : _sText ) { sRet.push_back( (uint8_t( cThis ) < 0x80) ? cThis : '?' ); }
			return sRet;
		}

		/**
		 * Determines whether a string is empty or only whitespace.
		 *
		 * \param _sText The text to check.
		 * \return Returns true if the text has no non-whitespace characters.
		 */
		bool													IsBlank( const std::string &_sText ) {
			return _sText.find_first_not_of( " \t\r\n" ) == std::string::npos;
		}

		/**
		 * Formats a localized string with arguments.
		 *
		 * \param _pcFormat The UTF-8 std::format string.
		 * \param _aArgs The arguments.
		 * \return Returns the formatted string, or the format string if formatting failed.
		 */
		template <typename ... _tArgs>
		std::string												Format( const char * _pcFormat, const _tArgs &... _aArgs ) {
			try {
				return std::vformat( std::string_view( _pcFormat ), std::make_format_args( _aArgs... ) );
			}
			catch ( ... ) { return std::string( _pcFormat ); }
		}

		/**
		 * Determines whether two cheats are the same (for import):  the same game, description, notes, and decoded codes.
		 *
		 * \param _ceA The left cheat.
		 * \param _ceB The right cheat.
		 * \return Returns true if the cheats are the same.
		 */
		bool													SameCheat( const LSN_CHEAT_ENTRY &_ceA, const LSN_CHEAT_ENTRY &_ceB ) {
			if ( _ceA.u16sFile != _ceB.u16sFile || _ceA.wsDescription != _ceB.wsDescription || _ceA.wsNotes != _ceB.wsNotes ||
				_ceA.vAddresses.size() != _ceB.vAddresses.size() ) { return false; }
			for ( size_t I = _ceA.vAddresses.size(); I--; ) {
				const auto & aA = _ceA.vAddresses[I];
				const auto & aB = _ceB.vAddresses[I];
				if ( aA.ui16Address != aB.ui16Address || aA.ui8Value != aB.ui8Value || aA.bUseCompare != aB.bUseCompare ||
					(aA.bUseCompare && aA.ui8CompareValue != aB.ui8CompareValue) ) { return false; }
			}
			return true;
		}

	}

	// == Functions.
	/**
	 * Sets the cheat manager and builds the rows.
	 *
	 * \param _pcmManager The cheat manager.
	 */
	void CCheatsModel::Init( CCheatManager * _pcmManager ) {
		m_pcmManager = _pcmManager;
		m_wsSearch = m_pcmManager ? CUtilities::ToLower( m_pcmManager->GetCheatSearch() ) : std::wstring();
		Rebuild();
	}

	/**
	 * Rebuilds the rows from the cheat manager, keeping the expanded states of games (by name) and the selected cheats.
	 */
	void CCheatsModel::Rebuild() {
		std::map<std::u16string, bool> mExpanded;
		std::set<uint32_t> sSelected;
		for ( const auto & rThis : m_vRows ) {
			if ( rThis.bGame ) { mExpanded[rThis.u16sGame] = rThis.bExpanded; }
			else if ( rThis.bSelected ) { sSelected.insert( rThis.ui32Idx ); }
		}
		m_vRows.clear();
		m_vRoots.clear();
		if ( !m_pcmManager ) { return; }
		try {
			auto sGames = m_pcmManager->GatherGamesWithFilter();
			// Gather the cheats of each game whose text contains the search string (case-insensitive).
			std::vector<std::u16string> vGames;
			std::vector<std::vector<std::pair<uint32_t, std::wstring>>> vGameCheats;
			for ( const auto & u16sGame : sGames ) {
				auto vCheats = m_pcmManager->GatherCheatsForGame( u16sGame );
				std::vector<std::pair<uint32_t, std::wstring>> vMatches;
				for ( auto ui32Idx : vCheats ) {
					std::wstring wsText = CheatText( ui32Idx );
					if ( !m_wsSearch.empty() && CUtilities::ToLower( wsText ).find( m_wsSearch ) == std::wstring::npos ) { continue; }
					vMatches.emplace_back( ui32Idx, std::move( wsText ) );
				}
				if ( vMatches.empty() && !m_wsSearch.empty() ) { continue; }
				vGames.push_back( u16sGame );
				vGameCheats.push_back( std::move( vMatches ) );
			}

			for ( size_t G = 0; G < vGames.size(); ++G ) {
				int iParent = -1;
				// If there is only one game after the filter and search, no need to add a hierarchy.  Just make a flat list.
				if ( vGames.size() > 1 ) {
					LSN_ROW rGame;
					rGame.sText = ToUtf8( vGames[G] );
					rGame.u16sGame = vGames[G];
					rGame.bGame = true;
					auto aFound = mExpanded.find( vGames[G] );
					rGame.bExpanded = (aFound != mExpanded.end()) && aFound->second;
					iParent = int( m_vRows.size() );
					m_vRoots.push_back( iParent );
					m_vRows.push_back( std::move( rGame ) );
				}
				for ( const auto & pThis : vGameCheats[G] ) {
					LSN_ROW rCheat;
					rCheat.sText = ToUtf8( pThis.second );
					rCheat.sHotkeys = HotkeyText( pThis.first );
					rCheat.u16sGame = vGames[G];
					rCheat.ui32Idx = pThis.first;
					rCheat.iParent = iParent;
					rCheat.bCustom = CCheatManager::IsCustom( pThis.first );
					rCheat.bSelected = sSelected.count( pThis.first ) != 0;
					int iRow = int( m_vRows.size() );
					if ( iParent >= 0 ) { m_vRows[iParent].vChildren.push_back( iRow ); }
					else { m_vRoots.push_back( iRow ); }
					m_vRows.push_back( std::move( rCheat ) );
				}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Updates the texts of the rows without rebuilding them (after cheats are enabled, disabled, edited, or have their hotkeys changed).
	 */
	void CCheatsModel::Refresh() {
		if ( !m_pcmManager ) { return; }
		try {
			for ( auto & rThis : m_vRows ) {
				if ( rThis.bGame || !m_pcmManager->IsValidIdx( rThis.ui32Idx ) ) { continue; }
				rThis.sText = ToUtf8( CheatText( rThis.ui32Idx ) );
				rThis.sHotkeys = HotkeyText( rThis.ui32Idx );
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Gets the filter (the game filter).
	 *
	 * \return Returns the UTF-8 filter.
	 */
	std::string CCheatsModel::Filter() const {
		return m_pcmManager ? ToUtf8( m_pcmManager->GetCheatFilter() ) : std::string();
	}

	/**
	 * Sets the filter (the game filter) and rebuilds the rows.
	 *
	 * \param _sFilter The UTF-8 filter.
	 */
	void CCheatsModel::SetFilter( const std::string &_sFilter ) {
		if ( !m_pcmManager ) { return; }
		std::wstring wsFilter = ToWide( _sFilter );
		if ( wsFilter == m_pcmManager->GetCheatFilter() ) { return; }
		m_pcmManager->SetCheatFilter( wsFilter );
		Rebuild();
	}

	/**
	 * Gets the search text.
	 *
	 * \return Returns the UTF-8 search text.
	 */
	std::string CCheatsModel::Search() const {
		return m_pcmManager ? ToUtf8( m_pcmManager->GetCheatSearch() ) : std::string();
	}

	/**
	 * Sets the search text and rebuilds the rows if it changed.
	 *
	 * \param _sSearch The UTF-8 search text.
	 */
	void CCheatsModel::SetSearch( const std::string &_sSearch ) {
		std::wstring wsText = ToWide( _sSearch );
		if ( m_pcmManager ) { m_pcmManager->SetCheatSearch( wsText ); }
		std::wstring wsSearch = CUtilities::ToLower( wsText );
		if ( wsSearch != m_wsSearch ) {
			m_wsSearch = std::move( wsSearch );
			Rebuild();
		}
	}

	/**
	 * Sets which rows are selected.
	 *
	 * \param _vRows The indices of the selected rows.
	 */
	void CCheatsModel::SetSelectedRows( const std::vector<int> &_vRows ) {
		for ( auto & rThis : m_vRows ) { rThis.bSelected = false; }
		for ( auto iRow : _vRows ) {
			if ( iRow >= 0 && size_t( iRow ) < m_vRows.size() ) { m_vRows[iRow].bSelected = true; }
		}
	}

	/**
	 * Sets whether a game row is expanded.
	 *
	 * \param _iRow The index of the row.
	 * \param _bExpanded Whether the row is expanded.
	 */
	void CCheatsModel::SetExpanded( int _iRow, bool _bExpanded ) {
		if ( _iRow >= 0 && size_t( _iRow ) < m_vRows.size() ) { m_vRows[_iRow].bExpanded = _bExpanded; }
	}

	/**
	 * Gets the extended indices of the selected cheats (game rows are not included).
	 *
	 * \return Returns the extended indices of the selected cheats.
	 */
	std::vector<uint32_t> CCheatsModel::SelectedCheats() const {
		std::vector<uint32_t> vRet;
		if ( !m_pcmManager ) { return vRet; }
		for ( const auto & rThis : m_vRows ) {
			if ( rThis.bSelected && !rThis.bGame && m_pcmManager->IsValidIdx( rThis.ui32Idx ) ) { vRet.push_back( rThis.ui32Idx ); }
		}
		return vRet;
	}

	/**
	 * Gets the text of the Codes box for the selection.
	 *
	 * \return Returns the UTF-8 text of the codes of the selected cheats.
	 */
	std::string CCheatsModel::CodesText() const {
		std::string sRet;
		if ( !m_pcmManager ) { return sRet; }
		try {
			auto vSelected = SelectedCheats();
			for ( auto ui32Idx : vSelected ) {
				const LSN_CHEAT_ENTRY & ceEntry = m_pcmManager->CheatByIdx( ui32Idx );
				if ( vSelected.size() > 1 ) {
					if ( sRet.size() ) { sRet += "\n\n"; }
					sRet += ToUtf8( ceEntry.wsDescription );
					sRet += ":\n";
				}
				for ( size_t J = 0; J < ceEntry.vAddresses.size(); ++J ) {
					const auto & aThis = ceEntry.vAddresses[J];
					if ( J > 0 ) { sRet += "\n"; }
					if ( ceEntry.ctType == LSN_CHEAT_ENTRY::LSN_CT_GAME_GENIE ) {
						if ( aThis.bUseCompare ) {
							sRet += std::format( "{}  ({:04X}:{:02X}:{:02X})", aThis.sCode, aThis.ui16Address, aThis.ui8Value, aThis.ui8CompareValue );
						}
						else {
							sRet += std::format( "{}    ({:04X}:{:02X})", aThis.sCode, aThis.ui16Address, aThis.ui8Value );
						}
					}
					else {
						sRet += aThis.sCode;
					}
				}
			}
		}
		catch ( ... ) {}
		return sRet;
	}

	/**
	 * Gets the text of the Notes box for the selection.
	 *
	 * \return Returns the UTF-8 text of the notes of the selected cheats.
	 */
	std::string CCheatsModel::NotesText() const {
		std::string sRet;
		if ( !m_pcmManager ) { return sRet; }
		try {
			auto vSelected = SelectedCheats();
			for ( auto ui32Idx : vSelected ) {
				const LSN_CHEAT_ENTRY & ceEntry = m_pcmManager->CheatByIdx( ui32Idx );
				if ( vSelected.size() > 1 ) {
					if ( sRet.size() ) { sRet += "\n\n"; }
					sRet += ToUtf8( ceEntry.wsDescription );
					sRet += ":\n";
				}
				sRet += Lines( ToUtf8( ceEntry.wsNotes ) );
			}
		}
		catch ( ... ) {}
		return sRet;
	}

	/**
	 * Determines whether Export Selected can be used.
	 *
	 * \return Returns true if any cheat is selected.
	 */
	bool CCheatsModel::CanExport() const {
		return !SelectedCheats().empty();
	}

	/**
	 * Determines whether Delete can be used (from the toolbar).
	 *
	 * \return Returns true if the selection includes a custom cheat.
	 */
	bool CCheatsModel::CanDelete() const {
		for ( auto ui32Idx : SelectedCheats() ) {
			if ( CCheatManager::IsCustom( ui32Idx ) ) { return true; }
		}
		return false;
	}

	/**
	 * Determines whether Duplicate can be used.
	 *
	 * \return Returns true if exactly one cheat is selected.
	 */
	bool CCheatsModel::CanDuplicate() const {
		return SelectedCheats().size() == 1;
	}

	/**
	 * Determines whether Edit can be used.
	 *
	 * \return Returns true if exactly one custom cheat is selected.
	 */
	bool CCheatsModel::CanEdit() const {
		auto vSelected = SelectedCheats();
		return vSelected.size() == 1 && CCheatManager::IsCustom( vSelected[0] );
	}

	/**
	 * Determines whether every selected cheat is custom.
	 *
	 * \return Returns true if at least one cheat is selected and all of the selected cheats are custom.
	 */
	bool CCheatsModel::AllSelectedCustom() const {
		auto vSelected = SelectedCheats();
		if ( vSelected.empty() ) { return false; }
		for ( auto ui32Idx : vSelected ) {
			if ( !CCheatManager::IsCustom( ui32Idx ) ) { return false; }
		}
		return true;
	}

	/**
	 * Determines whether every selected cheat is enabled (Activate then disables them).
	 *
	 * \return Returns true if at least one cheat is selected and all of the selected cheats are enabled.
	 */
	bool CCheatsModel::AllSelectedEnabled() const {
		auto vSelected = SelectedCheats();
		if ( vSelected.empty() || !m_pcmManager ) { return false; }
		for ( auto ui32Idx : vSelected ) {
			if ( !m_pcmManager->IsEnabled( ui32Idx ) ) { return false; }
		}
		return true;
	}

	/**
	 * Determines whether any selected cheat has a hotkey.
	 *
	 * \return Returns true if any selected cheat has a hotkey.
	 */
	bool CCheatsModel::AnySelectedHasHotkey() const {
		if ( !m_pcmManager ) { return false; }
		for ( auto ui32Idx : SelectedCheats() ) {
			CCheatManager::LSN_ACTIVE_CHEAT acState;
			if ( m_pcmManager->GetActiveCheat( ui32Idx, acState ) && acState.HasHotkey() ) { return true; }
		}
		return false;
	}

	/**
	 * Determines whether any cheat is enabled (for any ROM).
	 *
	 * \return Returns true if any cheat is enabled.
	 */
	bool CCheatsModel::AnyEnabled() const {
		return m_pcmManager && m_pcmManager->AnyEnabled();
	}

	/**
	 * Enables the selected cheats, or disables them if they are all enabled already.
	 *
	 * \return Returns the UTF-8 text describing the cheats that could not be enabled, or an empty string.
	 */
	std::string CCheatsModel::Activate() {
		if ( !m_pcmManager ) { return std::string(); }
		try {
			auto vIdx = SelectedCheats();
			if ( vIdx.empty() ) { return std::string(); }
			bool bAllEnabled = AllSelectedEnabled();
			std::vector<uint32_t> vConflicts;
			m_pcmManager->SetEnabled( vIdx, !bAllEnabled, vConflicts );
			m_pcmManager->CheatsChanged();
			Refresh();
			return ConflictText( vConflicts );
		}
		catch ( ... ) { return std::string(); }
	}

	/**
	 * Removes the hotkeys of the selected cheats.
	 *
	 * \return Returns true if any hotkey was removed.
	 */
	bool CCheatsModel::ClearHotkeys() {
		if ( !m_pcmManager ) { return false; }
		try {
			if ( !m_pcmManager->ClearHotkeys( SelectedCheats() ) ) { return false; }
			m_pcmManager->CheatsChanged();
			Refresh();
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Disables every enabled cheat (including cheats enabled for other ROMs).
	 *
	 * \return Returns true if any cheat was disabled.
	 */
	bool CCheatsModel::DisableAll() {
		if ( !m_pcmManager || !m_pcmManager->DisableAll() ) { return false; }
		m_pcmManager->CheatsChanged();
		Refresh();
		return true;
	}

	/**
	 * Deletes the selected custom cheats (built-in cheats in the selection are left alone).  The caller asks first.
	 *
	 * \return Returns true if any cheat was deleted.
	 */
	bool CCheatsModel::DeleteSelected() {
		if ( !m_pcmManager ) { return false; }
		try {
			auto vSelected = SelectedCheats();
			bool bRet = false;
			for ( auto I = vSelected.size(); I--; ) {
				if ( CCheatManager::IsCustom( vSelected[I] ) ) { bRet = m_pcmManager->DeleteCustomCheat( vSelected[I] ) || bRet; }
			}
			if ( bRet ) {
				m_pcmManager->CheatsChanged();
				Rebuild();
			}
			return bRet;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Expands the games that have enabled cheats and collapses the others, optionally selecting the enabled cheats.
	 *
	 * \param _bSelect If true, the enabled cheats become the selection.
	 */
	void CCheatsModel::RevealEnabled( bool _bSelect ) {
		if ( !m_pcmManager ) { return; }
		for ( auto & rThis : m_vRows ) {
			if ( rThis.bGame ) {
				bool bAny = false;
				for ( auto iChild : rThis.vChildren ) {
					if ( m_pcmManager->IsEnabled( m_vRows[iChild].ui32Idx ) ) {
						bAny = true;
						break;
					}
				}
				rThis.bExpanded = bAny;
				if ( _bSelect ) { rThis.bSelected = false; }
			}
			else if ( _bSelect ) {
				rThis.bSelected = m_pcmManager->IsEnabled( rThis.ui32Idx );
			}
		}
	}

	/**
	 * Selects one cheat, expanding its game.
	 *
	 * \param _ui32Idx The extended index of the cheat.
	 * \return Returns the index of the row of the cheat, or -1.
	 */
	int CCheatsModel::SelectCheat( uint32_t _ui32Idx ) {
		int iRet = -1;
		for ( size_t I = 0; I < m_vRows.size(); ++I ) {
			auto & rThis = m_vRows[I];
			rThis.bSelected = !rThis.bGame && rThis.ui32Idx == _ui32Idx;
			if ( rThis.bSelected ) {
				iRet = int( I );
				if ( rThis.iParent >= 0 ) { m_vRows[rThis.iParent].bExpanded = true; }
			}
		}
		return iRet;
	}

	/**
	 * Gets the game to which a new cheat is added:  the running game, else the game of the selection, else the only game shown,
	 *	else the filter text.
	 *
	 * \return Returns the name of the game for a new cheat.
	 */
	std::u16string CCheatsModel::GameForNewCheat() const {
		if ( !m_pcmManager ) { return std::u16string(); }
		try {
			if ( m_pcmManager->RunningGame().size() ) { return m_pcmManager->RunningGame(); }
			for ( const auto & rThis : m_vRows ) {
				if ( rThis.bSelected ) { return rThis.u16sGame; }
			}
			auto sGames = m_pcmManager->GatherGamesWithFilter();
			if ( sGames.size() == 1 ) { return (*sGames.begin()); }
			const auto & wsFilter = m_pcmManager->GetCheatFilter();
			return CUtilities::XStringToU16String( wsFilter.c_str(), wsFilter.size() );
		}
		catch ( ... ) { return std::u16string(); }
	}

	/**
	 * Makes the text that describes the cheats that could not be enabled because another enabled cheat uses the same address.
	 *
	 * \param _vIdx The extended indices of the cheats that could not be enabled.
	 * \return Returns the UTF-8 text, or an empty string.
	 */
	std::string CCheatsModel::ConflictText( const std::vector<uint32_t> &_vIdx ) const {
		std::string sRet;
		if ( !m_pcmManager ) { return sRet; }
		try {
			for ( auto ui32Idx : _vIdx ) {
				if ( !m_pcmManager->IsValidIdx( ui32Idx ) ) { continue; }
				const LSN_CHEAT_ENTRY & ceEntry = m_pcmManager->CheatByIdx( ui32Idx );
				uint32_t ui32Other = 0;
				uint16_t ui16Addr = 0;
				if ( !m_pcmManager->FindConflict( ui32Idx, ceEntry, ui32Other, ui16Addr ) || !m_pcmManager->IsValidIdx( ui32Other ) ) { continue; }
				std::string sMine = ToUtf8( ceEntry.wsDescription );
				std::string sTheirs = ToUtf8( m_pcmManager->CheatByIdx( ui32Other ).wsDescription );
				if ( sRet.size() ) { sRet += "\n\n"; }
				sRet += Format( CPortableStrings::m_pcCheatConflict, sMine, ui16Addr, sTheirs );
			}
		}
		catch ( ... ) {}
		return sRet;
	}

	/**
	 * Imports Mesen .JSON cheat files as custom cheats.  The name of each file (without its extension) is the game of its cheats.
	 *
	 * \param _vFiles The UTF-8 paths of the files.
	 * \param _bWarning Set to true if any file could not be read.
	 * \return Returns the UTF-8 report to show the user.
	 */
	std::string CCheatsModel::Import( const std::vector<std::string> &_vFiles, bool &_bWarning ) {
		_bWarning = false;
		if ( !m_pcmManager || _vFiles.empty() ) { return std::string(); }
		try {
			std::filesystem::path pFirst( reinterpret_cast<const char8_t *>(_vFiles[0].c_str()) );
			m_pcmManager->SetLastImportFolder( ToWide( reinterpret_cast<const char *>(pFirst.parent_path().u8string().c_str()) ) );

			size_t stImported = 0, stDuplicates = 0, stInvalid = 0;
			std::string sErrors;
			std::map<std::u16string, std::vector<LSN_CHEAT_ENTRY>> mExisting;
			for ( const auto & sFile : _vFiles ) {
				std::filesystem::path pFile( reinterpret_cast<const char8_t *>(sFile.c_str()) );
				std::vector<uint8_t> vJson;
				std::wstring wsError;
				std::string sError;
				std::vector<LSN_CHEAT_ENTRY> vCheats;
				if ( !CStdFile::LoadToMemory( pFile.u16string().c_str(), vJson ) ) { sError = CPortableStrings::m_pcFailedToOpenFile; }
				else {
					if ( vJson.size() >= 3 && vJson[0] == 0xEF && vJson[1] == 0xBB && vJson[2] == 0xBF ) { vJson.erase( vJson.begin(), vJson.begin() + 3 ); }
					vJson.push_back( 0 );
					vJson.push_back( 0 );
					// Errors about single codes are handled below (the cheat is skipped), so only a failure that loaded nothing is reported.
					if ( !CCheatConverter::LoadMesenJson( vJson, vCheats, pFile.filename().u16string(), wsError ) && vCheats.empty() ) {
						sError = Lines( ToUtf8( wsError ) );
					}
				}
				if ( sError.size() ) {
					if ( sErrors.size() ) { sErrors += "\n"; }
					sErrors += reinterpret_cast<const char *>(pFile.filename().u8string().c_str());
					sErrors += ": " + sError;
					continue;
				}

				for ( auto & ceThis : vCheats ) {
					// Every code must be a valid NES code (other systems' cheats and unsupported types are skipped).
					LSN_CHEAT_ENTRY ceNew = ceThis;
					ceNew.vAddresses.clear();
					ceNew.bEnabled = false;
					bool bAllGameGenie = true, bValid = ceThis.vAddresses.size() != 0;
					for ( size_t I = 0; I < ceThis.vAddresses.size() && bValid; ++I ) {
						LSN_CHEAT_ENTRY::LSN_ADDRESS aTmp;
						bool bGameGenie = false;
						bValid = CCheatConverter::ParseAnyCode( ceThis.vAddresses[I].sCode, aTmp, bGameGenie );
						bAllGameGenie = bAllGameGenie && bGameGenie;
						ceNew.vAddresses.push_back( std::move( aTmp ) );
					}
					if ( !bValid ) {
						++stInvalid;
						continue;
					}
					ceNew.ctType = bAllGameGenie ? LSN_CHEAT_ENTRY::LSN_CT_GAME_GENIE : LSN_CHEAT_ENTRY::LSN_CT_CUSTOM;

					auto aGame = mExisting.find( ceNew.u16sFile );
					if ( aGame == mExisting.end() ) {
						std::vector<LSN_CHEAT_ENTRY> vGame;
						for ( auto ui32Idx : m_pcmManager->GatherCheatsForGame( ceNew.u16sFile ) ) {
							vGame.push_back( m_pcmManager->CheatByIdx( ui32Idx ) );
						}
						aGame = mExisting.insert( std::make_pair( ceNew.u16sFile, std::move( vGame ) ) ).first;
					}
					bool bDuplicate = false;
					for ( const auto & ceOld : aGame->second ) {
						if ( SameCheat( ceOld, ceNew ) ) {
							bDuplicate = true;
							break;
						}
					}
					if ( bDuplicate ) {
						++stDuplicates;
						continue;
					}
					if ( m_pcmManager->AddCustomCheat( ceNew ) == LSN_CHEAT_MAN_INVALID_IDX ) {
						if ( sErrors.size() ) { sErrors += "\n"; }
						sErrors += CPortableStrings::m_pcOutOfMemory;
						break;
					}
					aGame->second.push_back( std::move( ceNew ) );
					++stImported;
				}
			}
			if ( stImported ) {
				m_pcmManager->CheatsChanged();
				Rebuild();
			}
			std::string sRet = Lines( Format( CPortableStrings::m_pcCheatImportDone, stImported, stDuplicates, stInvalid ) );
			if ( sErrors.size() ) {
				_bWarning = true;
				sRet += "\n\n" + sErrors;
			}
			return sRet;
		}
		catch ( ... ) {
			_bWarning = true;
			return CPortableStrings::m_pcOutOfMemory;
		}
	}

	/**
	 * Groups the selected cheats into the files Export Selected writes (one per game).
	 *
	 * \return Returns the files to write.
	 */
	std::vector<CCheatsModel::LSN_EXPORT_FILE> CCheatsModel::ExportFiles() const {
		std::vector<LSN_EXPORT_FILE> vRet;
		if ( !m_pcmManager ) { return vRet; }
		try {
			// Grouped by file name (two games could make the same file name once invalid characters are replaced).
			std::map<std::string, std::vector<LSN_CHEAT_ENTRY>> mFiles;
			for ( auto ui32Idx : SelectedCheats() ) {
				LSN_CHEAT_ENTRY ceEntry = m_pcmManager->CheatByIdx( ui32Idx );
				ceEntry.bEnabled = m_pcmManager->IsEnabled( ui32Idx );
				std::string sName = ToUtf8( ceEntry.u16sFile );
				for ( auto & cThis : sName ) {
					if ( uint8_t( cThis ) < uint8_t( ' ' ) || std::strchr( "<>:\"/\\|?*", cThis ) ) { cThis = '_'; }
				}
				while ( sName.size() && (sName.back() == '.' || sName.back() == ' ') ) { sName.pop_back(); }
				while ( sName.size() && sName.front() == '.' ) { sName.erase( sName.begin() ); }
				if ( sName.empty() ) { sName = CPortableStrings::m_pcCheatsTitle; }
				mFiles[sName+".json"].push_back( std::move( ceEntry ) );
			}
			for ( auto & aThis : mFiles ) {
				LSN_EXPORT_FILE efFile;
				efFile.sName = aThis.first;
				efFile.vCheats = std::move( aThis.second );
				vRet.push_back( std::move( efFile ) );
			}
		}
		catch ( ... ) { vRet.clear(); }
		return vRet;
	}

	/**
	 * Gets the names of the export files that already exist in a folder.
	 *
	 * \param _vFiles The files to write.
	 * \param _sFolder The UTF-8 path of the folder.
	 * \return Returns the UTF-8 names (one per line), or an empty string if none of the files exist.
	 */
	std::string CCheatsModel::ExistingFiles( const std::vector<LSN_EXPORT_FILE> &_vFiles, const std::string &_sFolder ) {
		std::string sRet;
		try {
			std::filesystem::path pFolder( reinterpret_cast<const char8_t *>(_sFolder.c_str()) );
			for ( const auto & efThis : _vFiles ) {
				std::error_code ecErr;
				if ( std::filesystem::exists( pFolder / std::filesystem::path( reinterpret_cast<const char8_t *>(efThis.sName.c_str()) ), ecErr ) ) {
					if ( sRet.size() ) { sRet += "\n"; }
					sRet += efThis.sName;
				}
			}
		}
		catch ( ... ) {}
		return sRet;
	}

	/**
	 * Writes export files to a folder.
	 *
	 * \param _vFiles The files to write.
	 * \param _sFolder The UTF-8 path of the folder.
	 * \param _bWarning Set to true if any file could not be written.
	 * \return Returns the UTF-8 report to show the user.
	 */
	std::string CCheatsModel::Export( const std::vector<LSN_EXPORT_FILE> &_vFiles, const std::string &_sFolder, bool &_bWarning ) {
		_bWarning = false;
		try {
			SetExportFolder( _sFolder );
			std::filesystem::path pFolder( reinterpret_cast<const char8_t *>(_sFolder.c_str()) );
			size_t stFiles = 0, stCheats = 0;
			std::string sErrors;
			for ( const auto & efThis : _vFiles ) {
				std::string sJson;
				if ( !CCheatConverter::CreateMesenJson( efThis.vCheats, sJson ) ) {
					_bWarning = true;
					return CPortableStrings::m_pcOutOfMemory;
				}
				std::filesystem::path pFile = pFolder / std::filesystem::path( reinterpret_cast<const char8_t *>(efThis.sName.c_str()) );
				if ( !CStdFile::WriteToFile( pFile.u16string().c_str(), reinterpret_cast<const uint8_t *>(sJson.data()), sJson.size() ) ) {
					if ( sErrors.size() ) { sErrors += "\n"; }
					sErrors += efThis.sName + ": " + CPortableStrings::m_pcFailedToWriteFile;
					continue;
				}
				++stFiles;
				stCheats += efThis.vCheats.size();
			}
			std::string sRet = Lines( Format( CPortableStrings::m_pcCheatExportDone, stCheats, stFiles ) );
			if ( sErrors.size() ) {
				_bWarning = true;
				sRet += "\n\n" + sErrors;
			}
			return sRet;
		}
		catch ( ... ) {
			_bWarning = true;
			return CPortableStrings::m_pcOutOfMemory;
		}
	}

	/**
	 * Gets the folder from which cheats were last imported.
	 *
	 * \return Returns the UTF-8 folder, or an empty string.
	 */
	std::string CCheatsModel::ImportFolder() const {
		return m_pcmManager ? ToUtf8( m_pcmManager->LastImportFolder() ) : std::string();
	}

	/**
	 * Gets the folder to which cheats were last exported.
	 *
	 * \return Returns the UTF-8 folder, or an empty string.
	 */
	std::string CCheatsModel::ExportFolder() const {
		return m_pcmManager ? ToUtf8( m_pcmManager->LastExportFolder() ) : std::string();
	}

	/**
	 * Sets the folder to which cheats were last exported.
	 *
	 * \param _sFolder The UTF-8 folder.
	 */
	void CCheatsModel::SetExportFolder( const std::string &_sFolder ) {
		if ( m_pcmManager ) { m_pcmManager->SetLastExportFolder( ToWide( _sFolder ) ); }
	}

	/**
	 * Gets the text of a hotkey (the modifiers and the name of the key).
	 *
	 * \param _kKey The hotkey.
	 * \return Returns the UTF-8 text of the hotkey, or an empty string if no key is assigned.
	 */
	std::string CCheatsModel::KeyText( const CCheatManager::LSN_CHEAT_KEY &_kKey ) {
		if ( !_kKey.ui32Code ) { return std::string(); }
		std::string sRet;
#ifdef __APPLE__
		// The order of the modifier symbols in macOS menus.
		if ( _kKey.ui8Modifiers & CCheatManager::LSN_KM_CONTROL ) { sRet += "⌃"; }
		if ( _kKey.ui8Modifiers & CCheatManager::LSN_KM_ALT ) { sRet += "⌥"; }
		if ( _kKey.ui8Modifiers & CCheatManager::LSN_KM_SHIFT ) { sRet += "⇧"; }
		if ( _kKey.ui8Modifiers & CCheatManager::LSN_KM_SUPER ) { sRet += "⌘"; }
#else
		if ( _kKey.ui8Modifiers & CCheatManager::LSN_KM_CONTROL ) { sRet += "Ctrl+"; }
		if ( _kKey.ui8Modifiers & CCheatManager::LSN_KM_ALT ) { sRet += "Alt+"; }
		if ( _kKey.ui8Modifiers & CCheatManager::LSN_KM_SHIFT ) { sRet += "Shift+"; }
		if ( _kKey.ui8Modifiers & CCheatManager::LSN_KM_SUPER ) { sRet += "Super+"; }
#endif	// #ifdef __APPLE__
		// The code is the native key code + 1, which is the LSN_KEY value of the key.
		sRet += CStdControllerModel::KeyName( uint16_t( _kKey.ui32Code ) );
		return sRet;
	}

	/**
	 * Converts a UTF-16 wide string (the strings of the cheats) to UTF-8.
	 *
	 * \param _wsText The string to convert.
	 * \return Returns the UTF-8 string.
	 */
	std::string CCheatsModel::ToUtf8( const std::wstring &_wsText ) {
		return ee::CExpEval::ToUtf8( _wsText );
	}

	/**
	 * Converts a UTF-16 string to UTF-8.
	 *
	 * \param _u16sText The string to convert.
	 * \return Returns the UTF-8 string.
	 */
	std::string CCheatsModel::ToUtf8( const std::u16string &_u16sText ) {
		return ee::CExpEval::ToUtf8( _u16sText );
	}

	/**
	 * Converts a UTF-8 string to a UTF-16 wide string (the strings of the cheats).
	 *
	 * \param _sText The string to convert.
	 * \return Returns the UTF-16 wide string.
	 */
	std::wstring CCheatsModel::ToWide( const std::string &_sText ) {
		return ee::CExpEval::ToUtf16<std::wstring>( _sText );
	}

	/**
	 * Converts a UTF-8 string to UTF-16.
	 *
	 * \param _sText The string to convert.
	 * \return Returns the UTF-16 string.
	 */
	std::u16string CCheatsModel::ToU16( const std::string &_sText ) {
		return ee::CExpEval::ToUtf16<std::u16string>( _sText );
	}

	/**
	 * Replaces the Windows line breaks in a localized string with single line breaks.
	 *
	 * \param _sText The UTF-8 string.
	 * \return Returns the string with "\n" line breaks.
	 */
	std::string CCheatsModel::Lines( std::string _sText ) {
		size_t stPos = 0;
		while ( (stPos = _sText.find( "\r\n", stPos )) != std::string::npos ) { _sText.erase( stPos, 1 ); }
		std::replace( _sText.begin(), _sText.end(), '\r', '\n' );
		return _sText;
	}

	/**
	 * Creates the text of the first column for a cheat.
	 *
	 * \param _ui32Idx The extended index of the cheat.
	 * \return Returns the UTF-16 text.
	 */
	std::wstring CCheatsModel::CheatText( uint32_t _ui32Idx ) const {
		const LSN_CHEAT_ENTRY & ceEntry = m_pcmManager->CheatByIdx( _ui32Idx );
		std::wstring wsText = m_pcmManager->IsEnabled( _ui32Idx ) ? L"■ " : L"□ ";
		if ( CCheatManager::IsCustom( _ui32Idx ) ) {
			wsText += ToWide( CPortableStrings::m_pcCheatCustomTag );
			wsText += L' ';
		}
		wsText += ceEntry.wsDescription;
		if ( ceEntry.wsNotes.size() ) {
			// One line in the tree.
			std::wstring wsNotes = ceEntry.wsNotes;
			std::replace( wsNotes.begin(), wsNotes.end(), L'\r', L' ' );
			std::replace( wsNotes.begin(), wsNotes.end(), L'\n', L' ' );
			wsText += L": ";
			wsText += wsNotes;
		}
		return wsText;
	}

	/**
	 * Creates the text of the Hotkey(s) column for a cheat.
	 *
	 * \param _ui32Idx The extended index of the cheat.
	 * \return Returns the UTF-8 text, or an empty string if the cheat has no hotkeys.
	 */
	std::string CCheatsModel::HotkeyText( uint32_t _ui32Idx ) const {
		std::string sRet;
		if ( !m_pcmManager ) { return sRet; }
		try {
			CCheatManager::LSN_ACTIVE_CHEAT acState;
			if ( !m_pcmManager->GetActiveCheat( _ui32Idx, acState ) || !acState.HasHotkey() ) { return sRet; }
			if ( acState.IsToggle() ) {
				if ( acState.kToggleOrEnable.ui32Code ) {
					sRet = std::string( CPortableStrings::m_pcCheatToggleColon ) + " " + KeyText( acState.kToggleOrEnable );
				}
			}
			else {
				if ( acState.kToggleOrEnable.ui32Code ) {
					sRet = std::string( CPortableStrings::m_pcCheatEnableColon ) + " " + KeyText( acState.kToggleOrEnable );
				}
				if ( acState.kDisable.ui32Code ) {
					if ( sRet.size() ) { sRet += "; "; }
					sRet += std::string( CPortableStrings::m_pcCheatDisableColon ) + " " + KeyText( acState.kDisable );
				}
			}
		}
		catch ( ... ) {}
		return sRet;
	}


	// == CCheatEditModel.
	/**
	 * Prepares the hotkey state from acActive.  Call after setting ceEntry and acActive.
	 */
	void CCheatEditModel::Begin() {
		m_bToggleMode = acActive.IsToggle();
		m_kKey1 = acActive.kToggleOrEnable;
		m_kKey2 = m_bToggleMode ? CCheatManager::LSN_CHEAT_KEY() : acActive.kDisable;
	}

	/**
	 * Gets the initial text of the Title field.
	 *
	 * \return Returns the UTF-8 title of the cheat.
	 */
	std::string CCheatEditModel::TitleText() const {
		return CCheatsModel::ToUtf8( ceEntry.wsDescription );
	}

	/**
	 * Gets the initial text of the Description field.
	 *
	 * \return Returns the UTF-8 description (notes) of the cheat.
	 */
	std::string CCheatEditModel::NotesText() const {
		return CCheatsModel::Lines( CCheatsModel::ToUtf8( ceEntry.wsNotes ) );
	}

	/**
	 * Gets the initial text of the Game Genie field.
	 *
	 * \return Returns the UTF-8 Game Genie codes, one per line.
	 */
	std::string CCheatEditModel::GameGenieText() const {
		std::string sRet;
		for ( size_t I = 0; I < ceEntry.vAddresses.size(); ++I ) {
			if ( I ) { sRet += "\n"; }
			const auto & aThis = ceEntry.vAddresses[I];
			if ( ceEntry.ctType == LSN_CHEAT_ENTRY::LSN_CT_GAME_GENIE && aThis.sCode.size() ) { sRet += aThis.sCode; }
			else { sRet += CCheatConverter::FormatGameGenie( aThis ); }
		}
		return sRet;
	}

	/**
	 * Gets the initial text of the AAAA:VV:CC field.
	 *
	 * \return Returns the UTF-8 codes, one per line.
	 */
	std::string CCheatEditModel::RawText() const {
		std::string sRet;
		for ( size_t I = 0; I < ceEntry.vAddresses.size(); ++I ) {
			if ( I ) { sRet += "\n"; }
			sRet += CCheatConverter::FormatRawCode( ceEntry.vAddresses[I] );
		}
		return sRet;
	}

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
	std::string CCheatEditModel::SyncCodes( const std::string &_sSrc, const std::string &_sDst, bool _bFromGameGenie ) {
		try {
			std::vector<std::string> vSrc = SplitLines( _sSrc );
			std::vector<std::string> vDst = SplitLines( _sDst );
			// Lines past the end of the Game Genie side can still hold codes that have no Game Genie form.
			size_t stLines = _bFromGameGenie ? std::max( vSrc.size(), vDst.size() ) : vSrc.size();
			std::vector<std::string> vOut;
			vOut.resize( stLines );
			for ( size_t I = 0; I < stLines; ++I ) {
				LSN_CHEAT_ENTRY::LSN_ADDRESS aAddr;
				bool bGameGenie;
				if ( I < vSrc.size() && CCheatConverter::ParseAnyCode( Ascii( vSrc[I] ), aAddr, bGameGenie ) ) {
					vOut[I] = _bFromGameGenie ? CCheatConverter::FormatRawCode( aAddr ) : CCheatConverter::FormatGameGenie( aAddr );
				}
				else if ( _bFromGameGenie && (I >= vSrc.size() || IsBlank( vSrc[I] )) && I < vDst.size() ) {
					// A blank Game Genie line can stand for a code that has no Game Genie form.  Keep it.
					LSN_CHEAT_ENTRY::LSN_ADDRESS aOld;
					bool bOldGameGenie;
					if ( CCheatConverter::ParseAnyCode( Ascii( vDst[I] ), aOld, bOldGameGenie ) && CCheatConverter::FormatGameGenie( aOld ).empty() ) {
						vOut[I] = vDst[I];
					}
				}
			}
			// Drop trailing blank lines that only exist because of the line matching.
			while ( vOut.size() > vSrc.size() && vOut.size() && IsBlank( vOut.back() ) ) { vOut.pop_back(); }

			std::string sOut;
			for ( size_t I = 0; I < vOut.size(); ++I ) {
				if ( I ) { sOut += "\n"; }
				sOut += vOut[I];
			}
			return sOut;
		}
		catch ( ... ) { return _sDst; }
	}

	/**
	 * Sets the hotkey mode.  Toggle mode drops the Disable key.
	 *
	 * \param _bToggle True for Toggle mode, false for Enable/Disable mode.
	 */
	void CCheatEditModel::SetToggleMode( bool _bToggle ) {
		if ( _bToggle == m_bToggleMode ) { return; }
		m_bToggleMode = _bToggle;
		// One key now; the Disable key would otherwise be kept invisibly.
		if ( m_bToggleMode ) { m_kKey2 = CCheatManager::LSN_CHEAT_KEY(); }
	}

	/**
	 * Sets a hotkey.
	 *
	 * \param _iKey 1 for the Toggle/Enable key, 2 for the Disable key.
	 * \param _kKey The key.
	 * \return Returns the UTF-8 error to show if the Enable and Disable keys would be the same, otherwise an empty string.
	 */
	std::string CCheatEditModel::SetKey( int _iKey, const CCheatManager::LSN_CHEAT_KEY &_kKey ) {
		if ( !_kKey.ui32Code ) { return std::string(); }
		CCheatManager::LSN_CHEAT_KEY & kTarget = (_iKey == 2) ? m_kKey2 : m_kKey1;
		const CCheatManager::LSN_CHEAT_KEY & kOther = (_iKey == 2) ? m_kKey1 : m_kKey2;
		// The same key for both would really be a Toggle key.
		if ( !m_bToggleMode && SameKey( _kKey, kOther ) ) { return CPortableStrings::m_pcCheatErrSameKey; }
		kTarget = _kKey;
		return std::string();
	}

	/**
	 * Removes both hotkeys.
	 */
	void CCheatEditModel::ClearKeys() {
		m_kKey1 = m_kKey2 = CCheatManager::LSN_CHEAT_KEY();
	}

	/**
	 * Gets the text of a hotkey button.
	 *
	 * \param _iKey 1 for the Toggle/Enable key, 2 for the Disable key.
	 * \return Returns the UTF-8 text of the key, or "(None)".
	 */
	std::string CCheatEditModel::KeyButtonText( int _iKey ) const {
		const auto & kKey = Key( _iKey );
		if ( !kKey.ui32Code ) { return CPortableStrings::m_pcCheatNoHotkey; }
		return CCheatsModel::KeyText( kKey );
	}

	/**
	 * Gets the label of the first key.
	 *
	 * \return Returns "Toggle Key:" or "Enable Key:".
	 */
	std::string CCheatEditModel::Key1Label() const {
		return m_bToggleMode ? CPortableStrings::m_pcCheatToggleKey : CPortableStrings::m_pcCheatEnableKey;
	}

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
	std::string CCheatEditModel::Apply( const std::string &_sTitle, const std::string &_sNotes, const std::string &_sGameGenie,
		const std::string &_sRaw, bool _bEnabled, LSN_FIELDS &_fFocus ) {
		_fFocus = LSN_F_NONE;
		if ( bReadOnlyContent ) {
			if ( !m_bToggleMode && SameKey( m_kKey1, m_kKey2 ) ) {
				_fFocus = LSN_F_KEY2;
				return CPortableStrings::m_pcCheatErrSameKey;
			}
			acActive.bEnabled = _bEnabled;
			acActive.bToggle = m_bToggleMode;
			acActive.kToggleOrEnable = m_kKey1;
			acActive.kDisable = m_bToggleMode ? CCheatManager::LSN_CHEAT_KEY() : m_kKey2;
			return std::string();
		}

		try {
			std::string sTitle = _sTitle;
			{
				size_t stStart = sTitle.find_first_not_of( " \t\r\n" );
				if ( stStart == std::string::npos ) {
					_fFocus = LSN_F_TITLE;
					return CPortableStrings::m_pcCheatErrNoTitle;
				}
				size_t stEnd = sTitle.find_last_not_of( " \t\r\n" );
				sTitle = sTitle.substr( stStart, stEnd - stStart + 1 );
			}

			// The AAAA:VV:CC side is the authority; the Game Genie side only decides whether the codes are kept as Game Genie codes.
			std::vector<std::string> vRaw = SplitLines( _sRaw );
			std::vector<std::string> vGg = SplitLines( _sGameGenie );
			std::vector<LSN_CHEAT_ENTRY::LSN_ADDRESS> vCodes;
			bool bAllGameGenie = true;
			for ( size_t I = 0; I < vRaw.size(); ++I ) {
				if ( IsBlank( vRaw[I] ) ) { continue; }
				LSN_CHEAT_ENTRY::LSN_ADDRESS aAddr;
				bool bGameGenie;
				if ( !CCheatConverter::ParseAnyCode( Ascii( vRaw[I] ), aAddr, bGameGenie ) ) {
					size_t stLine = I + 1;
					_fFocus = LSN_F_RAW;
					return Format( CPortableStrings::m_pcCheatErrBadCode, stLine, vRaw[I] );
				}
				LSN_CHEAT_ENTRY::LSN_ADDRESS aGg;
				bool bGgIsGameGenie = false;
				if ( I < vGg.size() && CCheatConverter::ParseAnyCode( Ascii( vGg[I] ), aGg, bGgIsGameGenie ) && bGgIsGameGenie &&
					aGg.ui16Address == aAddr.ui16Address && aGg.ui8Value == aAddr.ui8Value && aGg.bUseCompare == aAddr.bUseCompare &&
					(!aAddr.bUseCompare || aGg.ui8CompareValue == aAddr.ui8CompareValue) ) {
					aAddr.sCode = aGg.sCode;
				}
				else {
					bAllGameGenie = false;
				}
				vCodes.push_back( aAddr );
			}
			if ( vCodes.empty() ) {
				_fFocus = LSN_F_RAW;
				return CPortableStrings::m_pcCheatErrNoCodes;
			}
			if ( !bAllGameGenie ) {
				for ( auto & aThis : vCodes ) { aThis.sCode = CCheatConverter::FormatRawCode( aThis ); }
			}
			if ( !m_bToggleMode && SameKey( m_kKey1, m_kKey2 ) ) {
				_fFocus = LSN_F_KEY2;
				return CPortableStrings::m_pcCheatErrSameKey;
			}

			ceEntry.wsDescription = CCheatsModel::ToWide( sTitle );
			ceEntry.wsNotes = CCheatsModel::ToWide( _sNotes );
			ceEntry.vAddresses = std::move( vCodes );
			ceEntry.ctType = bAllGameGenie ? LSN_CHEAT_ENTRY::LSN_CT_GAME_GENIE : LSN_CHEAT_ENTRY::LSN_CT_CUSTOM;
			ceEntry.bEnabled = _bEnabled;

			acActive.bEnabled = ceEntry.bEnabled;
			acActive.bToggle = m_bToggleMode;
			acActive.kToggleOrEnable = m_kKey1;
			acActive.kDisable = m_bToggleMode ? CCheatManager::LSN_CHEAT_KEY() : m_kKey2;
			return std::string();
		}
		catch ( ... ) { return CPortableStrings::m_pcOutOfMemory; }
	}

	/**
	 * Splits text into lines.
	 *
	 * \param _sText The text to split.
	 * \return Returns the lines (without line breaks).
	 */
	std::vector<std::string> CCheatEditModel::SplitLines( const std::string &_sText ) {
		std::vector<std::string> vRet;
		std::string sLine;
		for ( size_t I = 0; I < _sText.size(); ++I ) {
			if ( _sText[I] == '\r' ) { continue; }
			if ( _sText[I] == '\n' ) {
				vRet.push_back( sLine );
				sLine.clear();
				continue;
			}
			sLine.push_back( _sText[I] );
		}
		if ( sLine.size() || (_sText.size() && _sText.back() == '\n') ) { vRet.push_back( sLine ); }
		return vRet;
	}

	/**
	 * Determines if two hotkeys are the same key and modifiers.
	 *
	 * \param _kLeft The left operand.
	 * \param _kRight The right operand.
	 * \return Returns true if both keys are assigned and the key codes and modifiers match.
	 */
	bool CCheatEditModel::SameKey( const CCheatManager::LSN_CHEAT_KEY &_kLeft, const CCheatManager::LSN_CHEAT_KEY &_kRight ) {
		return _kLeft.ui32Code != 0 && _kLeft.ui32Code == _kRight.ui32Code && _kLeft.ui8Modifiers == _kRight.ui8Modifiers;
	}

}
