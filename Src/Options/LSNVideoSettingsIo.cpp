#include "LSNVideoSettingsIo.h"
#include "../ColorSpace/LSNColorSpace.h"

#include <cmath>

namespace lsn {

	/** The tag that starts the video-filter section of the settings files ("LSVF"). */
	static constexpr uint32_t LSN_VIDEO_FILTER_SECTION_TAG = 0x4656534C;

	/** The layout version of the video-filter section of the settings files. */
	static constexpr uint32_t LSN_VIDEO_FILTER_SECTION_VERSION = 2;

	/** The tag that starts the host-display section of the settings file ("LSHD"). */
	static constexpr uint32_t LSN_HOST_DISPLAY_SECTION_TAG = 0x4448534C;

	/** The layout version of the host-display section of the settings file. */
	static constexpr uint32_t LSN_HOST_DISPLAY_SECTION_VERSION = 3;

	/**
	 * Loads palette settings.
	 *
	 * \param _ui32Version The file version.
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _poOptions The palette settings into which to load the settings data.
	 * \return Returns true if the settings data was loaded.
	 */
	bool CVideoSettingsIo::LoadPaletteSettings( uint32_t _ui32Version, CStream &_sFile, LSN_PALETTE_OPTIONS &_poOptions ) {
		_poOptions = LSN_PALETTE_OPTIONS();

		if ( !_sFile.ReadStringU16( _poOptions.wsPath ) ) { return false; }
		CNesPalette::LSN_GAMMA gStored[LSN_PM_CONSOLE_TOTAL];
		const size_t stStored = StoredRegionCount( _ui32Version );
		for ( size_t I = 0; I < stStored; ++I ) {
			if ( !_sFile.Read( gStored[I] ) ) { return false; }
			if ( gStored[I] >= CNesPalette::LSN_G_TOTAL ) {
				gStored[I] = CNesPalette::LSN_G_CRT2;
			}
		}
		for ( size_t I = 0; I < std::size( _poOptions.gCrtGamma ); ++I ) {
			_poOptions.gCrtGamma[I] = gStored[StoredRegionIndex( _ui32Version, I )];
		}
		if ( !_sFile.Read( _poOptions.gMonitorGamma ) ) { return false; }
		if ( _poOptions.gMonitorGamma >= CNesPalette::LSN_G_TOTAL ) {
			_poOptions.gMonitorGamma = CNesPalette::LSN_G_sRGB;
		}
		if ( !_sFile.Read( _poOptions.bUseGlobal ) ) { return false; }
		return true;
	}

	/**
	 * Loads a palette setting for each region.  Files from before NTSC-J was added hold 5 regions; NTSC-J gets a copy of NTSC-M.
	 *
	 * \param _ui32Version The file version.
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _ppoOptions The LSN_PM_CONSOLE_TOTAL palette settings into which to load the settings data.
	 * \param _ppoDefaults Optional LSN_PM_CONSOLE_TOTAL palette settings copied into _ppoOptions (with bUseGlobal set) before loading.
	 *	They remain if loading fails.
	 * \return Returns true if the settings data was loaded.
	 */
	bool CVideoSettingsIo::LoadRegionPaletteSettings( uint32_t _ui32Version, CStream &_sFile, LSN_PALETTE_OPTIONS * _ppoOptions, const LSN_PALETTE_OPTIONS * _ppoDefaults ) {
		if ( _ppoDefaults ) {
			// If loading fails, the defaults remain.
			for ( size_t I = 0; I < LSN_PM_CONSOLE_TOTAL; ++I ) {
				_ppoOptions[I] = _ppoDefaults[I];
				_ppoOptions[I].bUseGlobal = true;
			}
		}
		LSN_PALETTE_OPTIONS poStored[LSN_PM_CONSOLE_TOTAL];
		const size_t stStored = StoredRegionCount( _ui32Version );
		for ( size_t I = 0; I < stStored; ++I ) {
			if ( !LoadPaletteSettings( _ui32Version, _sFile, poStored[I] ) ) { return false; }
		}
		for ( size_t I = 0; I < LSN_PM_CONSOLE_TOTAL; ++I ) {
			_ppoOptions[I] = poStored[StoredRegionIndex( _ui32Version, I )];
		}
		return true;
	}

	/**
	 * Saves palette settings.
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _poOptions The palette settings to write to the settings data.
	 * \return Returns true if the settings data was saved.
	 */
	bool CVideoSettingsIo::SavePaletteSettings( CStream &_sFile, const LSN_PALETTE_OPTIONS &_poOptions ) {
		if ( !_sFile.WriteStringU16( _poOptions.wsPath ) ) { return false; }
		for ( size_t I = 0; I < std::size( _poOptions.gCrtGamma ); ++I ) {
			if ( !_sFile.Write( _poOptions.gCrtGamma[I] ) ) { return false; }
		}
		if ( !_sFile.Write( _poOptions.gMonitorGamma ) ) { return false; }
		if ( !_sFile.Write( _poOptions.bUseGlobal ) ) { return false; }
		return true;
	}

