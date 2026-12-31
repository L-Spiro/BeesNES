#include "LSNPortableVideoModel.h"
#include "LSNPortableAudioModels.h"
#include "LSNPortableCheatsModel.h"
#include "LSNPortableEmulator.h"
#include "LSNPortableStrings.h"
#include "../Utilities/LSNUtilities.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace lsn {

	/**
	 * Builds the pages of the Video window (Output, then global and per-game pages of each kind) and backs up the options so that
	 *	Cancel() can restore them.
	 *
	 * \param _ppeEmu The emulator whose options are edited.
	 */
	void CVideoOptionsModel::Init( CPortableEmulator * _ppeEmu ) {
		m_ppeEmu = _ppeEmu;
		m_vPages.clear();
		CVideoOptionsFields::SetGpuAvailable( CPortableEmulator::VulkanAvailable() );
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

	/**
	 * Gets the number of kinds of settings pages (palette and each filter).
	 *
	 * \return Returns the number of kinds.
	 */
	size_t CVideoOptionsModel::KindCount() {
		return size_t( CVideoOptionsFields::LSN_VPK_TOTAL ) - size_t( CVideoOptionsFields::LSN_VPK_PALETTE );
	}

	/**
	 * Gets the index of a settings page.
	 *
	 * \param _bGlobal True for the global page, false for the per-game page.
	 * \param _sKind The kind of page (0 to KindCount() - 1).
	 * \return Returns the page index.
	 */
	size_t CVideoOptionsModel::SettingsPage( bool _bGlobal, size_t _sKind ) {
		return 1 + (_bGlobal ? 0 : KindCount()) + _sKind;
	}

	/**
	 * Gets the kind of page that matches the current filter and region, to show first.
	 *
	 * \return Returns the kind of page.
	 */
	size_t CVideoOptionsModel::StartKind() const {
		if ( !m_ppeEmu ) { return 0; }
		const auto vpkKind = CVideoOptionsFields::PageForFilter( CPortableEmulator::SoftwareEquivalent( m_ppeEmu->Filter() ), m_ppeEmu->ActiveRegion() );
		const size_t sKind = size_t( vpkKind ) - size_t( CVideoOptionsFields::LSN_VPK_PALETTE );
		return sKind < KindCount() ? sKind : 0;
	}

	/**
	 * Determines whether the loaded ROM uses per-game video settings.
	 *
	 * \return Returns true if any region uses per-game settings.
	 */
	bool CVideoOptionsModel::PerGameInUse() const {
		if ( !m_ppeEmu || !m_bPerGameAvailable ) { return false; }
		for ( const auto & froThis : Options().vfoThisGameFilters.froRegions ) {
			if ( !froThis.bUseGlobal ) { return true; }
		}
		return false;
	}

	/**
	 * Sets whether the loaded ROM uses per-game video settings (for every region and palette).
	 *
	 * \param _bPerGame True to use per-game settings.
	 */
	void CVideoOptionsModel::SetPerGame( bool _bPerGame ) {
		if ( !m_ppeEmu || !m_bPerGameAvailable ) { return; }
		LSN_OPTIONS & oOptions = Options();
		for ( size_t I = 0; I < LSN_PM_CONSOLE_TOTAL; ++I ) {
			oOptions.vfoThisGameFilters.froRegions[I].bUseGlobal = !_bPerGame;
			oOptions.poThisGamePalette[I].bUseGlobal = !_bPerGame;
		}
		Apply();
	}

	/**
	 * Determines whether a page can be edited:  global pages and the Output page always, per-game pages only while per-game settings
	 *	are in use.
	 *
	 * \param _sPage The page index.
	 * \return Returns true if the page can be edited.
	 */
	bool CVideoOptionsModel::CanEdit( size_t _sPage ) const {
		if ( _sPage >= m_vPages.size() ) { return false; }
		const LSN_PAGE & pPage = m_vPages[_sPage];
		if ( pPage.bGlobal || pPage.vpkKind == CVideoOptionsFields::LSN_VPK_HOST ) { return true; }
		return PerGameInUse();
	}

	/**
	 * Determines whether a field of a page can be edited.
	 *
	 * \param _sPage The page index.
	 * \param _vfField The field.
	 * \return Returns true if the field can be edited.
	 */
	bool CVideoOptionsModel::Editable( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const {
		return CanEdit( _sPage ) && CVideoOptionsFields::IsEditable( _vfField, Target( _sPage ) );
	}

	/**
	 * Gets the names of the regions a page can show.
	 *
	 * \param _sPage The page index.
	 * \return Returns the UTF-8 names of the regions.
	 */
	std::vector<std::string> CVideoOptionsModel::RegionNames( size_t _sPage ) const {
		std::vector<std::string> vRet;
		if ( _sPage >= m_vPages.size() ) { return vRet; }
		for ( auto pmThis : m_vPages[_sPage].vPresets ) { vRet.push_back( ToUtf8( CVideoOptionsFields::RegionName( pmThis ) ) ); }
		return vRet;
	}

	/**
	 * Gets the index of the region a page shows.
	 *
	 * \param _sPage The page index.
	 * \return Returns the index in RegionNames(), or -1.
	 */
	int CVideoOptionsModel::RegionIndex( size_t _sPage ) const {
		if ( _sPage >= m_vPages.size() ) { return -1; }
		const LSN_PAGE & pPage = m_vPages[_sPage];
		auto aIt = std::find( pPage.vPresets.begin(), pPage.vPresets.end(), pPage.pmRegion );
		return aIt == pPage.vPresets.end() ? -1 : int( aIt - pPage.vPresets.begin() );
	}

	/**
	 * Sets the region a page shows.
	 *
	 * \param _sPage The page index.
	 * \param _iIdx The index in RegionNames().
	 */
	void CVideoOptionsModel::SetRegion( size_t _sPage, int _iIdx ) {
		if ( _sPage >= m_vPages.size() ) { return; }
		LSN_PAGE & pPage = m_vPages[_sPage];
		if ( _iIdx >= 0 && size_t( _iIdx ) < pPage.vPresets.size() ) { pPage.pmRegion = pPage.vPresets[size_t( _iIdx )]; }
	}

	/**
	 * Gets the label of a field.
	 *
	 * \param _sPage The page index.
	 * \param _vfField The field.
	 * \return Returns the UTF-8 label.
	 */
	std::string CVideoOptionsModel::Label( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const {
		return ToUtf8( CVideoOptionsFields::Label( _vfField, Target( _sPage ) ) );
	}

	/**
	 * Gets the tool tip (or Output description) of a field.
	 *
	 * \param _vfField The field.
	 * \return Returns the UTF-8 tool tip, or an empty string.
	 */
	std::string CVideoOptionsModel::ToolTip( CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) {
		const char * pcTip = CVideoOptionsFields::Info( _vfField ).pcToolTip;
		return pcTip ? std::string( pcTip ) : std::string();
	}

	/**
	 * Gets the entries of a combo-box field.
	 *
	 * \param _sPage The page index.
	 * \param _vfField The field.
	 * \return Returns the UTF-8 entries.
	 */
	std::vector<std::string> CVideoOptionsModel::Choices( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const {
		std::vector<std::string> vRet;
		for ( const auto & cThis : CVideoOptionsFields::ComboEntries( _vfField, Target( _sPage ) ) ) { vRet.push_back( ToUtf8( cThis.wsName.c_str() ) ); }
		return vRet;
	}

	/**
	 * Gets the selected entry of a combo-box field.
	 *
	 * \param _sPage The page index.
	 * \param _vfField The field.
	 * \return Returns the index of the selected entry, or -1.
	 */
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

	/**
	 * Selects an entry of a combo-box field and applies the options.
	 *
	 * \param _sPage The page index.
	 * \param _vfField The field.
	 * \param _iIdx The index of the entry.
	 * \return Returns LSN_CR_FROM_FILE if the entry asks for a palette file, LSN_CR_CHANGED if the value changed, otherwise LSN_CR_NONE.
	 */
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

	/**
	 * Gets the state of a check-box field.
	 *
	 * \param _sPage The page index.
	 * \param _vfField The field.
	 * \return Returns true if the check box is checked.
	 */
	bool CVideoOptionsModel::Checked( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const {
		double dValue = 0.0;
		return CVideoOptionsFields::GetValue( _vfField, Target( _sPage ), dValue ) && dValue != 0.0;
	}

	/**
	 * Sets the state of a check-box field and applies the options.
	 *
	 * \param _sPage The page index.
	 * \param _vfField The field.
	 * \param _bChecked True to check the check box.
	 */
	void CVideoOptionsModel::SetChecked( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField, bool _bChecked ) {
		if ( !Editable( _sPage, _vfField ) ) { return; }
		CVideoOptionsFields::LSN_FIELD_TARGET ftTarget = Target( _sPage );
		if ( CVideoOptionsFields::SetValue( _vfField, ftTarget, _bChecked ? 1.0 : 0.0 ) ) { Apply(); }
	}

	/**
	 * Gets the text of an edit field.
	 *
	 * \param _sPage The page index.
	 * \param _vfField The field.
	 * \return Returns the UTF-8 text.
	 */
	std::string CVideoOptionsModel::Text( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const {
		if ( CVideoOptionsFields::Info( _vfField ).vftType == CVideoOptionsFields::LSN_VFT_TEXT ) {
			std::wstring wsText;
			if ( !CVideoOptionsFields::GetText( _vfField, Target( _sPage ), wsText ) ) { return std::string(); }
			return CCheatsModel::ToUtf8( wsText );
		}
		double dValue = 0.0;
		if ( !CVideoOptionsFields::GetValue( _vfField, Target( _sPage ), dValue ) ) { return std::string(); }
		const std::wstring wsText = CVideoOptionsFields::FormatValue( _vfField, dValue );
		return ToUtf8( wsText.c_str() );
	}

	/**
	 * Sets the value of an edit field from text and applies the options if the text is valid.
	 *
	 * \param _sPage The page index.
	 * \param _vfField The field.
	 * \param _sText The UTF-8 text.
	 * \return Returns true if the text was valid.
	 */
	bool CVideoOptionsModel::SetText( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField, const std::string &_sText ) {
		if ( !Editable( _sPage, _vfField ) ) { return false; }
		if ( CVideoOptionsFields::Info( _vfField ).vftType == CVideoOptionsFields::LSN_VFT_TEXT ) {
			std::wstring wsText;
			try {
				const std::u16string u16Text = CUtilities::Utf8ToUtf16( reinterpret_cast<const char8_t *>(_sText.c_str()) );
				wsText.assign( u16Text.begin(), u16Text.end() );
			}
			catch ( ... ) { return false; }
			CVideoOptionsFields::LSN_FIELD_TARGET ftTarget = Target( _sPage );
			if ( !CVideoOptionsFields::SetText( _vfField, ftTarget, wsText ) ) { return false; }
			Apply();
			std::vector<double> vRatios;
			return CVideoOptionsFields::EvaluateAspect( wsText, vRatios );
		}
		double dValue = 0.0;
		if ( !CAudioPageModel::ParseDouble( _sText, dValue ) ) { return false; }
		CVideoOptionsFields::LSN_FIELD_TARGET ftTarget = Target( _sPage );
		if ( !CVideoOptionsFields::SetValue( _vfField, ftTarget, dValue ) ) { return false; }
		Apply();
		return true;
	}

	/**
	 * Gets the text of the label beside a text field (CVideoOptionsFields::LSN_VFT_TEXT):  the result of its expression.
	 *
	 * \param _sPage The page index.
	 * \param _vfField The field.
	 * \return Returns the UTF-8 text (with a "\n" between lines).
	 */
	std::string CVideoOptionsModel::ResultText( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const {
		const std::wstring wsText = CVideoOptionsFields::ResultText( _vfField, Target( _sPage ) );
		return CCheatsModel::ToUtf8( wsText );
	}

	/**
	 * Restores the default values of a page and applies the options.
	 *
	 * \param _sPage The page index.
	 */
	void CVideoOptionsModel::RestoreDefaults( size_t _sPage ) {
		if ( !CanEdit( _sPage ) ) { return; }
		CVideoOptionsFields::LSN_FIELD_TARGET ftTarget = Target( _sPage );
		CVideoOptionsFields::RestoreDefaults( ftTarget );
		Apply();
	}

	/**
	 * Restores the default values of the convolution group of a page and applies the options.
	 *
	 * \param _sPage The page index.
	 */
	void CVideoOptionsModel::RestoreConvolutionDefaults( size_t _sPage ) {
		if ( !CanEdit( _sPage ) ) { return; }
		CVideoOptionsFields::LSN_FIELD_TARGET ftTarget = Target( _sPage );
		CVideoOptionsFields::RestoreConvolutionDefaults( ftTarget );
		Apply();
	}

	/**
	 * Gets the folder in which to start browsing for a palette file:  the folder from which a palette file was last chosen, or else the folder of
	 *	the page's palette, or else the folder of the palettes that come with BeesNES.
	 *
	 * \param _sPage The page index.
	 * \return Returns the UTF-8 folder.
	 */
	std::string CVideoOptionsModel::PaletteFolder( size_t _sPage ) const {
		const CVideoOptionsFields::LSN_FIELD_TARGET ftTarget = Target( _sPage );
		try {
			if ( m_ppeEmu && !Options().wsPaletteFolder.empty() ) {
				const std::u8string u8Folder = std::filesystem::path( Options().wsPaletteFolder ).u8string();
				return std::string( u8Folder.begin(), u8Folder.end() );
			}
			if ( ftTarget.ppoPalette && !ftTarget.ppoPalette->wsPath.empty() ) {
				const std::u8string u8Folder = std::filesystem::path( ftTarget.ppoPalette->wsPath ).parent_path().u8string();
				return std::string( u8Folder.begin(), u8Folder.end() );
			}
			const std::u8string u8Folder = std::filesystem::path( CVideoOptionsFields::PaletteFolder() ).u8string();
			return std::string( u8Folder.begin(), u8Folder.end() );
		}
		catch ( ... ) { return std::string(); }
	}

	/**
	 * Sets the palette file of a page and applies the options.
	 *
	 * \param _sPage The page index.
	 * \param _sPath The UTF-8 path of the palette file.
	 */
	void CVideoOptionsModel::SetPaletteFile( size_t _sPage, const std::string &_sPath ) {
		if ( !CanEdit( _sPage ) || _sPath.empty() ) { return; }
		CVideoOptionsFields::LSN_FIELD_TARGET ftTarget = Target( _sPage );
		if ( !ftTarget.ppoPalette ) { return; }
		try {
			const std::filesystem::path pPath( std::u8string( _sPath.begin(), _sPath.end() ) );
			ftTarget.ppoPalette->wsPath = pPath.wstring();
			Options().wsPaletteFolder = pPath.parent_path().wstring();
		}
		catch ( ... ) { return; }
		CVideoOptionsFields::ApplyCustomPalette( ftTarget );
		Apply();
	}

	/**
	 * Gets the colors of the palette of a page for the preview, as the selected filter would show them.
	 *
	 * \param _sPage The page index.
	 * \return Returns the colors as 0xAARRGGBB, or nothing if there is no palette.
	 */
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

	/**
	 * Determines whether the palette preview shows the index of each color.
	 *
	 * \param _sPage The page index.
	 * \return Returns true if the indices are shown.
	 */
	bool CVideoOptionsModel::ShowIndices( size_t _sPage ) const {
		return Checked( _sPage, CVideoOptionsFields::LSN_VF_PALETTE_SHOW_INDICES );
	}

	/**
	 * Restores the options backed up by Init() and applies them.
	 */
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

	/**
	 * Converts a wide string to UTF-8.
	 *
	 * \param _pwcText The string to convert.
	 * \return Returns the UTF-8 string, or an empty string on failure.
	 */
	std::string CVideoOptionsModel::ToUtf8( const wchar_t * _pwcText ) {
		if ( !_pwcText ) { return std::string(); }
		const std::string u8Text = CCheatsModel::ToUtf8( std::wstring( _pwcText ) );
		std::string sRet;
		for ( size_t I = 0; I < u8Text.size(); ++I ) {
			if ( u8Text[I] == '&' ) {
				if ( I + 1 < u8Text.size() && u8Text[I+1] == '&' ) { sRet.push_back( '&' ); ++I; }
				continue;
			}
			sRet.push_back( char( u8Text[I] ) );
		}
		return sRet;
	}

	/**
	 * Determines whether a field is laid out as a row (anything but the palette display).
	 *
	 * \param _vfField The field.
	 * \return Returns true if the field is a row.
	 */
	bool CVideoOptionsModel::IsRow( CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) {
		return CVideoOptionsFields::Info( _vfField ).vftType != CVideoOptionsFields::LSN_VFT_DISPLAY;
	}

	/**
	 * Gets the options a page edits.
	 *
	 * \param _sPage The page index.
	 * \return Returns the options targeted by the page.
	 */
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

	/**
	 * Gets the options of the emulator.
	 *
	 * \return Returns the options.
	 */
	LSN_OPTIONS & CVideoOptionsModel::Options() const {
		return m_ppeEmu->Options();
	}

	/**
	 * Applies the video options to the emulator.
	 */
	void CVideoOptionsModel::Apply() {
		if ( m_ppeEmu ) { m_ppeEmu->ApplyVideoOptions(); }
	}

	/**
	 * Converts groups of fields to the groups of a page.
	 *
	 * \param _pfgGroups The groups.
	 * \param _sTotal The number of groups.
	 * \return Returns the groups of the page.
	 */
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
