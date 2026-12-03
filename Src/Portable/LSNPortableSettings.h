/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Settings for the macOS and Linux front ends, stored as JSON (via LSON).
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "../Audio/LSNAudioOptions.h"
#include "../Filters/LSNFilterBase.h"
#include "../Options/LSNInputOptions.h"
#include "../Options/LSNOptions.h"
#include "../Wav/LSNWavFile.h"

#include <filesystem>
#include <string>
#include <vector>

namespace lsn {

	/**
	 * Class CPortableSettings
	 * \brief Settings for the macOS and Linux front ends.
	 *
	 * Description: Settings for the macOS and Linux front ends, stored as JSON (via LSON).
	 */
	class CPortableSettings {
	public :
		// == Members.
		/** The window scale (the client area is DisplayHeight() * scale tall).  Snapped to 1/LSN_PORTABLE_SCALE_STEPS. */
		double											dScale = 3.0;
		/** The folder last used to open a ROM. */
		std::u16string									u16DefaultRomPath;
		/** Recent files, most recent first.  ZIP entries use the "archive.zip{file.nes}" form, as on Windows. */
		std::vector<std::u16string>						vRecentFiles;
		/** The video filter (a software filter; the Windows default). */
		CFilterBase::LSN_FILTERS						fFilter = CFilterBase::LSN_F_AUTO_LSPIRO;
		/** The global audio options. */
		LSN_AUDIO_OPTIONS								aoAudio;
		/** The region. */
		LSN_PPU_METRICS									pmRegion = LSN_PM_UNKNOWN;
		/** The options of the raw-APU recording stream. */
		CWavFile::LSN_STREAM_TO_FILE_OPTIONS			stfRaw;
		/** The options of the output recording stream. */
		CWavFile::LSN_STREAM_TO_FILE_OPTIONS			stfOut;
		/** The folder of the raw-APU recordings. */
		std::wstring									wsRawFolder;
		/** The folder of the output recordings. */
		std::wstring									wsOutFolder;
		/** The history of the start conditions of the raw-APU stream. */
		std::vector<std::wstring>						vRawStart;
		/** The history of the end conditions of the raw-APU stream. */
		std::vector<std::wstring>						vRawEnd;
		/** The history of the start conditions of the output stream. */
		std::vector<std::wstring>						vOutStart;
		/** The history of the end conditions of the output stream. */
		std::vector<std::wstring>						vOutEnd;
		/** The folder last used for the ROM in the Patch window. */
		std::wstring									wsPatchRomFolder;
		/** The folder last used for patches in the Patch window. */
		std::wstring									wsPatchFolder;
		/** The folder last used for patched ROMs in the Patch window. */
		std::wstring									wsPatchOutFolder;
		/** The palettes of each region. */
		LSN_PALETTE_OPTIONS								poPalettes[LSN_PM_CONSOLE_TOTAL];
		/** The global video-filter options. */
		LSN_VIDEO_FILTER_OPTIONS						vfoFilters;
		/** The host display options. */
		LSN_HOST_DISPLAY_OPTIONS						hdoHost;
		/** The video-recording options. */
		LSN_VIDEO_EXPORT_OPTIONS						veoVideoExport;


		// == Functions.
		/**
		 * Loads input options from a binary file.
		 *
		 * \param _pPath The path of the file.
		 * \param _ioOptions Receives the options.
		 * \return Returns true if the file was read.
		 */
		static bool										LoadInput( const std::filesystem::path &_pPath, LSN_INPUT_OPTIONS &_ioOptions );

		/**
		 * Saves input options to a binary file.
		 *
		 * \param _pPath The path of the file.
		 * \param _ioOptions The options to save.
		 * \return Returns true if the file was written.
		 */
		static bool										SaveInput( const std::filesystem::path &_pPath, const LSN_INPUT_OPTIONS &_ioOptions );

		/**
		 * Loads audio options from a JSON file.
		 *
		 * \param _pPath The path of the file.
		 * \param _aoOptions Receives the options.
		 * \return Returns true if the file was read.
		 */
		static bool										LoadAudio( const std::filesystem::path &_pPath, LSN_AUDIO_OPTIONS &_aoOptions );