	/**
	 * Reads a floating-point value and stores it only if it is finite.
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _tValue The value to update.  It is left unchanged if the stored value is not finite.
	 * \return Returns true if the value was read.
	 * \tparam _tType The floating-point type to read.
	 */
	template <typename _tType>
	static bool ReadFiniteSetting( CStream &_sFile, _tType &_tValue ) {
		_tType tTmp;
		if ( !_sFile.Read( tTmp ) ) { return false; }
		if ( std::isfinite( tTmp ) ) { _tValue = tTmp; }
		return true;
	}

	/**
	 * Reads an integer value and stores it only if it is within a given inclusive range.
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _tValue The value to update.  It is left unchanged if the stored value is out of range.
	 * \param _i64Min The minimum allowed value.
	 * \param _i64Max The maximum allowed value.
	 * \return Returns true if the value was read.
	 * \tparam _tStored The type of the value as stored in the file.
	 * \tparam _tType The type of the value to update.
	 */
	template <typename _tStored, typename _tType>
	static bool ReadRangedSetting( CStream &_sFile, _tType &_tValue, int64_t _i64Min, int64_t _i64Max ) {
		_tStored tTmp;
		if ( !_sFile.Read( tTmp ) ) { return false; }
		if ( int64_t( tTmp ) >= _i64Min && int64_t( tTmp ) <= _i64Max ) { _tValue = _tType( tTmp ); }
		return true;
	}

	/**
	 * Reads a Boolean value.
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _bValue Holds the returned value.
	 * \return Returns true if the value was read.
	 */
	static bool ReadBoolSetting( CStream &_sFile, bool &_bValue ) {
		uint8_t ui8Tmp;
		if ( !_sFile.Read( ui8Tmp ) ) { return false; }
		_bValue = ui8Tmp != 0;
		return true;
	}

	/**
	 * Reads a color space.  Settings versions from LSN_BEESNES_SETTINGS_VERSION_TV_CONTROLS on store its ID (see
	 *	CColorSpace::LSN_COLOR_SPACE_DATA::pcId), so color spaces can be added anywhere in the list; older versions stored its index in
	 *	the list as it was then (see CColorSpace::FromLegacyIndex()).
	 *
	 * \param _ui32Version The file version.
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _cspValue The value to update.  It is left unchanged if the stored color space is unknown.
	 * \return Returns true if the value was read.
	 */
	static bool ReadColorSpaceSetting( uint32_t _ui32Version, CStream &_sFile, CColorSpace::LSN_COLOR_SPACE &_cspValue ) {
		CColorSpace::LSN_COLOR_SPACE cspTmp = CColorSpace::LSN_CSP_TOTAL;
		if ( _ui32Version < LSN_BEESNES_SETTINGS_VERSION_TV_CONTROLS ) {
			uint32_t ui32Index;
			if ( !_sFile.Read( ui32Index ) ) { return false; }
			cspTmp = CColorSpace::FromLegacyIndex( ui32Index );
		}
		else {
			std::string sId;
			if ( !_sFile.ReadString( sId ) ) { return false; }
			cspTmp = CColorSpace::FromId( sId.c_str() );
		}
		if ( cspTmp < CColorSpace::LSN_CSP_TOTAL ) { _cspValue = cspTmp; }
		return true;
	}

	/**
	 * Writes a color space (its ID; see ReadColorSpaceSetting()).
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _cspValue The color space to write.
	 * \return Returns true if the value was written.
	 */
	static bool WriteColorSpaceSetting( CStream &_sFile, CColorSpace::LSN_COLOR_SPACE _cspValue ) {
		const char * pcId = CColorSpace::Data( _cspValue ).pcId;
		return _sFile.WriteString( std::u8string( reinterpret_cast<const char8_t *>(pcId) ) );
	}

	/**
	 * Loads the settings of every filter for every region.
	 *
	 * \param _ui32Version The file version.
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _vfoOptions The filter settings into which to load the settings data.  Values that are missing or invalid are left unchanged.
	 * \return Returns true if the settings data was loaded.
	 */
	bool CVideoSettingsIo::LoadVideoFilterSettings( uint32_t _ui32Version, CStream &_sFile, LSN_VIDEO_FILTER_OPTIONS &_vfoOptions ) {
		// The section starts with a tag and its own version.  Data without the tag was written before the current layout and is ignored
		//	(the defaults remain).
		uint32_t ui32Tag, ui32SectionVersion;
		if ( !_sFile.ReadUi32( ui32Tag ) ) { return false; }
		if ( ui32Tag != LSN_VIDEO_FILTER_SECTION_TAG ) { return true; }
		if ( !_sFile.ReadUi32( ui32SectionVersion ) ) { return false; }
		if ( ui32SectionVersion != LSN_VIDEO_FILTER_SECTION_VERSION ) { return true; }

		// Each region is stored by its LSN_PPU_METRICS value; regions added later are left at their defaults and regions that no longer
		//	exist are skipped.
		uint32_t ui32Total;
		if ( !_sFile.ReadUi32( ui32Total ) ) { return false; }
		if ( ui32Total > 64 ) { return false; }
		for ( uint32_t I = 0; I < ui32Total; ++I ) {
			LSN_FILTER_REGION_OPTIONS froTmp = LSN_FILTER_REGION_OPTIONS::Defaults( LSN_PPU_METRICS( I < LSN_PM_CONSOLE_TOTAL ? I : 0 ) );
			LSN_FILTER_REGION_OPTIONS & froDst = I < LSN_PM_CONSOLE_TOTAL ? _vfoOptions.froRegions[I] : froTmp;
			if ( !LoadFilterRegionSettings( _ui32Version, _sFile, froDst ) ) { return false; }
		}
		return true;
	}

