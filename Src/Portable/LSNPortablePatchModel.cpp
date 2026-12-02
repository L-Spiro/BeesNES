#include "LSNPortablePatchModel.h"
#include "LSNPortableStrings.h"
#include "../Crc/LSNCrc.h"
#include "../File/LSNStdFile.h"
#include "../File/LSNZipFile.h"
#include "../Patching/LSNBpsFile.h"
#include "../Patching/LSNIpsFile.h"
#include "../System/LSNSystemBase.h"
#include "../Utilities/LSNStream.h"
#include "../Utilities/LSNUtilities.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <format>

namespace lsn {

	namespace {

		/**
		 * Converts a string to lower case (ASCII).
		 *
		 * \param _sText The string to convert.
		 * \return Returns the lower-case string.
		 */
		std::string												Lower( std::string _sText ) {
			for ( auto & cThis : _sText ) { cThis = char( std::tolower( static_cast<unsigned char>(cThis) ) ); }
			return _sText;
		}

		/**
		 * Converts a string to upper case (ASCII).
		 *
		 * \param _sText The string to convert.
		 * \return Returns the upper-case string.
		 */
		std::string												Upper( std::string _sText ) {
			for ( auto & cThis : _sText ) { cThis = char( std::toupper( static_cast<unsigned char>(cThis) ) ); }
			return _sText;
		}

		/**
		 * Replaces every occurrence of a substring.
		 *
		 * \param _sText The string in which to replace.
		 * \param _sFind The substring to find.
		 * \param _sWith The replacement.
		 * \return Returns the string with the replacements.
		 */
		std::string												Replace( std::string _sText, const std::string &_sFind, const std::string &_sWith ) {
			if ( _sFind.empty() ) { return _sText; }
			size_t sPos = 0;
			while ( (sPos = _sText.find( _sFind, sPos )) != std::string::npos ) {
				_sText.replace( sPos, _sFind.size(), _sWith );
				sPos += _sWith.size();
			}
			return _sText;
		}

		/**
		 * Splits a path into its folder and file names (on either kind of slash).
		 *
		 * \param _sText The path to split.
		 * \return Returns the names, without empty ones.
		 */
		std::vector<std::string>								Tokenize( const std::string &_sText ) {
			std::vector<std::string> vRet;
			std::string sCur;
			for ( char cThis : _sText ) {
				if ( cThis == '/' || cThis == '\\' ) {
					if ( sCur.size() ) { vRet.push_back( sCur ); }
					sCur.clear();
				}
				else { sCur.push_back( cThis ); }
			}
			if ( sCur.size() ) { vRet.push_back( sCur ); }
			return vRet;
		}

		/**
		 * Converts a UTF-8 string to a path.
		 *
		 * \param _sPath The UTF-8 path.
		 * \return Returns the path.
		 */
		std::filesystem::path									PathOf( const std::string &_sPath ) {
			return std::filesystem::path( std::u8string( _sPath.begin(), _sPath.end() ) );
		}

		/**
		 * Converts a path to a UTF-8 string.
		 *
		 * \param _pPath The path.
		 * \return Returns the UTF-8 path.
		 */
		std::string												Str( const std::filesystem::path &_pPath ) {
			std::u8string u8Tmp = _pPath.u8string();
			return std::string( u8Tmp.begin(), u8Tmp.end() );
		}

	}

	/**
	 * Sets the options that hold the folders used by the Patch window.
	 *
	 * \param _poOptions The options.
	 */
	void CPatchModel::Init( LSN_OPTIONS * _poOptions ) {
		m_poOptions = _poOptions;
	}

	/**
	 * Gets the ROM path to use for a chosen file and remembers its folder.  A ZIP file with exactly one ROM becomes "archive.zip{rom.nes}".
	 *
	 * \param _sFile The UTF-8 path of the chosen file.
	 * \return Returns the ROM path, or an empty string if a ZIP file does not hold exactly one ROM.
	 */
	std::string CPatchModel::RomPathForFile( const std::string &_sFile ) {
		std::string sRet;
		try {
			const std::filesystem::path pFile = PathOf( _sFile );
			m_poOptions->wsInRomInitPath = pFile.parent_path().wstring();
			CZipFile zfFile;
			if ( zfFile.Open( pFile ) && zfFile.IsArchive() ) {
				std::vector<std::u16string> vFiles;
				zfFile.GatherArchiveFiles( vFiles, u".nes" );
				if ( vFiles.size() == 1 ) { sRet = _sFile + "{" + ToUtf8( vFiles[0] ) + "}"; }
			}
			else { sRet = _sFile; }
		}
		catch ( ... ) {}
		return sRet;
	}

