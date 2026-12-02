#include "LSNPortableVideoModel.h"
#include "LSNPortableAudioModels.h"
#include "LSNPortableEmulator.h"
#include "LSNPortableStrings.h"
#include "../Utilities/LSNUtilities.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace lsn {

	void CVideoOptionsModel::Init( CPortableEmulator * _ppeEmu ) {
		m_ppeEmu = _ppeEmu;
		m_vPages.clear();
		if ( !m_ppeEmu ) { return; }
		LSN_OPTIONS & oOptions = Options();
		m_pvfoGlobalBackup = std::make_unique<LSN_VIDEO_FILTER_OPTIONS>( oOptions.vfoGlobalFilters );
		m_pvfoPerGameBackup = std::make_unique<LSN_VIDEO_FILTER_OPTIONS>( oOptions.vfoThisGameFilters );
		m_hdoHostBackup = oOptions.hdoHostDisplay;
		m_vGlobalPaletteBackup.assign( std::begin( oOptions.poGlobalPalettes ), std::end( oOptions.poGlobalPalettes ) );
		m_vPerGamePaletteBackup.assign( std::begin( oOptions.poThisGamePalette ), std::end( oOptions.poThisGamePalette ) );
		m_bPerGameAvailable = m_ppeEmu->HasPerGameVideo();

		const LSN_PPU_METRICS pmActive = m_ppeEmu->ActiveRegion();
		auto aMakePage = [&]( CVideoOptionsFields::LSN_VIDEO_PAGE_KIND _vpkKind, bool _bGlobal ) {
			LSN_PAGE pPage;
			pPage.vpkKind = _vpkKind;
			pPage.bGlobal = _bGlobal;
			pPage.sName = ToUtf8( CVideoOptionsFields::TabName( _vpkKind ) );
			size_t sTotal = 0;
			const CVideoOptionsFields::LSN_FIELD_GROUP * pfgLeft = CVideoOptionsFields::LeftGroups( _vpkKind, sTotal );
			pPage.vLeft = Groups( pfgLeft, sTotal );
			sTotal = 0;
			const CVideoOptionsFields::LSN_FIELD_GROUP * pfgRight = CVideoOptionsFields::RightGroups( _vpkKind, sTotal );
			pPage.vRight = Groups( pfgRight, sTotal );
			sTotal = 0;
			const LSN_PPU_METRICS * ppmPresets = CVideoOptionsFields::Presets( _vpkKind, sTotal );
			pPage.vPresets.assign( ppmPresets, ppmPresets + sTotal );
			pPage.pmRegion = pmActive;
			if ( pPage.vPresets.size() && std::find( pPage.vPresets.begin(), pPage.vPresets.end(), pmActive ) == pPage.vPresets.end() ) {
				pPage.pmRegion = pPage.vPresets[0];
			}
			m_vPages.push_back( pPage );
		};
		aMakePage( CVideoOptionsFields::LSN_VPK_HOST, true );
		for ( int G = 0; G < 2; ++G ) {
			for ( size_t I = 0; I < KindCount(); ++I ) {
				aMakePage( CVideoOptionsFields::LSN_VIDEO_PAGE_KIND( CVideoOptionsFields::LSN_VPK_PALETTE + I ), G == 0 );
			}
		}
	}

	size_t CVideoOptionsModel::KindCount() {
		return size_t( CVideoOptionsFields::LSN_VPK_TOTAL ) - size_t( CVideoOptionsFields::LSN_VPK_PALETTE );
	}

	size_t CVideoOptionsModel::SettingsPage( bool _bGlobal, size_t _sKind ) {
		return 1 + (_bGlobal ? 0 : KindCount()) + _sKind;
	}

	size_t CVideoOptionsModel::StartKind() const {
		if ( !m_ppeEmu ) { return 0; }
		const auto vpkKind = CVideoOptionsFields::PageForFilter( CPortableEmulator::SoftwareEquivalent( m_ppeEmu->Filter() ), m_ppeEmu->ActiveRegion() );
		const size_t sKind = size_t( vpkKind ) - size_t( CVideoOptionsFields::LSN_VPK_PALETTE );
		return sKind < KindCount() ? sKind : 0;
	}

	bool CVideoOptionsModel::PerGameInUse() const {
		if ( !m_ppeEmu || !m_bPerGameAvailable ) { return false; }
		for ( const auto & froThis : Options().vfoThisGameFilters.froRegions ) {
			if ( !froThis.bUseGlobal ) { return true; }
		}
		return false;
	}

	void CVideoOptionsModel::SetPerGame( bool _bPerGame ) {
		if ( !m_ppeEmu || !m_bPerGameAvailable ) { return; }
		LSN_OPTIONS & oOptions = Options();
		for ( size_t I = 0; I < LSN_PM_CONSOLE_TOTAL; ++I ) {
			oOptions.vfoThisGameFilters.froRegions[I].bUseGlobal = !_bPerGame;
			oOptions.poThisGamePalette[I].bUseGlobal = !_bPerGame;
		}
		Apply();
	}

	bool CVideoOptionsModel::CanEdit( size_t _sPage ) const {
		if ( _sPage >= m_vPages.size() ) { return false; }
		const LSN_PAGE & pPage = m_vPages[_sPage];
		if ( pPage.bGlobal || pPage.vpkKind == CVideoOptionsFields::LSN_VPK_HOST ) { return true; }
		return PerGameInUse();
	}

	bool CVideoOptionsModel::Editable( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const {
		return CanEdit( _sPage ) && CVideoOptionsFields::IsEditable( _vfField, Target( _sPage ) );
	}

	std::vector<std::string> CVideoOptionsModel::RegionNames( size_t _sPage ) const {
		std::vector<std::string> vRet;
		if ( _sPage >= m_vPages.size() ) { return vRet; }
		for ( auto pmThis : m_vPages[_sPage].vPresets ) { vRet.push_back( ToUtf8( CVideoOptionsFields::RegionName( pmThis ) ) ); }
		return vRet;
	}

	int CVideoOptionsModel::RegionIndex( size_t _sPage ) const {
		if ( _sPage >= m_vPages.size() ) { return -1; }
		const LSN_PAGE & pPage = m_vPages[_sPage];
		auto aIt = std::find( pPage.vPresets.begin(), pPage.vPresets.end(), pPage.pmRegion );
		return aIt == pPage.vPresets.end() ? -1 : int( aIt - pPage.vPresets.begin() );
	}

	void CVideoOptionsModel::SetRegion( size_t _sPage, int _iIdx ) {
		if ( _sPage >= m_vPages.size() ) { return; }
		LSN_PAGE & pPage = m_vPages[_sPage];
		if ( _iIdx >= 0 && size_t( _iIdx ) < pPage.vPresets.size() ) { pPage.pmRegion = pPage.vPresets[size_t( _iIdx )]; }
	}

	std::string CVideoOptionsModel::Label( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const {
		return ToUtf8( CVideoOptionsFields::Label( _vfField, Target( _sPage ) ) );
	}

	std::string CVideoOptionsModel::ToolTip( CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) {
		const char * pcTip = CVideoOptionsFields::Info( _vfField ).pcToolTip;
		return pcTip ? std::string( pcTip ) : std::string();
	}

	std::vector<std::string> CVideoOptionsModel::Choices( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const {
		std::vector<std::string> vRet;
		for ( const auto & cThis : CVideoOptionsFields::ComboEntries( _vfField, Target( _sPage ) ) ) { vRet.push_back( ToUtf8( cThis.wsName.c_str() ) ); }
		return vRet;
	}

	int CVideoOptionsModel::ChoiceIndex( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const {
		const CVideoOptionsFields::LSN_FIELD_TARGET ftTarget = Target( _sPage );
		double dValue = 0.0;
		if ( !CVideoOptionsFields::GetValue( _vfField, ftTarget, dValue ) ) { return -1; }
		const auto vEntries = CVideoOptionsFields::ComboEntries( _vfField, ftTarget );
		for ( size_t I = 0; I < vEntries.size(); ++I ) {
			if ( vEntries[I].i64Data == int64_t( dValue ) ) { return int( I ); }
		}
		return -1;
	}

	CVideoOptionsModel::LSN_COMBO_RESULT CVideoOptionsModel::SetChoice( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField, int _iIdx ) {
		if ( !Editable( _sPage, _vfField ) ) { return LSN_CR_NONE; }
		CVideoOptionsFields::LSN_FIELD_TARGET ftTarget = Target( _sPage );
		const auto vEntries = CVideoOptionsFields::ComboEntries( _vfField, ftTarget );
		if ( _iIdx < 0 || size_t( _iIdx ) >= vEntries.size() ) { return LSN_CR_NONE; }
		const int64_t i64Data = vEntries[size_t( _iIdx )].i64Data;
		if ( _vfField == CVideoOptionsFields::LSN_VF_PALETTE_LOAD && i64Data < 0 ) {
			return i64Data == -2 ? LSN_CR_FROM_FILE : LSN_CR_NONE;
		}
		if ( CVideoOptionsFields::SetValue( _vfField, ftTarget, double( i64Data ) ) ) { Apply(); }
		return LSN_CR_CHANGED;
	}

	bool CVideoOptionsModel::Checked( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const {
		double dValue = 0.0;
		return CVideoOptionsFields::GetValue( _vfField, Target( _sPage ), dValue ) && dValue != 0.0;
	}

	void CVideoOptionsModel::SetChecked( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField, bool _bChecked ) {
		if ( !Editable( _sPage, _vfField ) ) { return; }
		CVideoOptionsFields::LSN_FIELD_TARGET ftTarget = Target( _sPage );
		if ( CVideoOptionsFields::SetValue( _vfField, ftTarget, _bChecked ? 1.0 : 0.0 ) ) { Apply(); }
	}

	std::string CVideoOptionsModel::Text( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const {
		double dValue = 0.0;
		if ( !CVideoOptionsFields::GetValue( _vfField, Target( _sPage ), dValue ) ) { return std::string(); }
		const std::wstring wsText = CVideoOptionsFields::FormatValue( _vfField, dValue );
		return ToUtf8( wsText.c_str() );
	}

	bool CVideoOptionsModel::SetText( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField, const std::string &_sText ) {
		if ( !Editable( _sPage, _vfField ) ) { return false; }
		double dValue = 0.0;
		if ( !CAudioPageModel::ParseDouble( _sText, dValue ) ) { return false; }
		CVideoOptionsFields::LSN_FIELD_TARGET ftTarget = Target( _sPage );
		if ( !CVideoOptionsFields::SetValue( _vfField, ftTarget, dValue ) ) { return false; }
		Apply();
		return true;
	}

	void CVideoOptionsModel::RestoreDefaults( size_t _sPage ) {
		if ( !CanEdit( _sPage ) ) { return; }
		CVideoOptionsFields::LSN_FIELD_TARGET ftTarget = Target( _sPage );
		CVideoOptionsFields::RestoreDefaults( ftTarget );
		Apply();
	}

	void CVideoOptionsModel::RestoreConvolutionDefaults( size_t _sPage ) {
		if ( !CanEdit( _sPage ) ) { return; }
		CVideoOptionsFields::LSN_FIELD_TARGET ftTarget = Target( _sPage );
		CVideoOptionsFields::RestoreConvolutionDefaults( ftTarget );
		Apply();
	}

	std::string CVideoOptionsModel::PaletteFolder( size_t _sPage ) const {
		const CVideoOptionsFields::LSN_FIELD_TARGET ftTarget = Target( _sPage );
		try {
			if ( ftTarget.ppoPalette && !ftTarget.ppoPalette->wsPath.empty() ) {
				const std::u8string u8Folder = std::filesystem::path( ftTarget.ppoPalette->wsPath ).parent_path().u8string();
				return std::string( u8Folder.begin(), u8Folder.end() );
			}
			const std::u8string u8Folder = std::filesystem::path( CVideoOptionsFields::PaletteFolder() ).u8string();
			return std::string( u8Folder.begin(), u8Folder.end() );
		}
		catch ( ... ) { return std::string(); }
	}

	void CVideoOptionsModel::SetPaletteFile( size_t _sPage, const std::string &_sPath ) {
		if ( !CanEdit( _sPage ) || _sPath.empty() ) { return; }
		CVideoOptionsFields::LSN_FIELD_TARGET ftTarget = Target( _sPage );
		if ( !ftTarget.ppoPalette ) { return; }
		try {
			ftTarget.ppoPalette->wsPath = std::filesystem::path( std::u8string( _sPath.begin(), _sPath.end() ) ).wstring();
		}
		catch ( ... ) { return; }
		CVideoOptionsFields::ApplyCustomPalette( ftTarget );
		Apply();
	}

	std::vector<uint32_t> CVideoOptionsModel::PaletteColors( size_t _sPage ) {
		std::vector<uint32_t> vRet;
		const CVideoOptionsFields::LSN_FIELD_TARGET ftTarget = Target( _sPage );
		if ( !m_ppeEmu || !ftTarget.ppoPalette || !ftTarget.pfroFilters ) { return vRet; }
		const bool bNtsc = ftTarget.pmRegion == LSN_PM_NTSC_M || ftTarget.pmRegion == LSN_PM_NTSC_J;
		const std::wstring wsKey = ftTarget.ppoPalette->wsPath + (bNtsc ? L"|N" : L"|P");
		if ( !m_bPreviewLoaded || wsKey != m_wsPreviewKey ) {
			m_wsPreviewKey = wsKey;
			m_npPreview = CNesPalette();
			m_bPreviewLoaded = m_ppeEmu->LoadPaletteFile( m_npPreview, (*ftTarget.ppoPalette), ftTarget.pmRegion );
		}
		if ( !m_bPreviewLoaded ) { return vRet; }
		const CNesPalette::PaletteF64 & pSrc = m_npPreview.Palette();
		const CNesPalette::PaletteF64 pBaked = CPortableEmulator::BakePalette( m_npPreview, ftTarget.ppoPalette->gCrtGamma[ftTarget.pmRegion],
			ftTarget.pfroFilters->gfoPalette, Options().hdoHostDisplay.dsDisplay, true );
		if ( pSrc.empty() || pBaked.size() != 512 ) { return vRet; }
		size_t sTotal = 64;
		for ( size_t I = 64; I < pSrc.size() && sTotal == 64; ++I ) {
			const auto & fA = pSrc[I];
			const auto & fB = pSrc[I%64];
			if ( fA.x[0] != fB.x[0] || fA.x[1] != fB.x[1] || fA.x[2] != fB.x[2] ) { sTotal = 512; }
		}
		auto aByte = []( double _dVal ) { return uint32_t( std::round( std::clamp( _dVal, 0.0, 1.0 ) * 255.0 ) ); };
		vRet.reserve( sTotal );
		for ( size_t I = 0; I < sTotal; ++I ) {
			vRet.push_back( (aByte( pBaked[I].x[0] ) << 16) | (aByte( pBaked[I].x[1] ) << 8) | aByte( pBaked[I].x[2] ) );
		}
		return vRet;
	}

	bool CVideoOptionsModel::ShowIndices( size_t _sPage ) const {
		return Checked( _sPage, CVideoOptionsFields::LSN_VF_PALETTE_SHOW_INDICES );
	}

	void CVideoOptionsModel::Cancel() {
		if ( !m_ppeEmu || !m_pvfoGlobalBackup || !m_pvfoPerGameBackup ) { return; }
		LSN_OPTIONS & oOptions = Options();
		oOptions.vfoGlobalFilters = (*m_pvfoGlobalBackup);
		oOptions.vfoThisGameFilters = (*m_pvfoPerGameBackup);
		oOptions.hdoHostDisplay = m_hdoHostBackup;
		for ( size_t I = 0; I < LSN_PM_CONSOLE_TOTAL && I < m_vGlobalPaletteBackup.size() && I < m_vPerGamePaletteBackup.size(); ++I ) {
			oOptions.poGlobalPalettes[I] = m_vGlobalPaletteBackup[I];
			oOptions.poThisGamePalette[I] = m_vPerGamePaletteBackup[I];
		}
		Apply();
	}

	std::string CVideoOptionsModel::ToUtf8( const wchar_t * _pwcText ) {
		if ( !_pwcText ) { return std::string(); }
		const std::u8string u8Text = CUtilities::XStringToU8String( _pwcText, std::wcslen( _pwcText ) );
		std::string sRet;
		for ( size_t I = 0; I < u8Text.size(); ++I ) {
			if ( u8Text[I] == u8'&' ) {
				if ( I + 1 < u8Text.size() && u8Text[I+1] == u8'&' ) { sRet.push_back( '&' ); ++I; }
				continue;
			}
			sRet.push_back( char( u8Text[I] ) );
		}
		return sRet;
	}

	bool CVideoOptionsModel::IsRow( CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) {
		return CVideoOptionsFields::Info( _vfField ).vftType != CVideoOptionsFields::LSN_VFT_DISPLAY;
	}

	CVideoOptionsFields::LSN_FIELD_TARGET CVideoOptionsModel::Target( size_t _sPage ) const {
		CVideoOptionsFields::LSN_FIELD_TARGET ftRet;
		if ( !m_ppeEmu || _sPage >= m_vPages.size() ) { return ftRet; }
		const LSN_PAGE & pPage = m_vPages[_sPage];
		LSN_OPTIONS & oOptions = Options();
		ftRet.vpkKind = pPage.vpkKind;
		ftRet.pmRegion = pPage.pmRegion;
		if ( pPage.vpkKind == CVideoOptionsFields::LSN_VPK_HOST ) {
			ftRet.phdoHost = &oOptions.hdoHostDisplay;
			return ftRet;
		}
		if ( size_t( pPage.pmRegion ) >= LSN_PM_CONSOLE_TOTAL ) { return ftRet; }
		ftRet.pfroFilters = pPage.bGlobal ? &oOptions.vfoGlobalFilters.froRegions[pPage.pmRegion] : &oOptions.vfoThisGameFilters.froRegions[pPage.pmRegion];
		ftRet.ppoPalette = pPage.bGlobal ? &oOptions.poGlobalPalettes[pPage.pmRegion] : &oOptions.poThisGamePalette[pPage.pmRegion];
		return ftRet;
	}

	LSN_OPTIONS & CVideoOptionsModel::Options() const {
		return m_ppeEmu->Options();
	}

	void CVideoOptionsModel::Apply() {
		if ( m_ppeEmu ) { m_ppeEmu->ApplyVideoOptions(); }
	}

	std::vector<CVideoOptionsModel::LSN_GROUP> CVideoOptionsModel::Groups( const CVideoOptionsFields::LSN_FIELD_GROUP * _pfgGroups, size_t _sTotal ) {
		std::vector<LSN_GROUP> vRet;
		for ( size_t I = 0; I < _sTotal; ++I ) {
			LSN_GROUP gGroup;
			gGroup.sLabel = ToUtf8( _pfgGroups[I].pwcLabel );
			gGroup.vFields.assign( _pfgGroups[I].pvfFields, _pfgGroups[I].pvfFields + _pfgGroups[I].sTotal );
			gGroup.bDefaults = _pfgGroups[I].bDefaults;
			vRet.push_back( gGroup );
		}
		return vRet;
	}

}