	/**
	 * Saves the settings of every filter for every region.
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _vfoOptions The filter settings to write to the settings data.
	 * \return Returns true if the settings data was saved.
	 */
	bool CVideoSettingsIo::SaveVideoFilterSettings( CStream &_sFile, const LSN_VIDEO_FILTER_OPTIONS &_vfoOptions ) {
		if ( !_sFile.WriteUi32( LSN_VIDEO_FILTER_SECTION_TAG ) ) { return false; }
		if ( !_sFile.WriteUi32( LSN_VIDEO_FILTER_SECTION_VERSION ) ) { return false; }
		if ( !_sFile.WriteUi32( uint32_t( LSN_PM_CONSOLE_TOTAL ) ) ) { return false; }
		for ( size_t I = 0; I < LSN_PM_CONSOLE_TOTAL; ++I ) {
			if ( !SaveFilterRegionSettings( _sFile, _vfoOptions.froRegions[I] ) ) { return false; }
		}
		return true;
	}

	/**
	 * Loads the settings of every filter for a single region.
	 *
	 * \param _ui32Version The file version.
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _froOptions The filter settings into which to load the settings data.  Values that are invalid are left unchanged.
	 * \return Returns true if the settings data was loaded.
	 */
	bool CVideoSettingsIo::LoadFilterRegionSettings( uint32_t _ui32Version, CStream &_sFile, LSN_FILTER_REGION_OPTIONS &_froOptions ) {
		if ( !ReadBoolSetting( _sFile, _froOptions.bUseGlobal ) ) { return false; }

		if ( !LoadGpuFilterSettings( _ui32Version, _sFile, _froOptions.gfoPalette ) ) { return false; }

		if ( !LoadBlarggFilterSettings( _sFile, _froOptions.boBlarggNtsc ) ) { return false; }
		if ( !LoadGpuFilterSettings( _ui32Version, _sFile, _froOptions.gfoBlargg ) ) { return false; }

		if ( !LoadLmp88959FilterSettings( _sFile, _froOptions.lsLmpNtscCpu ) ) { return false; }
		if ( !LoadLmp88959FilterSettings( _sFile, _froOptions.lsLmpNtscGpu ) ) { return false; }
		if ( !LoadGpuFilterSettings( _ui32Version, _sFile, _froOptions.gfoLmpNtsc ) ) { return false; }
		if ( !LoadLmp88959FilterSettings( _sFile, _froOptions.lsLmpPalCpu ) ) { return false; }
		if ( !LoadLmp88959FilterSettings( _sFile, _froOptions.lsLmpPalGpu ) ) { return false; }
		if ( !LoadGpuFilterSettings( _ui32Version, _sFile, _froOptions.gfoLmpPal ) ) { return false; }

		if ( !LoadLSpiroFilterSettings( _ui32Version, _sFile, _froOptions.lsoLSpiroCpu ) ) { return false; }
		if ( !LoadLSpiroFilterSettings( _ui32Version, _sFile, _froOptions.lsoLSpiroGpu ) ) { return false; }
		if ( !LoadGpuFilterSettings( _ui32Version, _sFile, _froOptions.gfoLSpiro ) ) { return false; }
		return true;
	}

	/**
	 * Saves the settings of every filter for a single region.
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _froOptions The filter settings to write to the settings data.
	 * \return Returns true if the settings data was saved.
	 */
	bool CVideoSettingsIo::SaveFilterRegionSettings( CStream &_sFile, const LSN_FILTER_REGION_OPTIONS &_froOptions ) {
		if ( !_sFile.Write( uint8_t( _froOptions.bUseGlobal ? 1 : 0 ) ) ) { return false; }

		if ( !SaveGpuFilterSettings( _sFile, _froOptions.gfoPalette ) ) { return false; }

		if ( !SaveBlarggFilterSettings( _sFile, _froOptions.boBlarggNtsc ) ) { return false; }
		if ( !SaveGpuFilterSettings( _sFile, _froOptions.gfoBlargg ) ) { return false; }

		if ( !SaveLmp88959FilterSettings( _sFile, _froOptions.lsLmpNtscCpu ) ) { return false; }
		if ( !SaveLmp88959FilterSettings( _sFile, _froOptions.lsLmpNtscGpu ) ) { return false; }
		if ( !SaveGpuFilterSettings( _sFile, _froOptions.gfoLmpNtsc ) ) { return false; }
		if ( !SaveLmp88959FilterSettings( _sFile, _froOptions.lsLmpPalCpu ) ) { return false; }
		if ( !SaveLmp88959FilterSettings( _sFile, _froOptions.lsLmpPalGpu ) ) { return false; }
		if ( !SaveGpuFilterSettings( _sFile, _froOptions.gfoLmpPal ) ) { return false; }

		if ( !SaveLSpiroFilterSettings( _sFile, _froOptions.lsoLSpiroCpu ) ) { return false; }
		if ( !SaveLSpiroFilterSettings( _sFile, _froOptions.lsoLSpiroGpu ) ) { return false; }
		if ( !SaveGpuFilterSettings( _sFile, _froOptions.gfoLSpiro ) ) { return false; }
		return true;
	}