	/**
	 * Loads the ROM to patch (from a file or from inside a ZIP file) and computes its checksums.
	 *
	 * \param _sPath The UTF-8 ROM path.
	 */
	void CPatchModel::SetRomPath( const std::string &_sPath ) {
		m_vPatchRomFile.clear();
		m_u16RomPath.clear();
		try {
			if ( _sPath.size() && _sPath.back() == '}' ) {
				const size_t sBrace = _sPath.rfind( '{' );
				if ( sBrace != std::string::npos ) {
					CZipFile zfFile;
					if ( zfFile.Open( PathOf( _sPath.substr( 0, sBrace ) ) ) && zfFile.IsArchive() ) {
						zfFile.ExtractToMemory( ToUtf16( _sPath.substr( sBrace + 1, _sPath.size() - sBrace - 2 ) ), m_vPatchRomFile );
					}
				}
			}
			else if ( _sPath.size() ) {
				CStdFile sfFile;
				if ( sfFile.Open( PathOf( _sPath ) ) ) { sfFile.LoadToMemory( m_vPatchRomFile ); }
			}
			m_u16RomPath = ToUtf16( _sPath );
			LSN_ROM rRom;
			if ( m_vPatchRomFile.size() && CSystemBase::LoadRom( m_vPatchRomFile, rRom, m_u16RomPath ) ) {
				m_rRomInfo = rRom;
				m_ui32FullCrc = CCrc::GetCrc( m_vPatchRomFile.data(), m_vPatchRomFile.size() );
			}
			else {
				m_vPatchRomFile.clear();
			}
		}
		catch ( ... ) { m_vPatchRomFile.clear(); }
	}

