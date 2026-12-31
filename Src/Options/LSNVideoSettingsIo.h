#pragma once

#include "../LSNLSpiroNes.h"
#include "../Utilities/LSNStream.h"
#include "../Utilities/LSNUtilities.h"
#include "LSNPaletteOptions.h"
#include "LSNVideoFilterOptions.h"

#define LSN_BEESNES_SETTINGS_VERSION			10
/** The last settings version written before NTSC-J was added (5 regions:  NTSC, PAL, Dendy, PAL-M, PAL-N). */
#define LSN_BEESNES_SETTINGS_VERSION_5_REGIONS	2
/** The first settings version in which the parameters of the filter functions are the values used directly (Lanczos lobes, Kaiser beta, etc.). */
#define LSN_BEESNES_SETTINGS_VERSION_FLOAT_PARMS	4
/** The first settings version that saves the decoder chip (demodulator) of the L. Spiro filters. */
#define LSN_BEESNES_SETTINGS_VERSION_DEMODULATOR	5
/** The first settings version in which the brightness of the L. Spiro filters is a black-level offset and their contrast is a gain from black (as on a
 *	television), color spaces are saved by ID, and the GPU filters have no hue offset. */
#define LSN_BEESNES_SETTINGS_VERSION_TV_CONTROLS	6
/** The first settings version that saves the turbo patterns of the turbo buttons and the global turbo speed multiplier. */
#define LSN_BEESNES_SETTINGS_VERSION_TURBO		7
/** The first settings version that saves whether the per-game input settings use the global settings. */
#define LSN_BEESNES_SETTINGS_VERSION_INPUT_GLOBAL	8
/** The first settings version that saves the volume of the signal interference (and in which the old Noise/Mains Hum setting became Signal
 *	Interference). */
#define LSN_BEESNES_SETTINGS_VERSION_SIGNAL_INTERFERENCE	9
/** The first settings version that saves the folders of the input-playback, palette, cheat-import, cheat-export, and WAV Editor Characteristics file
 *	pickers. */
#define LSN_BEESNES_SETTINGS_VERSION_FOLDERS	10

namespace lsn {

	class CVideoSettingsIo {
	public :
		/**
		 * Loads palette settings.
		 *
		 * \param _ui32Version The file version.
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _poOptions The palette settings into which to load the settings data.
		 * \return Returns true if the settings data was loaded.
		 */
		static bool								LoadPaletteSettings( uint32_t _ui32Version, CStream &_sFile, LSN_PALETTE_OPTIONS &_poOptions );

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
		static bool								LoadRegionPaletteSettings( uint32_t _ui32Version, CStream &_sFile, LSN_PALETTE_OPTIONS * _ppoOptions, const LSN_PALETTE_OPTIONS * _ppoDefaults );

		/**
		 * Saves palette settings.
		 *
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _poOptions The palette settings to write to the settings data.
		 * \return Returns true if the settings data was saved.
		 */
		static bool								SavePaletteSettings( CStream &_sFile, const LSN_PALETTE_OPTIONS &_poOptions );

		/**
		 * Loads the settings of every filter for every region.
		 *
		 * \param _ui32Version The file version.
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _vfoOptions The filter settings into which to load the settings data.  Values that are missing or invalid are left unchanged.
		 * \return Returns true if the settings data was loaded.
		 */
		static bool								LoadVideoFilterSettings( uint32_t _ui32Version, CStream &_sFile, LSN_VIDEO_FILTER_OPTIONS &_vfoOptions );

		/**
		 * Saves the settings of every filter for every region.
		 *
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _vfoOptions The filter settings to write to the settings data.
		 * \return Returns true if the settings data was saved.
		 */
		static bool								SaveVideoFilterSettings( CStream &_sFile, const LSN_VIDEO_FILTER_OPTIONS &_vfoOptions );

		/**
		 * Loads the settings of the host display.
		 *
		 * \param _ui32Version The file version.
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _hdoOptions The settings into which to load the settings data.  Values that are invalid are left unchanged.
		 * \return Returns true if the settings data was loaded.
		 */
		static bool								LoadHostDisplaySettings( uint32_t _ui32Version, CStream &_sFile, LSN_HOST_DISPLAY_OPTIONS &_hdoOptions );

		/**
		 * Saves the settings of the host display.
		 *
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _hdoOptions The settings to write to the settings data.
		 * \return Returns true if the settings data was saved.
		 */
		static bool								SaveHostDisplaySettings( CStream &_sFile, const LSN_HOST_DISPLAY_OPTIONS &_hdoOptions );

	protected :
		/**
		 * Gets the number of regions stored in a settings file of a given version.
		 *
		 * \param _ui32Version The file version.
		 * \return Returns the number of regions stored by the given version.
		 */
		static size_t							StoredRegionCount( uint32_t _ui32Version ) { return _ui32Version <= LSN_BEESNES_SETTINGS_VERSION_5_REGIONS ? 5 : LSN_PM_CONSOLE_TOTAL; }