	/**
	 * Loads the settings shared by all GPU filters.
	 *
	 * \param _ui32Version The file version.
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _gfoOptions The settings into which to load the settings data.  Values that are invalid are left unchanged.
	 * \return Returns true if the settings data was loaded.
	 */
	bool CVideoSettingsIo::LoadGpuFilterSettings( uint32_t _ui32Version, CStream &_sFile, LSN_GPU_FILTER_OPTIONS &_gfoOptions ) {
		if ( !ReadColorSpaceSetting( _ui32Version, _sFile, _gfoOptions.cspColorSpace ) ) { return false; }
		if ( _ui32Version < LSN_BEESNES_SETTINGS_VERSION_TV_CONTROLS ) {
			// The hue offset (removed).
			float fHueOffset;
			if ( !_sFile.Read( fHueOffset ) ) { return false; }
		}
		if ( !ReadRangedSetting<uint32_t>( _sFile, _gfoOptions.gGamma, 0, int64_t( CNesPalette::LSN_G_TOTAL ) - 1 ) ) { return false; }
		if ( !ReadFiniteSetting( _sFile, _gfoOptions.fCrt1White ) ) { return false; }
		if ( !ReadFiniteSetting( _sFile, _gfoOptions.fCrt1Brightness ) ) { return false; }
		if ( !ReadBoolSetting( _sFile, _gfoOptions.bPhosphorDecay ) ) { return false; }
		if ( !ReadFiniteSetting( _sFile, _gfoOptions.fPhosphorDecayLevel ) ) { return false; }
		if ( !ReadFiniteSetting( _sFile, _gfoOptions.fPhosphorDecayPeriod ) ) { return false; }
		if ( !ReadFiniteSetting( _sFile, _gfoOptions.fPhosphorRedMultiplier ) ) { return false; }
		if ( !ReadFiniteSetting( _sFile, _gfoOptions.fPhosphorBlueMultiplier ) ) { return false; }
		LSN_VIDEO_LIMITS::ClampPhosphor( _gfoOptions.fPhosphorDecayLevel, _gfoOptions.fPhosphorDecayPeriod );
		_gfoOptions.fPhosphorRedMultiplier = std::clamp( _gfoOptions.fPhosphorRedMultiplier, LSN_VIDEO_LIMITS::fMinPhosphorMultiplier, LSN_VIDEO_LIMITS::fMaxPhosphorMultiplier );
		_gfoOptions.fPhosphorBlueMultiplier = std::clamp( _gfoOptions.fPhosphorBlueMultiplier, LSN_VIDEO_LIMITS::fMinPhosphorMultiplier, LSN_VIDEO_LIMITS::fMaxPhosphorMultiplier );
		_gfoOptions.fCrt1White = std::clamp( _gfoOptions.fCrt1White, LSN_VIDEO_LIMITS::fMinCrt1White, LSN_VIDEO_LIMITS::fMaxCrt1White );
		_gfoOptions.fCrt1Brightness = std::clamp( _gfoOptions.fCrt1Brightness, LSN_VIDEO_LIMITS::fMinCrt1Brightness, LSN_VIDEO_LIMITS::fMaxCrt1Brightness );
		if ( !ReadRangedSetting<uint32_t>( _sFile, _gfoOptions.ui32VertSharpness, 1, 32 ) ) { return false; }
		if ( !ReadRangedSetting<uint32_t>( _sFile, _gfoOptions.ui32HorSharpness, 1, 32 ) ) { return false; }
		if ( !ReadBoolSetting( _sFile, _gfoOptions.bDynamicScaling ) ) { return false; }
		if ( !ReadBoolSetting( _sFile, _gfoOptions.bHighQualityResampler ) ) { return false; }
		for ( auto & ffThis : _gfoOptions.ffConvolution ) {
			// LSN_FF_TOTAL (none) is valid.
			if ( !ReadRangedSetting<uint32_t>( _sFile, ffThis, 0, int64_t( CResamplerBase::LSN_FF_TOTAL ) ) ) { return false; }
		}
		return true;
	}