	/**
	 * Loads the patches in a patch file or ZIP file and builds the tree of patches.
	 *
	 * \param _sFile The UTF-8 path of the patch file.
	 * \return Returns true if at least one patch was loaded.
	 */
	bool CPatchModel::LoadPatches( const std::string &_sFile ) {
		try {
			const std::filesystem::path pFile = PathOf( _sFile );
			m_poOptions->wsPatchInitPath = pFile.parent_path().wstring();
			size_t sBpsStart = 1, sTxtStart = 1;
			std::vector<LSN_PATCH_INFO> vInfo;
			CZipFile zfFile;
			if ( zfFile.Open( pFile ) && zfFile.IsArchive() ) {
				std::vector<std::u16string> vFiles;
				std::vector<std::vector<uint8_t>> vPatchImage;
				try {
					zfFile.ExtractToMemory( vFiles, vPatchImage, u".ips" );
					sBpsStart = vFiles.size();
					zfFile.ExtractToMemory( vFiles, vPatchImage, u".bps" );
					sTxtStart = vFiles.size();
					zfFile.ExtractToMemory( vFiles, vPatchImage, u".txt" );
					zfFile.ExtractToMemory( vFiles, vPatchImage, u".md" );
				}
				catch ( ... ) {}
				vInfo.resize( std::min( vFiles.size(), vPatchImage.size() ) );
				for ( size_t I = 0; I < vInfo.size(); ++I ) {
					vInfo[I].u16FullPath = ToUtf16( _sFile ) + u'{' + vFiles[I] + u'}';
					vInfo[I].vLoadedPatchFile = std::move( vPatchImage[I] );
				}
			}
			else {
				zfFile.Close();
				CStdFile sfFile;
				if ( !sfFile.Open( pFile ) ) { return false; }
				vInfo.resize( 1 );
				vInfo[0].u16FullPath = ToUtf16( _sFile );
				const std::string sExt = Lower( Str( pFile.extension() ) );
				if ( sExt == ".bps" ) { sBpsStart = 0; }
				else if ( sExt == ".txt" || sExt == ".md" ) { sTxtStart = 0; }
				sfFile.LoadToMemory( vInfo[0].vLoadedPatchFile );
			}
			for ( size_t I = 0; I < vInfo.size(); ++I ) {
				LSN_PATCH_INFO & piThis = vInfo[I];
				piThis.ui32PatchCrc = CCrc::GetCrc( piThis.vLoadedPatchFile.data(), piThis.vLoadedPatchFile.size() );
				if ( I < sTxtStart && piThis.vLoadedPatchFile.size() >= 4 ) {
					piThis.ui32PatchCrcMinus4 = CCrc::GetCrc( piThis.vLoadedPatchFile.data(), piThis.vLoadedPatchFile.size() - 4 );
				}
				if ( I >= sBpsStart && I < sTxtStart && piThis.vLoadedPatchFile.size() >= 12 ) {
					const uint8_t * pui8Crc = &piThis.vLoadedPatchFile[piThis.vLoadedPatchFile.size()-12];
					piThis.ui32Crc = uint32_t( pui8Crc[0] ) | (uint32_t( pui8Crc[1] ) << 8) | (uint32_t( pui8Crc[2] ) << 16) | (uint32_t( pui8Crc[3] ) << 24);
				}
				if ( I >= sTxtStart ) {
					piThis.bIsText = true;
					piThis.sText.assign( piThis.vLoadedPatchFile.begin(), piThis.vLoadedPatchFile.end() );
					const size_t sNul = piThis.sText.find( '\0' );
					if ( sNul != std::string::npos ) { piThis.sText.resize( sNul ); }
				}
				std::string sTmp = ToUtf8( piThis.u16FullPath );
				sTmp = Replace( sTmp, "{", "/" );
				sTmp = Replace( sTmp, "}", "" );
				piThis.vTokenizedFolders = Tokenize( sTmp );
			}
			m_vPatchInfo = std::move( vInfo );

			std::vector<LSN_TREE_ITEM> vTree;
			for ( size_t I = 0; I < m_vPatchInfo.size(); ++I ) {
				std::vector<LSN_TREE_ITEM> * pvItems = &vTree;
				LSN_TREE_ITEM * ptiItem = nullptr;
				for ( const auto & sPart : m_vPatchInfo[I].vTokenizedFolders ) {
					ptiItem = FindItem( (*pvItems), sPart );
					if ( !ptiItem ) {
						pvItems->push_back( LSN_TREE_ITEM() );
						ptiItem = &pvItems->back();
						ptiItem->sName = sPart;
					}
					pvItems = &ptiItem->vChildren;
				}
				if ( ptiItem ) { ptiItem->sIdx = I; }
			}
			Simplify( vTree );
			m_vNodes.clear();
			AddNodes( vTree, -1, 0 );
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Gets the checksums and other information about the loaded ROM.
	 *
	 * \return Returns label/value pairs, or nothing if no ROM is loaded.
	 */
	std::vector<std::pair<std::string, std::string>> CPatchModel::InfoLines() const {
		std::vector<std::pair<std::string, std::string>> vRet;
		if ( !RomLoaded() ) { return vRet; }
		try {
			vRet.push_back( { CPortableStrings::m_pcPatchFullCrc, std::format( "{:08X}", m_ui32FullCrc ) } );
			vRet.push_back( { CPortableStrings::m_pcPatchHeaderlessCrc, std::format( "{:08X}", m_rRomInfo.riInfo.ui32HeaderlessCrc ) } );
			vRet.push_back( { CPortableStrings::m_pcPatchRomCrc, std::format( "{:08X}", m_rRomInfo.riInfo.ui32Crc ) } );
			vRet.push_back( { CPortableStrings::m_pcPatchMd5, Upper( CMd5::ToString<std::string>( m_rRomInfo.riInfo.mhMd5 ) ) } );
			vRet.push_back( { CPortableStrings::m_pcPatchHeaderlessMd5, Upper( CMd5::ToString<std::string>( m_rRomInfo.riInfo.mhHeaderlessMd5 ) ) } );
			const size_t sPgm = m_rRomInfo.vPrgRom.size(), sChr = m_rRomInfo.vChrRom.size();
			const double dPgm = sPgm / 1024.0, dChr = sChr / 1024.0;
			vRet.push_back( { CPortableStrings::m_pcPatchPgmSize, std::vformat( std::string_view( CPortableStrings::m_pcPatchSizeFormat ), std::make_format_args( sPgm, dPgm ) ) } );
			vRet.push_back( { CPortableStrings::m_pcPatchChrSize, std::vformat( std::string_view( CPortableStrings::m_pcPatchSizeFormat ), std::make_format_args( sChr, dChr ) ) } );
			const char * pcMirror = "";
			switch ( m_rRomInfo.riInfo.mmMirroring ) {
				case LSN_MM_VERTICAL : { pcMirror = CPortableStrings::m_pcPatchVertical; break; }
				case LSN_MM_HORIZONTAL : { pcMirror = CPortableStrings::m_pcPatchHorizontal; break; }
				case LSN_MM_4_SCREENS : { pcMirror = CPortableStrings::m_pcPatch4Screens; break; }
				case LSN_MM_1_SCREEN_A : { pcMirror = CPortableStrings::m_pcPatchScreenA; break; }
				case LSN_MM_1_SCREEN_B : { pcMirror = CPortableStrings::m_pcPatchScreenB; break; }
				default : {}
			}
			vRet.push_back( { CPortableStrings::m_pcPatchMirroring, pcMirror } );
		}
		catch ( ... ) {}
		return vRet;
	}

	/**
	 * Gets the nodes that are visible (whose parents are all expanded), in order.
	 *
	 * \return Returns the indices of the visible nodes.
	 */
	std::vector<int> CPatchModel::VisibleRows() const {
		std::vector<int> vRet;
		for ( size_t I = 0; I < m_vNodes.size(); ++I ) {
			bool bVisible = true;
			for ( int iP = m_vNodes[I].iParent; iP >= 0; iP = m_vNodes[size_t( iP )].iParent ) {
				if ( !m_vNodes[size_t( iP )].bExpanded ) {
					bVisible = false;
					break;
				}
			}
			if ( bVisible ) { vRet.push_back( int( I ) ); }
		}
		return vRet;
	}

	/**
	 * Gets the color that shows how well a patch matches the loaded ROM.
	 *
	 * \param _iNode The node index.
	 * \return Returns the color of the node.
	 */
	CPatchModel::LSN_COLORS CPatchModel::Color( int _iNode ) const {
		const size_t sIdx = m_vNodes[size_t( _iNode )].sIdx;
		if ( sIdx >= m_vPatchInfo.size() ) { return LSN_PC_NONE; }
		const LSN_PATCH_INFO & piThis = m_vPatchInfo[sIdx];
		if ( piThis.bIsText ) { return LSN_PC_TEXT; }
		if ( piThis.ui32Crc ) {
			if ( !RomLoaded() ) { return LSN_PC_NO_ROM; }
			return CrcMatch( piThis.ui32Crc ) ? LSN_PC_MATCH : LSN_PC_NO_MATCH;
		}
		return SiblingHasTextReferenceToCrc( _iNode ) ? LSN_PC_LIKELY : LSN_PC_UNKNOWN;
	}

	/**
	 * Converts a patch color to RGBA.
	 *
	 * \param _cColor The color.
	 * \return Returns the color as 0xRRGGBBAA.
	 */
	uint32_t CPatchModel::ColorRgba( LSN_COLORS _cColor ) {
		switch ( _cColor ) {
			case LSN_PC_MATCH : { return 0x9FFF40CF; }
			case LSN_PC_NO_MATCH : { return 0xFF8080CF; }
			case LSN_PC_NO_ROM : {}				LSN_FALLTHROUGH
			case LSN_PC_UNKNOWN : { return 0xFFC6AACF; }
			case LSN_PC_LIKELY : { return 0xD5FFAACF; }
			case LSN_PC_TEXT : { return 0xE0E0E03F; }
			default : { return 0x00000000; }
		}
	}

	/**
	 * Expands or collapses a node.
	 *
	 * \param _iNode The node index.
	 * \param _bExpanded True to expand the node.
	 */
	void CPatchModel::SetExpanded( int _iNode, bool _bExpanded ) {
		if ( _iNode >= 0 && size_t( _iNode ) < m_vNodes.size() ) { m_vNodes[size_t( _iNode )].bExpanded = _bExpanded; }
	}

	/**
	 * Selects or deselects a node.
	 *
	 * \param _iNode The node index.
	 * \param _bSelected True to select the node.
	 */
	void CPatchModel::SetSelected( int _iNode, bool _bSelected ) {
		if ( _iNode >= 0 && size_t( _iNode ) < m_vNodes.size() ) { m_vNodes[size_t( _iNode )].bSelected = _bSelected; }
	}

	/**
	 * Deselects every node.
	 */
	void CPatchModel::ClearSelection() {
		for ( auto & nThis : m_vNodes ) { nThis.bSelected = false; }
	}

	/**
	 * Gets the selected nodes.
	 *
	 * \return Returns the indices of the selected nodes.
	 */
	std::vector<int> CPatchModel::Selected() const {
		std::vector<int> vRet;
		for ( size_t I = 0; I < m_vNodes.size(); ++I ) {
			if ( m_vNodes[I].bSelected ) { vRet.push_back( int( I ) ); }
		}
		return vRet;
	}

	/**
	 * Expands the folders that contain patches compatible with the loaded ROM and collapses the others.
	 *
	 * \param _bSelect True to also select the compatible patches.
	 */
	void CPatchModel::RevealCompatible( bool _bSelect ) {
		for ( size_t I = 0; I < m_vNodes.size(); ++I ) {
			const bool bCompat = IsCompatible( int( I ) );
			m_vNodes[I].bExpanded = bCompat;
			if ( _bSelect ) { m_vNodes[I].bSelected = bCompat && m_vNodes[I].vChildren.empty(); }
		}
	}

	/**
	 * Expands the folders that contain patches with checksums and collapses the others.
	 */
	void CPatchModel::RevealCrc() {
		for ( size_t I = 0; I < m_vNodes.size(); ++I ) { m_vNodes[I].bExpanded = HasCheckSumPatch( int( I ) ); }
	}

	/**
	 * Expands the selected nodes.
	 */
	void CPatchModel::ExpandSelected() {
		for ( auto & nThis : m_vNodes ) {
			if ( nThis.bSelected && nThis.vChildren.size() ) { nThis.bExpanded = true; }
		}
	}

	/**
	 * Expands every node.
	 */
	void CPatchModel::ExpandAll() {
		for ( auto & nThis : m_vNodes ) {
			if ( nThis.vChildren.size() ) { nThis.bExpanded = true; }
		}
	}

	/**
	 * Collapses the selected nodes.
	 */
	void CPatchModel::CollapseSelected() {
		for ( auto & nThis : m_vNodes ) {
			if ( nThis.bSelected ) { nThis.bExpanded = false; }
		}
	}

	/**
	 * Collapses every node.
	 */
	void CPatchModel::CollapseAll() {
		for ( auto & nThis : m_vNodes ) { nThis.bExpanded = false; }
	}

	/**
	 * Determines whether a selected node can be expanded.
	 *
	 * \return Returns true if a selected node has children and is collapsed.
	 */
	bool CPatchModel::AnySelectedHasUnexpandedChildren() const {
		for ( const auto & nThis : m_vNodes ) {
			if ( nThis.bSelected && nThis.vChildren.size() && !nThis.bExpanded ) { return true; }
		}
		return false;
	}

	/**
	 * Determines whether any node can be expanded.
	 *
	 * \return Returns true if a node has children and is collapsed.
	 */
	bool CPatchModel::AnyHasUnexpandedChildren() const {
		for ( const auto & nThis : m_vNodes ) {
			if ( nThis.vChildren.size() && !nThis.bExpanded ) { return true; }
		}
		return false;
	}

	/**
	 * Determines whether a selected node can be collapsed.
	 *
	 * \return Returns true if a selected node has children and is expanded.
	 */
	bool CPatchModel::AnySelectedHasExpandedChildren() const {
		for ( const auto & nThis : m_vNodes ) {
			if ( nThis.bSelected && nThis.vChildren.size() && nThis.bExpanded ) { return true; }
		}
		return false;
	}

	/**
	 * Determines whether any node can be collapsed.
	 *
	 * \return Returns true if a node has children and is expanded.
	 */
	bool CPatchModel::AnyHasExpandedChildren() const {
		for ( const auto & nThis : m_vNodes ) {
			if ( nThis.vChildren.size() && nThis.bExpanded ) { return true; }
		}
		return false;
	}

	/**
	 * Gets the details of the selected patches (names, checksums, and text files).
	 *
	 * \return Returns the details.
	 */
	std::string CPatchModel::DetailsText() const {
		std::string sRet;
		for ( int iNode : Selected() ) {
			const size_t sIdx = m_vNodes[size_t( iNode )].sIdx;
			if ( sIdx >= m_vPatchInfo.size() ) { continue; }
			const LSN_PATCH_INFO & piThis = m_vPatchInfo[sIdx];
			if ( sRet.size() ) { sRet += "\n\n"; }
			if ( piThis.vTokenizedFolders.size() ) { sRet += piThis.vTokenizedFolders.back(); }
			if ( piThis.bIsText ) {
				sRet += "\n";
				sRet += Replace( piThis.sText, "\r", "" );
			}
			else if ( RomLoaded() ) {
				sRet += ": ";
				if ( piThis.ui32Crc ) {
					sRet += CrcMatch( piThis.ui32Crc ) ? CPortableStrings::m_pcPatchIsCompatible : CPortableStrings::m_pcPatchNotCompatible;
				}
				else {
					sRet += SiblingHasTextReferenceToCrc( iNode ) ? CPortableStrings::m_pcPatchLikelyCompatible : CPortableStrings::m_pcPatchCompatUnknown;
				}
			}
		}
		return sRet;
	}

	/**
	 * Gets the selected binary patches that Quick Patch would apply.
	 *
	 * \param _bWarn Receives true if a target is not known to match the loaded ROM.
	 * \return Returns the indices of the target nodes.
	 */
	std::vector<int> CPatchModel::QuickTargets( bool &_bWarn ) const {
		_bWarn = false;
		std::vector<int> vRet;
		for ( int iNode : Selected() ) {
			const LSN_NODE & nThis = m_vNodes[size_t( iNode )];
			if ( nThis.vChildren.size() || nThis.sIdx >= m_vPatchInfo.size() ) { continue; }
			const LSN_PATCH_INFO & piThis = m_vPatchInfo[nThis.sIdx];
			if ( piThis.bIsText ) { continue; }
			if ( piThis.ui32Crc ) {
				if ( !CrcMatch( piThis.ui32Crc ) ) { _bWarn = true; }
			}
			else if ( !SiblingHasTextReferenceToCrc( iNode ) ) { _bWarn = true; }
			vRet.push_back( iNode );
		}
		return vRet;
	}

	/**
	 * Gets the default file name of a patched ROM:  the ROM name followed by the name of the patch.
	 *
	 * \param _iNode The node index of the patch.
	 * \return Returns the file name, or an empty string if the node is not a patch.
	 */
	std::string CPatchModel::DefaultOutputName( int _iNode ) const {
		try {
			const size_t sIdx = m_vNodes[size_t( _iNode )].sIdx;
			if ( sIdx >= m_vPatchInfo.size() || m_vPatchInfo[sIdx].vTokenizedFolders.empty() ) { return std::string(); }
			const std::filesystem::path pRom = std::filesystem::path( m_rRomInfo.riInfo.s16RomName ).filename();
			std::filesystem::path pTmp = pRom;
			pTmp.replace_extension( "" );
			pTmp += u"_";
			pTmp += PathOf( m_vPatchInfo[sIdx].vTokenizedFolders.back() ).filename().replace_extension( pRom.extension() );
			return Str( pTmp );
		}
		catch ( ... ) { return std::string(); }
	}

	/**
	 * Gets the folder in which patched ROMs are saved.
	 *
	 * \return Returns the UTF-8 folder.
	 */
	std::string CPatchModel::OutputFolder() const {
		try {
			return Str( std::filesystem::path( m_poOptions->wsPatchOutFolder.size() ? m_poOptions->wsPatchOutFolder : m_poOptions->wsInRomInitPath ) );
		}
		catch ( ... ) { return std::string(); }
	}

	/**
	 * Sets the folder in which patched ROMs are saved.
	 *
	 * \param _sFolder The UTF-8 folder.
	 */
	void CPatchModel::SetOutputFolder( const std::string &_sFolder ) {
		try { m_poOptions->wsPatchOutFolder = PathOf( _sFolder ).wstring(); }
		catch ( ... ) {}
	}

	/**
	 * Gets the folder in which to start browsing for a ROM.
	 *
	 * \return Returns the UTF-8 folder.
	 */
	std::string CPatchModel::RomFolder() const {
		try { return Str( std::filesystem::path( m_poOptions->wsInRomInitPath ) ); }
		catch ( ... ) { return std::string(); }
	}

	/**
	 * Gets the folder in which to start browsing for a patch.
	 *
	 * \return Returns the UTF-8 folder.
	 */
	std::string CPatchModel::PatchFolder() const {
		try { return Str( std::filesystem::path( m_poOptions->wsPatchInitPath ) ); }
		catch ( ... ) { return std::string(); }
	}

	/**
	 * Makes a path for a patched ROM in a folder that does not overwrite an existing file.
	 *
	 * \param _sFolder The UTF-8 folder.
	 * \param _iNode The node index of the patch.
	 * \return Returns the UTF-8 path, or an empty string on failure.
	 */
	std::string CPatchModel::NewFilePath( const std::string &_sFolder, int _iNode ) const {
		try { return Str( CUtilities::GenerateNewFilePath( PathOf( _sFolder ), PathOf( DefaultOutputName( _iNode ) ) ) ); }
		catch ( ... ) { return std::string(); }
	}

	/**
	 * Applies a patch to the loaded ROM and writes the result.
	 *
	 * \param _iNode The node index of the patch.
	 * \param _sOutPath The UTF-8 path of the file to write.
	 * \return Returns an empty string on success, otherwise the error message.
	 */
	std::string CPatchModel::Patch( int _iNode, const std::string &_sOutPath ) const {
		try {
			const size_t sIdx = m_vNodes[size_t( _iNode )].sIdx;
			if ( sIdx >= m_vPatchInfo.size() ) { return CPortableStrings::m_pcInvalidFileFormat; }
			std::vector<uint8_t> vPatch = m_vPatchInfo[sIdx].vLoadedPatchFile;
			std::vector<uint8_t> vRom = m_vPatchRomFile;
			const std::filesystem::path pOut = PathOf( _sOutPath );
			std::vector<uint8_t> vRomCopy;
			CStream sPatch( vPatch );
			bool bDone = false;
			{
				sPatch.MovePointerTo( 0 );
				CIpsFile ifIps( &sPatch );
				if ( ifIps.VerifyHeader() ) {
					vRomCopy = vRom;
					CStream sRomStream( vRomCopy );
					if ( !ifIps.ApplyPatch( &sRomStream ) ) { return CPortableStrings::m_pcInvalidFileFormat; }
					bDone = true;
				}
			}
			if ( !bDone ) {
				sPatch.MovePointerTo( 0 );
				CBpsFile bfBps( &sPatch );
				if ( !bfBps.VerifyHeader() ) { return CPortableStrings::m_pcInvalidFileFormat; }
				CStream sSrcStream( vRom );
				CStream sRomStream( vRomCopy );
				if ( !bfBps.ApplyPatch( &sSrcStream, &sRomStream ) ) { return CPortableStrings::m_pcInvalidFileFormat; }
			}
			const std::string sOut = Str( pOut );
			CStdFile sfFile;
			if ( !sfFile.Create( pOut ) ) { return std::vformat( std::string_view( CPortableStrings::m_pcPatchUnableToCreate ), std::make_format_args( sOut ) ); }
			if ( !sfFile.WriteToFile( vRomCopy ) ) { return std::vformat( std::string_view( CPortableStrings::m_pcPatchUnableToWrite ), std::make_format_args( sOut ) ); }
			return std::string();
		}
		catch ( const std::bad_alloc & ) { return CPortableStrings::m_pcOutOfMemory; }
		catch ( const std::exception &_eError ) { return _eError.what(); }
		catch ( ... ) { return CPortableStrings::m_pcOutOfMemory; }
	}

	/**
	 * Converts a UTF-16 string to UTF-8.
	 *
	 * \param _u16Text The string to convert.
	 * \return Returns the UTF-8 string, or an empty string on failure.
	 */
	std::string CPatchModel::ToUtf8( const std::u16string &_u16Text ) {
		std::u8string u8Tmp = CUtilities::Utf16ToUtf8( _u16Text.c_str() );
		return std::string( u8Tmp.begin(), u8Tmp.end() );
	}

	/**
	 * Converts a UTF-8 string to UTF-16.
	 *
	 * \param _sText The string to convert.
	 * \return Returns the UTF-16 string, or an empty string on failure.
	 */
	std::u16string CPatchModel::ToUtf16( const std::string &_sText ) {
		return CUtilities::Utf8ToUtf16( reinterpret_cast<const char8_t *>(_sText.c_str()) );
	}

	/**
	 * Determines whether a node is, or contains, a patch that is known or likely to match the loaded ROM.
	 *
	 * \param _iNode The node index.
	 * \return Returns true if the node is compatible.
	 */
	bool CPatchModel::IsCompatible( int _iNode ) const {
		if ( !RomLoaded() ) { return false; }
		const LSN_NODE & nThis = m_vNodes[size_t( _iNode )];
		if ( nThis.sIdx < m_vPatchInfo.size() ) {
			const LSN_PATCH_INFO & piThis = m_vPatchInfo[nThis.sIdx];
			if ( !piThis.bIsText ) {
				if ( piThis.ui32Crc ) {
					if ( CrcMatch( piThis.ui32Crc ) ) { return true; }
				}
				else if ( SiblingHasTextReferenceToCrc( _iNode ) ) { return true; }
			}
		}
		for ( int iChild : nThis.vChildren ) {
			if ( IsCompatible( iChild ) ) { return true; }
		}
		return false;
	}

	/**
	 * Determines whether a text file beside a patch mentions a checksum of the loaded ROM.
	 *
	 * \param _iNode The node index of the patch.
	 * \return Returns true if a sibling text file mentions a checksum of the ROM.
	 */
	bool CPatchModel::SiblingHasTextReferenceToCrc( int _iNode ) const {
		if ( !RomLoaded() ) { return false; }
		const int iParent = m_vNodes[size_t( _iNode )].iParent;
		const std::string sFull = std::format( "{:08x}", m_ui32FullCrc );
		const std::string sCrc = std::format( "{:08x}", m_rRomInfo.riInfo.ui32Crc );
		const std::string sHeaderless = std::format( "{:08x}", m_rRomInfo.riInfo.ui32HeaderlessCrc );
		const std::string sMd5 = CMd5::ToString<std::string>( m_rRomInfo.riInfo.mhMd5 );
		const std::string sMd5Headerless = CMd5::ToString<std::string>( m_rRomInfo.riInfo.mhHeaderlessMd5 );
		for ( size_t I = size_t( _iNode ) + 1; I < m_vNodes.size(); ++I ) {
			if ( m_vNodes[I].iParent != iParent ) { continue; }
			const size_t sIdx = m_vNodes[I].sIdx;
			if ( sIdx >= m_vPatchInfo.size() || !m_vPatchInfo[sIdx].bIsText ) { continue; }
			const std::string sLower = Lower( m_vPatchInfo[sIdx].sText );
			if ( sLower.find( sFull ) != std::string::npos || sLower.find( sCrc ) != std::string::npos || sLower.find( sHeaderless ) != std::string::npos ||
				sLower.find( sMd5 ) != std::string::npos || sLower.find( sMd5Headerless ) != std::string::npos ) { return true; }
		}
		return false;
	}

	/**
	 * Determines whether a node is, or contains, a patch with a checksum.
	 *
	 * \param _iNode The node index.
	 * \return Returns true if the node has a patch with a checksum.
	 */
	bool CPatchModel::HasCheckSumPatch( int _iNode ) const {
		if ( !RomLoaded() ) { return false; }
		const LSN_NODE & nThis = m_vNodes[size_t( _iNode )];
		if ( nThis.sIdx < m_vPatchInfo.size() && !m_vPatchInfo[nThis.sIdx].bIsText && m_vPatchInfo[nThis.sIdx].ui32Crc ) { return true; }
		for ( int iChild : nThis.vChildren ) {
			if ( HasCheckSumPatch( iChild ) ) { return true; }
		}
		return false;
	}

	/**
	 * Adds the items of a tree level as nodes, recursively.
	 *
	 * \param _vItems The items to add.
	 * \param _iParent The index of the parent node, or -1 for the root.
	 * \param _iDepth The depth of the items.
	 */
	void CPatchModel::AddNodes( const std::vector<LSN_TREE_ITEM> &_vItems, int _iParent, int _iDepth ) {
		for ( const auto & tiThis : _vItems ) {
			const int iIdx = int( m_vNodes.size() );
			LSN_NODE nNode;
			nNode.sName = tiThis.sName;
			nNode.sIdx = tiThis.sIdx;
			nNode.iParent = _iParent;
			nNode.iDepth = _iDepth;
			if ( tiThis.sIdx < m_vPatchInfo.size() ) {
				const LSN_PATCH_INFO & piThis = m_vPatchInfo[tiThis.sIdx];
				if ( piThis.ui32Crc ) {
					nNode.sDetails = std::vformat( std::string_view( CPortableStrings::m_pcPatchSourceCrc ), std::make_format_args( piThis.ui32Crc ) );
				}
				else if ( piThis.bIsText ) {
					nNode.sDetails = Replace( Replace( piThis.sText, "\r", "\\r" ), "\n", "\\n" );
				}
			}
			m_vNodes.push_back( nNode );
			if ( _iParent >= 0 ) { m_vNodes[size_t( _iParent )].vChildren.push_back( iIdx ); }
			AddNodes( tiThis.vChildren, iIdx, _iDepth + 1 );
		}
	}

	/**
	 * Finds an item by name in a tree level.
	 *
	 * \param _vItems The items to search.
	 * \param _sName The name to find.
	 * \return Returns the item, or nullptr if it is not found.
	 */
	CPatchModel::LSN_TREE_ITEM * CPatchModel::FindItem( std::vector<LSN_TREE_ITEM> &_vItems, const std::string &_sName ) {
		for ( auto & tiThis : _vItems ) {
			if ( tiThis.sName == _sName ) { return &tiThis; }
		}
		return nullptr;
	}

	/**
	 * Merges each folder that has only one child with that child, recursively.
	 *
	 * \param _vTree The tree to simplify.
	 */
	void CPatchModel::Simplify( std::vector<LSN_TREE_ITEM> &_vTree ) {
		for ( size_t I = 0; I < _vTree.size(); ) {
			if ( _vTree[I].vChildren.size() == 1 ) {
				_vTree[I].sName += '/';
				_vTree[I].sName += _vTree[I].vChildren[0].sName;
				_vTree[I].sIdx = _vTree[I].vChildren[0].sIdx;
				auto vTmp = std::move( _vTree[I].vChildren[0].vChildren );
				_vTree[I].vChildren = std::move( vTmp );
				I = 0;
				continue;
			}
			++I;
		}
		for ( auto & tiThis : _vTree ) { Simplify( tiThis.vChildren ); }
	}

}
