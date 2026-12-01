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

		std::string												Lower( std::string _sText ) {
			for ( auto & cThis : _sText ) { cThis = char( std::tolower( static_cast<unsigned char>(cThis) ) ); }
			return _sText;
		}

		std::string												Upper( std::string _sText ) {
			for ( auto & cThis : _sText ) { cThis = char( std::toupper( static_cast<unsigned char>(cThis) ) ); }
			return _sText;
		}

		std::string												Replace( std::string _sText, const std::string &_sFind, const std::string &_sWith ) {
			if ( _sFind.empty() ) { return _sText; }
			size_t sPos = 0;
			while ( (sPos = _sText.find( _sFind, sPos )) != std::string::npos ) {
				_sText.replace( sPos, _sFind.size(), _sWith );
				sPos += _sWith.size();
			}
			return _sText;
		}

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

		std::filesystem::path									PathOf( const std::string &_sPath ) {
			return std::filesystem::path( std::u8string( _sPath.begin(), _sPath.end() ) );
		}

		std::string												Str( const std::filesystem::path &_pPath ) {
			std::u8string u8Tmp = _pPath.u8string();
			return std::string( u8Tmp.begin(), u8Tmp.end() );
		}

	}

	void CPatchModel::Init( LSN_OPTIONS * _poOptions ) {
		m_poOptions = _poOptions;
	}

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

	void CPatchModel::SetExpanded( int _iNode, bool _bExpanded ) {
		if ( _iNode >= 0 && size_t( _iNode ) < m_vNodes.size() ) { m_vNodes[size_t( _iNode )].bExpanded = _bExpanded; }
	}

	void CPatchModel::SetSelected( int _iNode, bool _bSelected ) {
		if ( _iNode >= 0 && size_t( _iNode ) < m_vNodes.size() ) { m_vNodes[size_t( _iNode )].bSelected = _bSelected; }
	}

	void CPatchModel::ClearSelection() {
		for ( auto & nThis : m_vNodes ) { nThis.bSelected = false; }
	}

	std::vector<int> CPatchModel::Selected() const {
		std::vector<int> vRet;
		for ( size_t I = 0; I < m_vNodes.size(); ++I ) {
			if ( m_vNodes[I].bSelected ) { vRet.push_back( int( I ) ); }
		}
		return vRet;
	}

	void CPatchModel::RevealCompatible( bool _bSelect ) {
		for ( size_t I = 0; I < m_vNodes.size(); ++I ) {
			const bool bCompat = IsCompatible( int( I ) );
			m_vNodes[I].bExpanded = bCompat;
			if ( _bSelect ) { m_vNodes[I].bSelected = bCompat && m_vNodes[I].vChildren.empty(); }
		}
	}

	void CPatchModel::RevealCrc() {
		for ( size_t I = 0; I < m_vNodes.size(); ++I ) { m_vNodes[I].bExpanded = HasCheckSumPatch( int( I ) ); }
	}

	void CPatchModel::ExpandSelected() {
		for ( auto & nThis : m_vNodes ) {
			if ( nThis.bSelected && nThis.vChildren.size() ) { nThis.bExpanded = true; }
		}
	}

	void CPatchModel::ExpandAll() {
		for ( auto & nThis : m_vNodes ) {
			if ( nThis.vChildren.size() ) { nThis.bExpanded = true; }
		}
	}

	void CPatchModel::CollapseSelected() {
		for ( auto & nThis : m_vNodes ) {
			if ( nThis.bSelected ) { nThis.bExpanded = false; }
		}
	}

	void CPatchModel::CollapseAll() {
		for ( auto & nThis : m_vNodes ) { nThis.bExpanded = false; }
	}

	bool CPatchModel::AnySelectedHasUnexpandedChildren() const {
		for ( const auto & nThis : m_vNodes ) {
			if ( nThis.bSelected && nThis.vChildren.size() && !nThis.bExpanded ) { return true; }
		}
		return false;
	}

	bool CPatchModel::AnyHasUnexpandedChildren() const {
		for ( const auto & nThis : m_vNodes ) {
			if ( nThis.vChildren.size() && !nThis.bExpanded ) { return true; }
		}
		return false;
	}

	bool CPatchModel::AnySelectedHasExpandedChildren() const {
		for ( const auto & nThis : m_vNodes ) {
			if ( nThis.bSelected && nThis.vChildren.size() && nThis.bExpanded ) { return true; }
		}
		return false;
	}

	bool CPatchModel::AnyHasExpandedChildren() const {
		for ( const auto & nThis : m_vNodes ) {
			if ( nThis.vChildren.size() && nThis.bExpanded ) { return true; }
		}
		return false;
	}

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

	std::string CPatchModel::OutputFolder() const {
		try {
			return Str( std::filesystem::path( m_poOptions->wsPatchOutFolder.size() ? m_poOptions->wsPatchOutFolder : m_poOptions->wsInRomInitPath ) );
		}
		catch ( ... ) { return std::string(); }
	}

	void CPatchModel::SetOutputFolder( const std::string &_sFolder ) {
		try { m_poOptions->wsPatchOutFolder = PathOf( _sFolder ).wstring(); }
		catch ( ... ) {}
	}

	std::string CPatchModel::RomFolder() const {
		try { return Str( std::filesystem::path( m_poOptions->wsInRomInitPath ) ); }
		catch ( ... ) { return std::string(); }
	}

	std::string CPatchModel::PatchFolder() const {
		try { return Str( std::filesystem::path( m_poOptions->wsPatchInitPath ) ); }
		catch ( ... ) { return std::string(); }
	}

	std::string CPatchModel::NewFilePath( const std::string &_sFolder, int _iNode ) const {
		try { return Str( CUtilities::GenerateNewFilePath( PathOf( _sFolder ), PathOf( DefaultOutputName( _iNode ) ) ) ); }
		catch ( ... ) { return std::string(); }
	}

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

	std::string CPatchModel::ToUtf8( const std::u16string &_u16Text ) {
		std::u8string u8Tmp = CUtilities::Utf16ToUtf8( _u16Text.c_str() );
		return std::string( u8Tmp.begin(), u8Tmp.end() );
	}

	std::u16string CPatchModel::ToUtf16( const std::string &_sText ) {
		return CUtilities::Utf8ToUtf16( reinterpret_cast<const char8_t *>(_sText.c_str()) );
	}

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

	bool CPatchModel::HasCheckSumPatch( int _iNode ) const {
		if ( !RomLoaded() ) { return false; }
		const LSN_NODE & nThis = m_vNodes[size_t( _iNode )];
		if ( nThis.sIdx < m_vPatchInfo.size() && !m_vPatchInfo[nThis.sIdx].bIsText && m_vPatchInfo[nThis.sIdx].ui32Crc ) { return true; }
		for ( int iChild : nThis.vChildren ) {
			if ( HasCheckSumPatch( iChild ) ) { return true; }
		}
		return false;
	}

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

	CPatchModel::LSN_TREE_ITEM * CPatchModel::FindItem( std::vector<LSN_TREE_ITEM> &_vItems, const std::string &_sName ) {
		for ( auto & tiThis : _vItems ) {
			if ( tiThis.sName == _sName ) { return &tiThis; }
		}
		return nullptr;
	}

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