	/**
	 * Saves the settings shared by all GPU filters.
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _gfoOptions The settings to write to the settings data.
	 * \return Returns true if the settings data was saved.
	 */
	bool CVideoSettingsIo::SaveGpuFilterSettings( CStream &_sFile, const LSN_GPU_FILTER_OPTIONS &_gfoOptions ) {
		if ( !WriteColorSpaceSetting( _sFile, _gfoOptions.cspColorSpace ) ) { return false; }
		if ( !_sFile.Write( uint32_t( _gfoOptions.gGamma ) ) ) { return false; }
		if ( !_sFile.Write( _gfoOptions.fCrt1White ) ) { return false; }
		if ( !_sFile.Write( _gfoOptions.fCrt1Brightness ) ) { return false; }
		if ( !_sFile.Write( uint8_t( _gfoOptions.bPhosphorDecay ? 1 : 0 ) ) ) { return false; }
		if ( !_sFile.Write( _gfoOptions.fPhosphorDecayLevel ) ) { return false; }
		if ( !_sFile.Write( _gfoOptions.fPhosphorDecayPeriod ) ) { return false; }
		if ( !_sFile.Write( _gfoOptions.fPhosphorRedMultiplier ) ) { return false; }
		if ( !_sFile.Write( _gfoOptions.fPhosphorBlueMultiplier ) ) { return false; }
		if ( !_sFile.Write( _gfoOptions.ui32VertSharpness ) ) { return false; }
		if ( !_sFile.Write( _gfoOptions.ui32HorSharpness ) ) { return false; }
		if ( !_sFile.Write( uint8_t( _gfoOptions.bDynamicScaling ? 1 : 0 ) ) ) { return false; }
		if ( !_sFile.Write( uint8_t( _gfoOptions.bHighQualityResampler ? 1 : 0 ) ) ) { return false; }
		for ( auto ffThis : _gfoOptions.ffConvolution ) {
			if ( !_sFile.Write( uint32_t( ffThis ) ) ) { return false; }
		}
		return true;
	}


	/**
	 * Loads the settings of a Blargg filter.
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _boOptions The settings into which to load the settings data.  Values that are invalid are left unchanged.
	 * \return Returns true if the settings data was loaded.
	 */
	bool CVideoSettingsIo::LoadBlarggFilterSettings( CStream &_sFile, LSN_BLARGG_OPTIONS &_boOptions ) {
		for ( double * pdThis : { &_boOptions.dHue, &_boOptions.dSaturation, &_boOptions.dContrast, &_boOptions.dBrightness, &_boOptions.dSharpness,
			&_boOptions.dGamma, &_boOptions.dResolution, &_boOptions.dArtifacts, &_boOptions.dFringing, &_boOptions.dBleed } ) {
			if ( !ReadFiniteSetting( _sFile, (*pdThis) ) ) { return false; }
		}
		if ( !ReadBoolSetting( _sFile, _boOptions.bMergeFields ) ) { return false; }
		return true;
	}

	/**
	 * Saves the settings of a Blargg filter.
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _boOptions The settings to write to the settings data.
	 * \return Returns true if the settings data was saved.
	 */
	bool CVideoSettingsIo::SaveBlarggFilterSettings( CStream &_sFile, const LSN_BLARGG_OPTIONS &_boOptions ) {
		for ( double dThis : { _boOptions.dHue, _boOptions.dSaturation, _boOptions.dContrast, _boOptions.dBrightness, _boOptions.dSharpness,
			_boOptions.dGamma, _boOptions.dResolution, _boOptions.dArtifacts, _boOptions.dFringing, _boOptions.dBleed } ) {
			if ( !_sFile.Write( dThis ) ) { return false; }
		}
		if ( !_sFile.Write( uint8_t( _boOptions.bMergeFields ? 1 : 0 ) ) ) { return false; }
		return true;
	}

	/**
	 * Loads the settings of an LMP88959 filter.
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _lsOptions The settings into which to load the settings data.  Values that are invalid are left unchanged.
	 * \return Returns true if the settings data was loaded.
	 */
	bool CVideoSettingsIo::LoadLmp88959FilterSettings( CStream &_sFile, LSN_LMP88959_SETTINGS &_lsOptions ) {
		for ( int32_t * pi32This : { &_lsOptions.i32Hue, &_lsOptions.i32Brightness, &_lsOptions.i32Contrast, &_lsOptions.i32Saturation,
			&_lsOptions.i32BlackPoint, &_lsOptions.i32WhitePoint, &_lsOptions.i32Noise } ) {
			if ( !ReadRangedSetting<int32_t>( _sFile, (*pi32This), -100000, 100000 ) ) { return false; }
		}
		if ( !ReadBoolSetting( _sFile, _lsOptions.bBlend ) ) { return false; }
		if ( !ReadRangedSetting<uint32_t>( _sFile, _lsOptions.ui32BorderColor, 0, 0x3F ) ) { return false; }
		if ( !ReadBoolSetting( _sFile, _lsOptions.bVSync ) ) { return false; }
		if ( !ReadBoolSetting( _sFile, _lsOptions.bHSync ) ) { return false; }
		if ( !ReadBoolSetting( _sFile, _lsOptions.bChromaCorrection ) ) { return false; }
		if ( !ReadRangedSetting<int32_t>( _sFile, _lsOptions.i32YOffset, -64, 64 ) ) { return false; }
		return true;
	}