		/**
		 * Saves audio options to a JSON file.
		 *
		 * \param _pPath The path of the file.
		 * \param _aoOptions The options to save.
		 * \return Returns true if the file was written.
		 */
		static bool										SaveAudio( const std::filesystem::path &_pPath, const LSN_AUDIO_OPTIONS &_aoOptions );

		/**
		 * Gets the path of the video settings file that goes with a settings file.
		 *
		 * \param _pSettings The path of the settings file.
		 * \return Returns the path of the video settings file.
		 */
		static std::filesystem::path					VideoPath( const std::filesystem::path &_pSettings );

		/**
		 * Loads video options (palettes, filters, and optionally the host display) from a JSON file.
		 *
		 * \param _pPath The path of the file.
		 * \param _ppoPalettes Receives the palette options, one per region.
		 * \param _vfoFilters Receives the filter options.
		 * \param _phdoHost Receives the host display options, or nullptr for per-game files, which have none.
		 * \return Returns true if the file was read.
		 */
		static bool										LoadVideo( const std::filesystem::path &_pPath, LSN_PALETTE_OPTIONS * _ppoPalettes, LSN_VIDEO_FILTER_OPTIONS &_vfoFilters, LSN_HOST_DISPLAY_OPTIONS * _phdoHost );

		/**
		 * Saves video options (palettes, filters, and optionally the host display) to a JSON file.
		 *
		 * \param _pPath The path of the file.
		 * \param _ppoPalettes The palette options, one per region.
		 * \param _vfoFilters The filter options.
		 * \param _phdoHost The host display options, or nullptr for per-game files, which have none.
		 * \return Returns true if the file was written.
		 */
		static bool										SaveVideo( const std::filesystem::path &_pPath, const LSN_PALETTE_OPTIONS * _ppoPalettes, const LSN_VIDEO_FILTER_OPTIONS &_vfoFilters, const LSN_HOST_DISPLAY_OPTIONS * _phdoHost );

		/**
		 * Copies the settings that the emulator uses into its options.
		 *
		 * \param _oOptions The options to fill.
		 */
		void											ToOptions( LSN_OPTIONS &_oOptions ) const;

		/**
		 * Copies the settings that the emulator uses from its options.
		 *
		 * \param _oOptions The options from which to copy.
		 */
		void											FromOptions( const LSN_OPTIONS &_oOptions );

		/** The magic number of the input-settings files. */
		static constexpr uint32_t						LSN_INPUT_MAGIC = 0x4E494E42;
		/** The version of the input-settings files. */
		static constexpr uint32_t						LSN_INPUT_VERSION = 1;
		/** The magic number of the video-settings files. */
		static constexpr uint32_t						LSN_VIDEO_MAGIC = 0x4F564E42;

		/**
		 * Loads settings from a JSON file.  Missing values keep their defaults.
		 *
		 * \param _pPath The file to load.
		 * \return Returns true if the file was loaded and parsed.
		 */
		bool											Load( const std::filesystem::path &_pPath );

		/**
		 * Saves settings to a JSON file.
		 *
		 * \param _pPath The file to write.
		 * \return Returns true if the file was written.
		 */
		bool											Save( const std::filesystem::path &_pPath ) const;

		/**
		 * Adds a file to the top of the recent-files list, removing any duplicate.
		 *
		 * \param _u16Path The path to add.
		 */
		void											AddRecent( const std::u16string &_u16Path );

		/**
		 * Snaps a scale to the step size used by the window (1/8, as on Windows).
		 *
		 * \param _dScale The scale to snap.
		 * \return Returns the snapped scale (never below one step).
		 */
		static double									SnapScale( double _dScale );


		// == Members.
		/** Scale steps per 1.0 (LSN_SCALE_RESOLUTION on Windows). */
		static constexpr double							LSN_PORTABLE_SCALE_STEPS = 8.0;
		/** The maximum number of recent files (as on Windows). */
		static constexpr size_t							LSN_PORTABLE_RECENT_LIMIT = 13 * 4;
		/** The settings-file version. */
		static constexpr uint32_t						LSN_PORTABLE_SETTINGS_VERSION = 1;
	};

}	// namespace lsn