		/**
		 * Converts a region index (an LSN_PPU_METRICS value) to its index in a settings file of a given version.  In files from before
		 *	NTSC-J was added, NTSC-J maps to NTSC-M and the regions after it are 1 lower.
		 *
		 * \param _ui32Version The file version.
		 * \param _stRegion The current region index.
		 * \return Returns the index of the region in the file.
		 */
		static size_t							StoredRegionIndex( uint32_t _ui32Version, size_t _stRegion ) {
			if ( _ui32Version > LSN_BEESNES_SETTINGS_VERSION_5_REGIONS ) { return _stRegion; }
			return _stRegion <= LSN_PM_NTSC_J ? 0 : (_stRegion - 1);
		}

		/**
		 * Loads the settings of every filter for a single region.
		 *
		 * \param _ui32Version The file version.
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _froOptions The filter settings into which to load the settings data.  Values that are invalid are left unchanged.
		 * \return Returns true if the settings data was loaded.
		 */
		static bool								LoadFilterRegionSettings( uint32_t _ui32Version, CStream &_sFile, LSN_FILTER_REGION_OPTIONS &_froOptions );

		/**
		 * Saves the settings of every filter for a single region.
		 *
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _froOptions The filter settings to write to the settings data.
		 * \return Returns true if the settings data was saved.
		 */
		static bool								SaveFilterRegionSettings( CStream &_sFile, const LSN_FILTER_REGION_OPTIONS &_froOptions );

		/**
		 * Loads the settings shared by all GPU filters.
		 *
		 * \param _ui32Version The file version.
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _gfoOptions The settings into which to load the settings data.  Values that are invalid are left unchanged.
		 * \return Returns true if the settings data was loaded.
		 */
		static bool								LoadGpuFilterSettings( uint32_t _ui32Version, CStream &_sFile, LSN_GPU_FILTER_OPTIONS &_gfoOptions );

		/**
		 * Saves the settings shared by all GPU filters.
		 *
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _gfoOptions The settings to write to the settings data.
		 * \return Returns true if the settings data was saved.
		 */
		static bool								SaveGpuFilterSettings( CStream &_sFile, const LSN_GPU_FILTER_OPTIONS &_gfoOptions );

		/**
		 * Loads the settings of a Blargg filter.
		 *
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _boOptions The settings into which to load the settings data.  Values that are invalid are left unchanged.
		 * \return Returns true if the settings data was loaded.
		 */
		static bool								LoadBlarggFilterSettings( CStream &_sFile, LSN_BLARGG_OPTIONS &_boOptions );

		/**
		 * Saves the settings of a Blargg filter.
		 *
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _boOptions The settings to write to the settings data.
		 * \return Returns true if the settings data was saved.
		 */
		static bool								SaveBlarggFilterSettings( CStream &_sFile, const LSN_BLARGG_OPTIONS &_boOptions );

		/**
		 * Loads the settings of an LMP88959 filter.
		 *
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _lsOptions The settings into which to load the settings data.  Values that are invalid are left unchanged.
		 * \return Returns true if the settings data was loaded.
		 */
		static bool								LoadLmp88959FilterSettings( CStream &_sFile, LSN_LMP88959_SETTINGS &_lsOptions );

		/**
		 * Saves the settings of an LMP88959 filter.
		 *
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _lsOptions The settings to write to the settings data.
		 * \return Returns true if the settings data was saved.
		 */
		static bool								SaveLmp88959FilterSettings( CStream &_sFile, const LSN_LMP88959_SETTINGS &_lsOptions );

		/**
		 * Loads the settings of an L. Spiro filter.
		 *
		 * \param _ui32Version The file version.
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _lsoOptions The settings into which to load the settings data.  Values that are invalid are left unchanged.
		 * \return Returns true if the settings data was loaded.
		 */
		static bool								LoadLSpiroFilterSettings( uint32_t _ui32Version, CStream &_sFile, LSN_LSPIRO_OPTIONS &_lsoOptions );

		/**
		 * Converts the parameters of a filter function saved by a settings version older than LSN_BEESNES_SETTINGS_VERSION_FLOAT_PARMS
		 *	(Lanczos:  lobes = parameter 0 / parameter 1; Kaiser:  beta = parameter 0 / 100; CRT Hump:  width = parameter 0 / 100 and
		 *	power = parameter 1 / 100) to the values used directly.
		 *
		 * \param _ffFunc The filter function.
		 * \param _pfParms The 2 parameters to convert.
		 */
		static void								ConvertOldKernelParms( LSN_FILTER_FUNC _ffFunc, float * _pfParms );

		/**
		 * Saves the settings of an L. Spiro filter.
		 *
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _lsoOptions The settings to write to the settings data.
		 * \return Returns true if the settings data was saved.
		 */
		static bool								SaveLSpiroFilterSettings( CStream &_sFile, const LSN_LSPIRO_OPTIONS &_lsoOptions );
	};

}