	/**
	 * Saves the settings of an LMP88959 filter.
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _lsOptions The settings to write to the settings data.
	 * \return Returns true if the settings data was saved.
	 */
	bool CVideoSettingsIo::SaveLmp88959FilterSettings( CStream &_sFile, const LSN_LMP88959_SETTINGS &_lsOptions ) {
		for ( int32_t i32This : { _lsOptions.i32Hue, _lsOptions.i32Brightness, _lsOptions.i32Contrast, _lsOptions.i32Saturation,
			_lsOptions.i32BlackPoint, _lsOptions.i32WhitePoint, _lsOptions.i32Noise } ) {
			if ( !_sFile.Write( i32This ) ) { return false; }
		}
		if ( !_sFile.Write( uint8_t( _lsOptions.bBlend ? 1 : 0 ) ) ) { return false; }
		if ( !_sFile.Write( _lsOptions.ui32BorderColor ) ) { return false; }
		if ( !_sFile.Write( uint8_t( _lsOptions.bVSync ? 1 : 0 ) ) ) { return false; }
		if ( !_sFile.Write( uint8_t( _lsOptions.bHSync ? 1 : 0 ) ) ) { return false; }
		if ( !_sFile.Write( uint8_t( _lsOptions.bChromaCorrection ? 1 : 0 ) ) ) { return false; }
		if ( !_sFile.Write( _lsOptions.i32YOffset ) ) { return false; }
		return true;
	}

	/**
	 * Loads the settings of an L. Spiro filter.
	 *
	 * \param _ui32Version The file version.
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _lsoOptions The settings into which to load the settings data.  Values that are invalid are left unchanged.
	 * \return Returns true if the settings data was loaded.
	 */
	bool CVideoSettingsIo::LoadLSpiroFilterSettings( uint32_t _ui32Version, CStream &_sFile, LSN_LSPIRO_OPTIONS &_lsoOptions ) {
		if ( !ReadRangedSetting<uint16_t>( _sFile, _lsoOptions.ui16WidthScale, 1, 64 ) ) { return false; }
		if ( !ReadRangedSetting<uint32_t>( _sFile, _lsoOptions.ui32KernelSizeY, 1, 128 ) ) { return false; }
		if ( !ReadRangedSetting<uint32_t>( _sFile, _lsoOptions.ui32KernelSizeChroma, 1, 128 ) ) { return false; }
		if ( !ReadRangedSetting<uint32_t>( _sFile, _lsoOptions.ffFilterY, 0, int64_t( LSN_FF_FUNC_TOTAL ) - 1 ) ) { return false; }
		if ( !ReadFiniteSetting( _sFile, _lsoOptions.fFilterYParms[0] ) ) { return false; }
		if ( !ReadFiniteSetting( _sFile, _lsoOptions.fFilterYParms[1] ) ) { return false; }
		if ( !ReadRangedSetting<uint32_t>( _sFile, _lsoOptions.ffFilterChroma, 0, int64_t( LSN_FF_FUNC_TOTAL ) - 1 ) ) { return false; }
		if ( !ReadFiniteSetting( _sFile, _lsoOptions.fFilterChromaParms[0] ) ) { return false; }
		if ( !ReadFiniteSetting( _sFile, _lsoOptions.fFilterChromaParms[1] ) ) { return false; }
		if ( _ui32Version < LSN_BEESNES_SETTINGS_VERSION_FLOAT_PARMS ) {
			ConvertOldKernelParms( _lsoOptions.ffFilterY, _lsoOptions.fFilterYParms );
			ConvertOldKernelParms( _lsoOptions.ffFilterChroma, _lsoOptions.fFilterChromaParms );
		}
		for ( float * pfThis : { &_lsoOptions.fHue, &_lsoOptions.fGamma, &_lsoOptions.fBrightness, &_lsoOptions.fSaturation, &_lsoOptions.fContrast, &_lsoOptions.fBlackLevel,
			&_lsoOptions.fWhiteLevel, &_lsoOptions.fBleed, &_lsoOptions.fPhosphorDecayPeriod, &_lsoOptions.fPhosphorDecayLevel } ) {
			if ( !ReadFiniteSetting( _sFile, (*pfThis) ) ) { return false; }
		}
		if ( _ui32Version < LSN_BEESNES_SETTINGS_VERSION_TV_CONTROLS ) {
			// The brightness was a gain and the contrast a gain around 0.5:  Y' = Y * Brightness * Contrast + 0.5 * (1 - Contrast), with the
			//	chroma multiplied by Brightness * Contrast.  Now the contrast is the whole gain and the brightness the offset.
			const float fOldBrightness = _lsoOptions.fBrightness, fOldContrast = _lsoOptions.fContrast;
			_lsoOptions.fContrast = fOldBrightness * fOldContrast;
			_lsoOptions.fBrightness = 0.5f * (1.0f - fOldContrast);
		}
		LSN_VIDEO_LIMITS::ClampPhosphor( _lsoOptions.fPhosphorDecayLevel, _lsoOptions.fPhosphorDecayPeriod );
		_lsoOptions.fBleed = std::clamp( _lsoOptions.fBleed, 0.0f, LSN_VIDEO_LIMITS::fMaxBleed );
		if ( !ReadRangedSetting<uint8_t>( _sFile, _lsoOptions.cfCombFilter, 0, int64_t( CLSpiroPalFilterBase::LSN_CF_TOTAL ) - 1 ) ) { return false; }
		if ( !ReadRangedSetting<uint8_t>( _sFile, _lsoOptions.cfNtscCombFilter, 0, int64_t( CLSpiroNtscFilterBase::LSN_CF_TOTAL ) - 1 ) ) { return false; }
		if ( !ReadFiniteSetting( _sFile, _lsoOptions.fCombWeight ) ) { return false; }
		_lsoOptions.fCombWeight = std::clamp( _lsoOptions.fCombWeight, 0.0f, 1.0f );
		if ( !ReadRangedSetting<uint16_t>( _sFile, _lsoOptions.ui16PixelToSignal, 1, 64 ) ) { return false; }
		if ( !ReadRangedSetting<uint32_t>( _sFile, _lsoOptions.ntNoiseType, 0, int64_t( LSN_NT_TOTAL ) - 1 ) ) { return false; }
		if ( !ReadFiniteSetting( _sFile, _lsoOptions.fNoiseAmount ) ) { return false; }
		_lsoOptions.fNoiseAmount = std::clamp( _lsoOptions.fNoiseAmount, 0.0f, LSN_VIDEO_LIMITS::fMaxNoiseAmount );
		if ( _ui32Version >= LSN_BEESNES_SETTINGS_VERSION_DEMODULATOR ) {
			if ( !ReadRangedSetting<uint32_t>( _sFile, _lsoOptions.dmDemodulator, 0, int64_t( CColorSpace::LSN_DM_TOTAL ) - 1 ) ) { return false; }
		}
		return true;
	}

