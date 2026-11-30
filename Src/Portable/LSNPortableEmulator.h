/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: A platform-neutral emulator host (no input or GPU).  Loads a ROM, runs it on its own thread, and renders each finished
 *	frame through the software filters (as CBeesNes does) to 32-bit BGRA pixels that a platform front end can blit.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "../Audio/LSNAudioOptions.h"
#include "../Display/LSNDisplayHost.h"
#include "../Filters/LSNBiLinearPostProcess.h"
#include "../Filters/LSNNesPalette.h"
#include "../Filters/LSNNtscBlarggFilter.h"
#include "../Filters/LSNNtscCrtFullFilter.h"
#include "../Filters/LSNNtscLSpiroFilter.h"
#include "../Filters/LSNPalCrtFullFilter.h"
#include "../Filters/LSNPalLSpiroFilter.h"
#include "../Filters/LSNRgb24Filter.h"
#include "../Input/LSNInputPoller.h"
#include "../Options/LSNOptions.h"
#include "../System/LSNSystemBase.h"

#include <atomic>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace lsn {

	/**
	 * Class CPortableEmulator
	 * \brief A minimal, platform-neutral emulator host.
	 *
	 * Description: A platform-neutral emulator host (no input or GPU).  Loads a ROM, runs it on its own thread, and renders each finished
	 *	frame through the software filters (as CBeesNes does) to 32-bit BGRA pixels that a platform front end can blit.
	 */
	class CPortableEmulator : public CDisplayHost {
	public :
		CPortableEmulator();
		virtual ~CPortableEmulator();


		// == Functions.
		/**
		 * Loads a ROM file (.nes, or a .nes inside a .zip) and prepares the matching system.  Stops any running ROM first.
		 *
		 * \param _pRomPath The ROM or ZIP file to load.
		 * \param _u16ZipEntry For a ZIP file, the entry to load (see GatherZipRoms()).  If empty, the ZIP must hold exactly 1 ROM.
		 * \param _pResFolder The folder containing the Palettes/ folder.  The built-in palette is used if it cannot be found.
		 * \param _pSaveFolder The folder in which to store battery saves.
		 * \param _sError Receives a description of any error.
		 * \return Returns true if the ROM was loaded.
		 */
		bool											LoadRomFile( const std::filesystem::path &_pRomPath, const std::u16string &_u16ZipEntry, const std::filesystem::path &_pResFolder, const std::filesystem::path &_pSaveFolder, std::string &_sError );

		/**
		 * Gets the path of the loaded ROM as stored in the recent-files list ("archive.zip{file.nes}" for ZIP entries, as on Windows).
		 *
		 * \return Returns the path of the loaded ROM.
		 */
		inline const std::u16string &					RomPath() const { return m_u16RomPath; }

		/**
		 * Determines whether a file is a ZIP file (by extension).
		 *
		 * \param _pPath The file path.
		 * \return Returns true if the file has a .zip extension.
		 */
		static bool										IsZip( const std::filesystem::path &_pPath );

		/**
		 * Gets the ROMs (.nes files) inside a ZIP file.
		 *
		 * \param _pZip The ZIP file.
		 * \param _vRoms Receives the entry names.
		 * \return Returns true if the ZIP file was read.
		 */
		static bool										GatherZipRoms( const std::filesystem::path &_pZip, std::vector<std::u16string> &_vRoms );

		/**
		 * Splits a recent-files path ("archive.zip{file.nes}" or a plain path) into the file path and ZIP entry.
		 *
		 * \param _u16Path The path to split.
		 * \param _pFile Receives the file path.
		 * \param _u16Entry Receives the ZIP entry, or an empty string.
		 */
		static void										SplitRomPath( const std::u16string &_u16Path, std::filesystem::path &_pFile, std::u16string &_u16Entry );

		/**
		 * Sets the audio options.  They are applied immediately if no ROM is running, otherwise on the next load.
		 *
		 * \param _aoOptions The audio options.
		 */
		void											SetAudioOptions( const LSN_AUDIO_OPTIONS &_aoOptions );

		/**
		 * Sets whether the application is in the background (the background volume is then used).  Thread-safe.
		 *
		 * \param _bInBg True if the application is in the background.
		 */
		void											SetInBackground( bool _bInBg ) { m_abInBackground = _bInBg; }

		/**
		 * Gets the number of times the gap between Tick() calls was long enough for the system to skip the time (0.25 seconds).
		 *	Diagnostic: a rising count means the emulation thread is being starved.
		 *
		 * \return Returns the number of long gaps since Start().
		 */
		inline uint64_t									LongGaps() const { return m_aui64LongGaps; }

		/**
		 * Gets the longest gap between Tick() calls since Start(), in microseconds.  Diagnostic.
		 *
		 * \return Returns the longest gap in microseconds.
		 */
		inline uint64_t									MaxGapMicros() const { return m_aui64MaxGapUs; }

		/**
		 * Starts the audio device (call once at start-up).
		 *
		 * \return Returns true if audio was started.
		 */
		static bool										InitializeAudio();

		/**
		 * Stops the audio device (call once before exiting).
		 */
		static void										ShutdownAudio();

		/**
		 * Loads the ROM database (Database/nes20db.zip), converting it once to a fast .lsdb file in a writable folder.
		 *
		 * \param _pResFolder The folder containing the Database/ folder.
		 * \param _pDataFolder A writable folder for the converted database.
		 * \return Returns the number of database entries loaded.
		 */
		static size_t									LoadDatabase( const std::filesystem::path &_pResFolder, const std::filesystem::path &_pDataFolder );

		/**
		 * Starts running the loaded ROM on the emulation thread.
		 */
		void											Start();

		/**
		 * Stops the emulation thread.
		 */
		void											Stop();

		/**
		 * Filters the most recent frame (if it is newer than the given frame number or the size changed) and scales it to the given size
		 *	(as CBeesNes::Render()).  Call on the UI thread.
		 *
		 * \param _ui32FinalW The width at which the frame will be shown, in pixels.
		 * \param _ui32FinalH The height at which the frame will be shown, in pixels.
		 * \param _vDst Receives _ui32W * _ui32H BGRA pixels (0xAARRGGBB in native endianness), top row first.
		 * \param _ui32W Receives the width of the result.
		 * \param _ui32H Receives the height of the result.
		 * \param _ui64Frame On input, the last frame the caller received.  On output, the frame number rendered.
		 * \return Returns true if _vDst was updated.
		 */
		bool											Render( uint32_t _ui32FinalW, uint32_t _ui32FinalH, std::vector<uint32_t> &_vDst, uint32_t &_ui32W, uint32_t &_ui32H, uint64_t &_ui64Frame );

		/**
		 * Sets the video filter (one of the software filters, LSN_F_INDEXED through LSN_F_DENDY_CRT_FULL).  It takes effect at the next
		 *	frame.  Thread-safe.
		 *
		 * \param _fFilter The filter to use.
		 */
		void											SetFilter( CFilterBase::LSN_FILTERS _fFilter );

		/**
		 * Gets the selected video filter.
		 *
		 * \return Returns the selected video filter.
		 */
		inline CFilterBase::LSN_FILTERS					Filter() const { return m_oOptions.fFilter; }

		/**
		 * Determines whether a filter is one of the software filters this host supports.
		 *
		 * \param _fFilter The filter to check.
		 * \return Returns true if the filter is a software filter.
		 */
		static inline bool								IsSoftwareFilter( CFilterBase::LSN_FILTERS _fFilter ) { return size_t( _fFilter ) < LSN_SOFTWARE_FILTERS; }

		/**
		 * Gets the width of the output frame in pixels.
		 *
		 * \return Returns the width of the output frame.
		 */
		inline uint32_t									Width() const { return m_ui32Width; }

		/**
		 * Gets the height of the output frame in pixels.
		 *
		 * \return Returns the height of the output frame.
		 */
		inline uint32_t									Height() const { return m_ui32Height; }

		/**
		 * Gets the display aspect ratio of the output frame.
		 *
		 * \return Returns the width-to-height ratio at which to display the frame.
		 */
		inline double									Ratio() const { return m_dRatio; }

		/**
		 * Gets the loaded ROM's file name.
		 *
		 * \return Returns the loaded ROM's file name, or an empty string.
		 */
		inline const std::u16string &					RomName() const { return m_u16RomName; }

		/**
		 * Informs the host that a frame has been rendered.  Swaps the render targets and switches to the next filter (as
		 *	CBeesNes::Swap()).  Called on the emulation thread.
		 */
		virtual void									Swap() override;


		// == Members.
		/** The number of software filters (LSN_F_INDEXED through LSN_F_DENDY_CRT_FULL). */
		static constexpr size_t							LSN_SOFTWARE_FILTERS = size_t( CFilterBase::LSN_F_DENDY_CRT_FULL ) + 1;


	protected :
		// == Members.
		/** The running system. */
		std::unique_ptr<CSystemBase>					m_psbSystem;
		/** The input poller (reports no buttons pressed). */
		CInputPoller									m_ipPoller;
		/** The options (the filter settings and palettes; defaults, as on Windows). */
		LSN_OPTIONS										m_oOptions;
		/** The palette filter. */
		CRgb24Filter									m_r24fRgb24Filter;
		/** L. Spiro's NTSC filter. */
		CNtscLSpiroFilter								m_nbfLSpiroNtscFilter;
		/** L. Spiro's PAL filter. */
		CPalLSpiroFilter								m_nbfLSpiroPalFilter;
		/** L. Spiro's Dendy filter. */
		CPalLSpiroFilter								m_nbfLSpiroDendyFilter;
		/** L. Spiro's PAL-M filter. */
		CPalLSpiroFilter								m_nbfLSpiroPalMFilter;
		/** L. Spiro's PAL-N filter. */
		CPalLSpiroFilter								m_nbfLSpiroPalNFilter;
		/** Blargg's NTSC filter. */
		CNtscBlarggFilter								m_nbfBlarggNtscFilter;
		/** EMMIR (LMP88959)'s NTSC-CRT filter. */
		CNtscCrtFullFilter								m_ncfEmmirNtscFullFilter;
		/** EMMIR (LMP88959)'s PAL-CRT filter. */
		CPalCrtFullFilter								m_ncfEmmirPalFullFilter;
		/** EMMIR (LMP88959)'s PAL-CRT filter (Dendy preset). */
		CPalCrtFullFilter								m_ncfEmmirDendyFullFilter;
		/** The bi-linear post-process (scales to the final size). */
		CBiLinearPostProcess							m_blppBiLinearPost;
		/** The filters by filter and region. */
		CFilterBase *									m_pfbFilterTable[LSN_SOFTWARE_FILTERS][LSN_PM_CONSOLE_TOTAL];
		/** The filter the PPU is rendering into. */
		CFilterBase *									m_pfbCurFilter = nullptr;
		/** The filter to use from the next frame. */
		CFilterBase *									m_pfbNextFilter = nullptr;
		/** The filter that rendered the last finished frame. */
		CFilterBase *									m_pfbPrevFilter = nullptr;
		/** The last finished frame (the input of m_pfbPrevFilter). */
		uint8_t *										m_pui8LastTarget = nullptr;
		/** The last filtered (not yet scaled) result. */
		uint8_t *										m_pui8Filtered = nullptr;
		/** The width of the last finished frame. */
		uint32_t										m_ui32TargetW = 0;
		/** The height of the last finished frame. */
		uint32_t										m_ui32TargetH = 0;
		/** The stride of the last finished frame. */
		uint32_t										m_ui32TargetStride = 0;
		/** The bit depth of the last finished frame. */
		uint16_t										m_ui16TargetBits = 0;
		/** The width of m_pui8Filtered. */
		uint32_t										m_ui32FilteredW = 0;
		/** The height of m_pui8Filtered. */
		uint32_t										m_ui32FilteredH = 0;
		/** The stride of m_pui8Filtered. */
		uint32_t										m_ui32FilteredStride = 0;
		/** The bit depth of m_pui8Filtered. */
		uint16_t										m_ui16FilteredBits = 0;
		/** The PPU frame of the last finished frame. */
		uint64_t										m_ui64TargetPpuFrame = 0;
		/** The render-start cycle of the last finished frame. */
		uint64_t										m_ui64TargetStartCycle = 0;
		/** Set if the last finished frame is stored bottom-up. */
		bool											m_bMirrored = false;
		/** Set when the last finished frame has not been filtered yet. */
		bool											m_bDirty = false;
		/** The size the filters were initialized for. */
		uint32_t										m_ui32FiltersW = 0;
		/** The size the filters were initialized for. */
		uint32_t										m_ui32FiltersH = 0;
		/** The loaded palette. */
		CNesPalette										m_npPalette;
		/** Guards the filters, the render targets, and m_ui64Frame (as the render critical section on Windows). */
		std::mutex										m_mRender;
		/** The number of frames finished so far. */
		uint64_t										m_ui64Frame;
		/** The emulation thread. */
		std::thread										m_tThread;
		/** Tells the emulation thread to stop. */
		std::atomic<bool>								m_abStop;
		/** The output width. */
		uint32_t										m_ui32Width;
		/** The output height. */
		uint32_t										m_ui32Height;
		/** The display aspect ratio. */
		double											m_dRatio;
		/** The loaded ROM's file name. */
		std::u16string									m_u16RomName;
		/** The loaded ROM's path ("archive.zip{file.nes}" for ZIP entries). */
		std::u16string									m_u16RomPath;
		/** The audio options. */
		LSN_AUDIO_OPTIONS								m_aoAudio;
		/** Set when the application is in the background. */
		std::atomic<bool>								m_abInBackground;
		/** The number of gaps between Tick() calls of at least 0.25 seconds (diagnostic). */
		std::atomic<uint64_t>							m_aui64LongGaps;
		/** The longest gap between Tick() calls, in microseconds (diagnostic). */
		std::atomic<uint64_t>							m_aui64MaxGapUs;


		// == Functions.
		/**
		 * The emulation thread.
		 */
		void											EmuThread();

		/**
		 * Loads the palette for a region (2C02G_wiki.fpal or 2C07_wiki.fpal, as on Windows) and bakes it into the system's palette (as
		 *	CBeesNes::ApplyPaletteOptions()), falling back to the built-in palette.
		 *
		 * \param _pmRegion The region.
		 * \param _pResFolder The folder containing the Palettes/ folder.
		 */
		void											LoadPalette( LSN_PPU_METRICS _pmRegion, const std::filesystem::path &_pResFolder );

		/**
		 * Applies the filter options to every filter (as CBeesNes::ApplyFilterOptions()).
		 *
		 * \param _pmActive The active region.
		 */
		void											ApplyFilterOptions( LSN_PPU_METRICS _pmActive );

		/**
		 * Applies L. Spiro settings to an L. Spiro NTSC filter (as CBeesNes::ApplyLSpiroOptions()).
		 *
		 * \param _lsnfbFilter The filter to which to apply the settings.
		 * \param _lsoOptions The settings to apply.
		 */
		static void										ApplyLSpiroOptions( CLSpiroNtscFilterBase &_lsnfbFilter, const LSN_LSPIRO_OPTIONS &_lsoOptions );

		/**
		 * Applies L. Spiro settings to an L. Spiro PAL filter (as CBeesNes::ApplyLSpiroOptions()).
		 *
		 * \param _lspfbFilter The filter to which to apply the settings.
		 * \param _lsoOptions The settings to apply.
		 */
		static void										ApplyLSpiroOptions( CLSpiroPalFilterBase &_lspfbFilter, const LSN_LSPIRO_OPTIONS &_lsoOptions );

		/**
		 * Fills the signal-noise buffers according to the selected filter (as CBeesNes::UpdateNoise()).  Call with m_mRender locked.
		 */
		void											UpdateNoise();

		/**
		 * Gets the region of the loaded system.
		 *
		 * \return Returns the region of the loaded system, or LSN_PM_NTSC_M.
		 */
		LSN_PPU_METRICS									Region() const;

		/**
		 * Creates the system for the given region.
		 *
		 * \param _pmRegion The region.
		 * \return Returns the new system, or nullptr on failure.
		 */
		static std::unique_ptr<CSystemBase>				CreateSystem( LSN_PPU_METRICS _pmRegion );
	};

}	// namespace lsn