	/**
	 * Converts the parameters of a filter function saved by a settings version older than LSN_BEESNES_SETTINGS_VERSION_FLOAT_PARMS
	 *	(Lanczos:  lobes = parameter 0 / parameter 1; Kaiser:  beta = parameter 0 / 100; CRT Hump:  width = parameter 0 / 100 and
	 *	power = parameter 1 / 100) to the values used directly.
	 *
	 * \param _ffFunc The filter function.
	 * \param _pfParms The 2 parameters to convert.
	 */
	void CVideoSettingsIo::ConvertOldKernelParms( LSN_FILTER_FUNC _ffFunc, float * _pfParms ) {
		switch ( _ffFunc ) {
			case LSN_FF_LANCZOSX : {
				_pfParms[0] = (_pfParms[1] != 0.0f) ? (_pfParms[0] / _pfParms[1]) : 3.0f;
				_pfParms[1] = 0.0f;
				break;
			}
			case LSN_FF_KAISER : {
				_pfParms[0] /= 100.0f;
				break;
			}
			case LSN_FF_CRT_HUMP : {
				_pfParms[0] /= 100.0f;
				_pfParms[1] /= 100.0f;
				break;
			}
			default : {}
		}
	}

	/**
	 * Saves the settings of an L. Spiro filter.
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _lsoOptions The settings to write to the settings data.
	 * \return Returns true if the settings data was saved.
	 */
	bool CVideoSettingsIo::SaveLSpiroFilterSettings( CStream &_sFile, const LSN_LSPIRO_OPTIONS &_lsoOptions ) {
		if ( !_sFile.Write( _lsoOptions.ui16WidthScale ) ) { return false; }
		if ( !_sFile.Write( _lsoOptions.ui32KernelSizeY ) ) { return false; }
		if ( !_sFile.Write( _lsoOptions.ui32KernelSizeChroma ) ) { return false; }
		if ( !_sFile.Write( uint32_t( _lsoOptions.ffFilterY ) ) ) { return false; }
		if ( !_sFile.Write( _lsoOptions.fFilterYParms[0] ) ) { return false; }
		if ( !_sFile.Write( _lsoOptions.fFilterYParms[1] ) ) { return false; }
		if ( !_sFile.Write( uint32_t( _lsoOptions.ffFilterChroma ) ) ) { return false; }
		if ( !_sFile.Write( _lsoOptions.fFilterChromaParms[0] ) ) { return false; }
		if ( !_sFile.Write( _lsoOptions.fFilterChromaParms[1] ) ) { return false; }
		for ( float fThis : { _lsoOptions.fHue, _lsoOptions.fGamma, _lsoOptions.fBrightness, _lsoOptions.fSaturation, _lsoOptions.fContrast, _lsoOptions.fBlackLevel,
			_lsoOptions.fWhiteLevel, _lsoOptions.fBleed, _lsoOptions.fPhosphorDecayPeriod, _lsoOptions.fPhosphorDecayLevel } ) {
			if ( !_sFile.Write( fThis ) ) { return false; }
		}
		if ( !_sFile.Write( uint8_t( _lsoOptions.cfCombFilter ) ) ) { return false; }
		if ( !_sFile.Write( uint8_t( _lsoOptions.cfNtscCombFilter ) ) ) { return false; }
		if ( !_sFile.Write( _lsoOptions.fCombWeight ) ) { return false; }
		if ( !_sFile.Write( _lsoOptions.ui16PixelToSignal ) ) { return false; }
		if ( !_sFile.Write( uint32_t( _lsoOptions.ntNoiseType ) ) ) { return false; }
		if ( !_sFile.Write( _lsoOptions.fNoiseAmount ) ) { return false; }
		if ( !_sFile.Write( uint32_t( _lsoOptions.dmDemodulator ) ) ) { return false; }
		return true;
	}
	/**
	 * Loads the settings of the host display.
	 *
	 * \param _ui32Version The file version.
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _hdoOptions The settings into which to load the settings data.  Values that are invalid are left unchanged.
	 * \return Returns true if the settings data was loaded.
	 */
	bool CVideoSettingsIo::LoadHostDisplaySettings( uint32_t _ui32Version, CStream &_sFile, LSN_HOST_DISPLAY_OPTIONS &_hdoOptions ) {
		uint32_t ui32Tag, ui32SectionVersion;
		if ( !_sFile.ReadUi32( ui32Tag ) ) { return false; }
		if ( ui32Tag != LSN_HOST_DISPLAY_SECTION_TAG ) { return true; }
		if ( !_sFile.ReadUi32( ui32SectionVersion ) ) { return false; }
		if ( ui32SectionVersion < 1 || ui32SectionVersion > LSN_HOST_DISPLAY_SECTION_VERSION ) { return true; }

		CColorSpace::LSN_DISPLAY_SETTINGS & dsDisplay = _hdoOptions.dsDisplay;
		if ( !ReadColorSpaceSetting( _ui32Version, _sFile, dsDisplay.cspColorSpace ) ) { return false; }
		CNesPalette::LSN_GAMMA gMonitor = dsDisplay.gGamma;
		if ( !ReadRangedSetting<uint32_t>( _sFile, gMonitor, 0, int64_t( CNesPalette::LSN_G_TOTAL ) - 1 ) ) { return false; }
		if ( CColorSpace::IsMonitorGamma( gMonitor ) ) { dsDisplay.gGamma = gMonitor; }
		if ( !ReadRangedSetting<uint32_t>( _sFile, dsDisplay.waWhiteAdaptation, 0, int64_t( CColorSpace::LSN_WA_TOTAL ) - 1 ) ) { return false; }
		if ( !ReadRangedSetting<uint32_t>( _sFile, dsDisplay.gmGamutMapping, 0, int64_t( CColorSpace::LSN_GM_TOTAL ) - 1 ) ) { return false; }
		if ( !ReadRangedSetting<uint32_t>( _sFile, dsDisplay.orOutputRange, 0, int64_t( CColorSpace::LSN_OR_TOTAL ) - 1 ) ) { return false; }
		if ( ui32SectionVersion >= 2 ) {
			if ( !ReadBoolSetting( _sFile, _hdoOptions.bVSync ) ) { return false; }
		}
		if ( ui32SectionVersion >= 3 ) {
			LSN_HOST_DISPLAY_OPTIONS::LSN_ASPECT_PRESETS apPreset = _hdoOptions.apAspectPreset;
			if ( !ReadRangedSetting<uint32_t>( _sFile, apPreset, 0, int64_t( LSN_HOST_DISPLAY_OPTIONS::LSN_AP_TOTAL ) - 1 ) ) { return false; }
			std::wstring wsAspect;
			if ( !_sFile.ReadStringU16( wsAspect ) ) { return false; }
			if ( wsAspect.find_first_not_of( L" \t" ) != std::wstring::npos ) {
				_hdoOptions.wsAspectRatio = wsAspect;
				_hdoOptions.apAspectPreset = apPreset;
			}
		}
		return true;
	}

	/**
	 * Saves the settings of the host display.
	 *
	 * \param _sFile The in-memory stream of the settings file.
	 * \param _hdoOptions The settings to write to the settings data.
	 * \return Returns true if the settings data was saved.
	 */
	bool CVideoSettingsIo::SaveHostDisplaySettings( CStream &_sFile, const LSN_HOST_DISPLAY_OPTIONS &_hdoOptions ) {
		if ( !_sFile.WriteUi32( LSN_HOST_DISPLAY_SECTION_TAG ) ) { return false; }
		if ( !_sFile.WriteUi32( LSN_HOST_DISPLAY_SECTION_VERSION ) ) { return false; }
		const CColorSpace::LSN_DISPLAY_SETTINGS & dsDisplay = _hdoOptions.dsDisplay;
		if ( !WriteColorSpaceSetting( _sFile, dsDisplay.cspColorSpace ) ) { return false; }
		if ( !_sFile.Write( uint32_t( dsDisplay.gGamma ) ) ) { return false; }
		if ( !_sFile.Write( uint32_t( dsDisplay.waWhiteAdaptation ) ) ) { return false; }
		if ( !_sFile.Write( uint32_t( dsDisplay.gmGamutMapping ) ) ) { return false; }
		if ( !_sFile.Write( uint32_t( dsDisplay.orOutputRange ) ) ) { return false; }
		if ( !_sFile.Write( uint8_t( _hdoOptions.bVSync ? 1 : 0 ) ) ) { return false; }
		if ( !_sFile.Write( uint32_t( _hdoOptions.apAspectPreset ) ) ) { return false; }
		if ( !_sFile.WriteStringU16( _hdoOptions.wsAspectRatio ) ) { return false; }
		return true;
	}

}
