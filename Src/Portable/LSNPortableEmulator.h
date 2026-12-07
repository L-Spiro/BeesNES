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
#include "../Cheats/LSNCheatManager.h"
#include "../Display/LSNDisplayHost.h"
#include "../Filters/LSNNesPalette.h"
#include "../Filters/LSNNtscBlarggFilter.h"
#include "../Filters/LSNNtscCrtFullFilter.h"
#include "../Filters/LSNNtscLSpiroFilter.h"
#include "../Filters/LSNPalCrtFullFilter.h"
#include "../Filters/LSNPalLSpiroFilter.h"
#include "../Filters/LSNRgb24Filter.h"
#ifdef LSN_VULKAN1
#include "../Filters/LSNVulkanNtscBlarggFilter.h"
#include "../Filters/LSNVulkanNtscCrtFullFilter.h"
#include "../Filters/LSNVulkanNtscLSpiroFilter.h"
#include "../Filters/LSNVulkanPalCrtFullFilter.h"
#include "../Filters/LSNVulkanPaletteFilter.h"
#include "../Filters/LSNVulkanPalLSpiroFilter.h"
#endif
#include "../Input/LSNInputPoller.h"
#include "../Input/LSNTurboPattern.h"
#include "../Utilities/LSNCpuTemperatureReader.h"
#include "../Video/LSNVideoExporter.h"
#include "../Peripherals/LSNPeripheralBase.h"
#include "../Options/LSNOptions.h"
#include "../System/LSNSystemBase.h"

#include <atomic>
#include <condition_variable>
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
		 * Sets the global audio options.  They are applied at once if the emulation thread is not running, otherwise by the thread before
		 *	its next frame.
		 *
		 * \param _aoGlobal The global audio options.
		 */
		void											SetAudioOptions( const LSN_AUDIO_OPTIONS &_aoGlobal );

		/**
		 * Sets the global and per-game audio options and the stream-to-file options and histories.  They are applied at once if the
		 *	emulation thread is not running, otherwise by the thread before its next frame.
		 *
		 * \param _oAudio The options from which to copy the audio settings.
		 */
		void											SetAudioOptions( const LSN_OPTIONS &_oAudio );

		/**
		 * Saves the per-game audio options of the loaded ROM.
		 *
		 * \return Returns true if a ROM is loaded and its audio options were saved.
		 */
		bool											SavePerGameAudio();

		/**
		 * Gets the APU clock rate of the loaded system.
		 *
		 * \return Returns the APU clock rate, in Hz.
		 */
		double											ApuHz();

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
		 * Gets the render thread's timing (filtering and scaling) since Start().  Diagnostic.
		 *
		 * \param _ui64Micros Receives the total time spent, in microseconds.
		 * \param _ui64Frames Receives the number of frames rendered.
		 */
		inline void										RenderStats( uint64_t &_ui64Micros, uint64_t &_ui64Frames ) const {
			_ui64Micros = m_aui64RenderUs;
			_ui64Frames = m_aui64RenderFrames;
		}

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
		 * Gets the most recent frame, filtered and scaled on the render thread, and sets the size at which later frames are scaled.  Call
		 *	on the UI thread.
		 *
		 * \param _ui32FinalW The width at which the frame will be shown, in pixels.
		 * \param _ui32FinalH The height at which the frame will be shown, in pixels.
		 * \param _vDst Receives _ui32W * _ui32H BGRA pixels (0xAARRGGBB in native endianness), top row first.  Its buffer is exchanged
		 *	with the emulator's.
		 * \param _ui32W Receives the width of the result.
		 * \param _ui32H Receives the height of the result.
		 * \param _ui64Frame Receives the frame number of the result.
		 * \return Returns true if _vDst was updated.
		 */
		bool											Render( uint32_t _ui32FinalW, uint32_t _ui32FinalH, std::vector<uint32_t> &_vDst, uint32_t &_ui32W, uint32_t &_ui32H, uint64_t &_ui64Frame );

		/**
		 * Sets the video filter (one of the software filters, LSN_F_INDEXED through LSN_F_DENDY_CRT_FULL).  It takes effect at the next
		 *	frame, or right away while the game is paused (see ShowFilterChange()).  Thread-safe.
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
		 * Determines whether a filter is one of the Vulkan (GPU) filters.
		 *
		 * \param _fFilter The filter to check.
		 * \return Returns true if the filter renders with Vulkan.
		 */
		static bool										IsVulkanFilter( CFilterBase::LSN_FILTERS _fFilter );

		/**
		 * Gets the software filter that produces the same image as a Vulkan filter (used when Vulkan is not available).
		 *
		 * \param _fFilter The filter.
		 * \return Returns the software equivalent of a Vulkan filter, or _fFilter itself if it is not a Vulkan filter.
		 */
		static CFilterBase::LSN_FILTERS					SoftwareEquivalent( CFilterBase::LSN_FILTERS _fFilter );

		/**
		 * Determines whether the Vulkan filters can be used:  a render target has been set and Vulkan is supported.
		 *
		 * \return Returns true if the Vulkan filters can be used.
		 */
		static bool										VulkanAvailable();

		/**
		 * Sets the target (the CAMetalLayer on macOS) into which the Vulkan filters render.  Pass nullptr to clear it once no Vulkan filter
		 *	uses it.
		 *
		 * \param _pvLayer The target, or nullptr.
		 * \param _ui32W The width of the target, in pixels.
		 * \param _ui32H The height of the target, in pixels.
		 * \return Returns true if the target was set.
		 */
		static bool										SetVulkanTarget( void * _pvLayer, uint32_t _ui32W, uint32_t _ui32H );

		/**
		 * Sets the size of the GPU render target and the rectangle within it in which the image is drawn.  The render thread applies a
		 *	change before its next frame.
		 *
		 * \param _ui32TargetW The width of the render target, in pixels.
		 * \param _ui32TargetH The height of the render target, in pixels.
		 * \param _i32Left The left of the image rectangle, in pixels.
		 * \param _i32Top The top of the image rectangle, in pixels.
		 * \param _ui32W The width of the image rectangle, in pixels.
		 * \param _ui32H The height of the image rectangle, in pixels.
		 */
		void											SetGpuViewport( uint32_t _ui32TargetW, uint32_t _ui32TargetH, int32_t _i32Left, int32_t _i32Top, uint32_t _ui32W, uint32_t _ui32H );

		/**
		 * Determines whether the current filter renders with the GPU.
		 *
		 * \return Returns true if the current filter is a GPU filter.
		 */
		bool											UsingGpuFilter() const;

		/**
		 * Determines whether a ROM is loaded.
		 *
		 * \return Returns true if a ROM is loaded.
		 */
		inline bool										IsRomLoaded() const { return m_psbSystem && m_psbSystem->IsRomLoaded(); }

		/**
		 * Determines whether the emulation thread is running.
		 *
		 * \return Returns true if the emulation thread is running.
		 */
		inline bool										IsRunning() const { return m_tThread.joinable(); }

		/**
		 * Gets the number of the last frame finished by the emulator.
		 *
		 * \return Returns the frame number.
		 */
		uint64_t										FrameCount();

		/**
		 * Pauses or unpauses emulation.  This works whether or not a ROM is loaded, and the state is remembered, so a ROM loaded while paused
		 *	starts paused (as on Windows).
		 */
		void											TogglePause();

		/**
		 * Determines whether emulation is paused.
		 *
		 * \return Returns true if emulation is paused, whether or not a ROM is loaded.
		 */
		bool											IsPaused() const;

		/**
		 * Resets the loaded ROM (the console's Reset button).
		 */
		void											Reset();

		/**
		 * Turns the console off and on again (a hard reset), keeping the loaded ROM.
		 */
		void											PowerCycle();

		/**
		 * Stops emulation and closes the loaded ROM, saving its battery-backed RAM.
		 */
		void											PowerOff();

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
		 * Gets the display aspect ratio of the output frame:  the pixel aspect ratio of the host-display settings in the current region
		 *	(CVideoOptionsFields::FrameAspect()) times the width of the frame divided by its height.
		 *
		 * \return Returns the width-to-height ratio at which to display the frame.
		 */
		double											Ratio() const;

		/**
		 * Gets the loaded ROM's file name.
		 *
		 * \return Returns the loaded ROM's file name, or an empty string.
		 */
		inline const std::u16string &					RomName() const { return m_u16RomName; }

		/**
		 * Gets the note the window title adds after the name of the loaded ROM when its mapper is only partly supported or not supported
		 *	(as on Windows).
		 *
		 * \return Returns the localized "Partial Support" or "Bad Support", or nullptr if the mapper is supported or no ROM is loaded.
		 */
		const char *									SupportNote() const;

		/**
		 * Gets the options.
		 *
		 * \return Returns a reference to the options.
		 */
		inline LSN_OPTIONS &							Options() { return m_oOptions; }

		/**
		 * Gets the turbo patterns.
		 *
		 * \return Returns a reference to the turbo patterns.
		 */
		inline CTurboPatterns &							TurboPatterns() { return m_tpTurboPatterns; }

		/**
		 * Gets the cheat manager.
		 *
		 * \return Returns a reference to the cheat manager.
		 */
		inline CCheatManager &							CheatManager() { return m_cmCheats; }

		/**
		 * Loads the built-in cheats and the custom cheats.
		 *
		 * \param _pCheatsZip The path of Cheats.zip (the built-in cheats).
		 * \param _pWritableFolder The folder that holds the custom cheats and the cache of the built-in cheats.
		 */
		void											InitializeCheats( const std::filesystem::path &_pCheatsZip, const std::filesystem::path &_pWritableFolder );

		/**
		 * Passes a key press to the cheat hotkeys.  Call from the UI thread for every key press.
		 *
		 * \param _ui32NativeKey The native key code.
		 * \param _ui8Modifiers The CCheatManager::LSN_KEY_MODIFIERS held with the key.
		 */
		void											CheatKeyPressed( uint32_t _ui32NativeKey, uint8_t _ui8Modifiers );

		/**
		 * Sets the folders in which turbo patterns and per-game settings are stored.
		 *
		 * \param _pTurboFolder The folder holding the turbo patterns.
		 * \param _pGameSettingsFolder The folder holding the per-game input, audio, and video settings.
		 */
		void											SetInputFolders( const std::filesystem::path &_pTurboFolder, const std::filesystem::path &_pGameSettingsFolder );

		/**
		 * Sets the USB controllers that are connected and re-applies the input configuration to them.
		 *
		 * \param _vControllers The connected controllers.
		 */
		void											UpdatePeripherals( const std::vector<CUsbControllerBase *> &_vControllers );

		/**
		 * Sets the global and per-game input options and applies them to the peripherals.
		 *
		 * \param _ioGlobal The global input options.
		 * \param _ioThisGame The input options of the loaded ROM.
		 */
		void											SetInputOptions( const LSN_INPUT_OPTIONS &_ioGlobal, const LSN_INPUT_OPTIONS &_ioThisGame );

		/**
		 * Saves the per-game input options of the loaded ROM.
		 *
		 * \return Returns true if a ROM is loaded and its input options were saved.
		 */
		bool											SavePerGameInput();

		/**
		 * Determines whether the loaded ROM has a file for per-game input options.
		 *
		 * \return Returns true if per-game input options can be saved.
		 */
		inline bool										HasPerGameInput() const { return !m_pPerGameInput.empty(); }

		/**
		 * Sets the folder holding the bundled resources (palettes and so on).
		 *
		 * \param _pResFolder The resource folder.
		 */
		void											SetResourceFolder( const std::filesystem::path &_pResFolder );

		/**
		 * Gets the filter options in effect for a region:  the per-game options, or the global ones if the per-game options use the global
		 *	ones.
		 *
		 * \param _pmRegion The region.
		 * \return Returns the filter options of the region.
		 */
		const LSN_FILTER_REGION_OPTIONS &				FilterOptions( LSN_PPU_METRICS _pmRegion ) const;

		/**
		 * Gets the palette options in effect for a region:  the per-game options, or the global ones if the per-game options use the global
		 *	ones.
		 *
		 * \param _pmRegion The region.
		 * \return Returns the palette options of the region.
		 */
		const LSN_PALETTE_OPTIONS &						PaletteOptions( LSN_PPU_METRICS _pmRegion ) const;

		/**
		 * Applies the video options (palette, filter settings, and host display) and redraws the current frame.
		 */
		void											ApplyVideoOptions();

		/**
		 * Saves the per-game video options of the loaded ROM.
		 *
		 * \return Returns true if a ROM is loaded and its video options were saved.
		 */
		bool											SavePerGameVideo();

		/**
		 * Determines whether the loaded ROM has a file for per-game video options.
		 *
		 * \return Returns true if per-game video options can be saved.
		 */
		inline bool										HasPerGameVideo() const { return !m_pPerGameVideo.empty(); }

		/**
		 * Gets the region of the loaded system.
		 *
		 * \return Returns the region of the loaded system.
		 */
		inline LSN_PPU_METRICS							ActiveRegion() const { return Region(); }

		/**
		 * Loads the palette selected in palette options:  the selected file, then a file with the same name in the resource folder, then
		 *	the default palette of the region.
		 *
		 * \param _npPalette The palette into which to load the file.
		 * \param _poOptions The palette options.
		 * \param _pmRegion The region, which selects the default palette.
		 * \return Returns true if a palette was loaded.
		 */
		bool											LoadPaletteFile( CNesPalette &_npPalette, const LSN_PALETTE_OPTIONS &_poOptions, LSN_PPU_METRICS _pmRegion ) const;

		/**
		 * Converts a palette to 512 colors for the host display:  each entry is decoded with the CRT gamma, converted from the color space
		 *	of the palette to that of the display, and optionally encoded with the gamma curve of the display.
		 *
		 * \param _npPalette The palette.
		 * \param _gCrtGamma The CRT gamma curve with which to decode the palette.
		 * \param _gfoPalette The palette filter options (color space and CRT parameters).
		 * \param _dsDisplay The host display settings.
		 * \param _bEncode If true, the colors are encoded with the gamma curve of the display, otherwise they are left linear.
		 * \return Returns the 512 converted colors, or an empty palette on failure.
		 */
		static CNesPalette::PaletteF64					BakePalette( CNesPalette &_npPalette, CNesPalette::LSN_GAMMA _gCrtGamma, const LSN_GPU_FILTER_OPTIONS &_gfoPalette,
			const CColorSpace::LSN_DISPLAY_SETTINGS &_dsDisplay, bool _bEncode );

		/**
		 * Informs the host that a frame has been rendered.  Swaps the render targets and switches to the next filter (as
		 *	CBeesNes::Swap()).  Called on the emulation thread.
		 */
		virtual void									Swap() override;

		/**
		 * Gets the default folder for movies:  ~/Movies/BeesNES on macOS and ~/Videos/BeesNES elsewhere.
		 *
		 * \return Returns the default movie folder, including the trailing separator.
		 */
		static std::wstring								DefaultMoviesFolder();

		/**
		 * Gets the frame rate of the current console.
		 *
		 * \return Returns the frame rate of the current console as a fraction.
		 */
		CVideoExporter::LSN_RATE						ConsoleFrameRate() const;

		/**
		 * Starts recording a movie with the video-recording options (Options().veoVideoExport).  The emulation is stopped meanwhile so that
		 *	it is not in the middle of a frame.  Call on the UI thread.
		 *
		 * \param _sError Receives a UTF-8 error message on failure.
		 * \return Returns true if recording started.
		 */
		bool											StartVideoRecording( std::string &_sError );

		/**
		 * Stops recording a movie (or cancels a recording that is waiting for its start condition) and waits for FFmpeg to finish the
		 *	file.  The emulation is stopped meanwhile.  Call on the UI thread.
		 *
		 * \param _sError Receives a UTF-8 error message on failure (including an earlier failure that ended the recording).
		 * \return Returns true if every movie file was finished without error.
		 */
		bool											StopVideoRecording( std::string &_sError );

		/**
		 * Determines whether a movie is being recorded (including one waiting for its start condition).
		 *
		 * \return Returns true between StartVideoRecording() and StopVideoRecording().
		 */
		inline bool										IsRecordingVideo() const { return m_veExporter.IsActive(); }

		/**
		 * Determines whether a recording is waiting for its start condition.
		 *
		 * \return Returns true if recording has started but no frame has been recorded yet because of the start condition.
		 */
		inline bool										IsVideoRecordingPending() const {
			return m_veExporter.IsActive() && m_scExportStart != LSN_VIDEO_EXPORT_OPTIONS::LSN_VSC_NONE && !m_abExportVideoStarted;
		}

		/**
		 * Determines whether the recording has failed or met its end condition, in which case the UI thread must call
		 *	StopVideoRecording() (and report any error).
		 *
		 * \return Returns true if the recording must be stopped.
		 */
		inline bool										VideoRecordingNeedsStop() const { return m_veExporter.IsActive() && m_abExportNeedsStop; }


		// == Members.
		/** The number of software filters (LSN_F_INDEXED through LSN_F_DENDY_CRT_FULL). */
		static constexpr size_t							LSN_SOFTWARE_FILTERS = size_t( CFilterBase::LSN_F_DENDY_CRT_FULL ) + 1;


	protected :
		// == Members.
		/** The running system. */
		std::unique_ptr<CSystemBase>					m_psbSystem;
		/**
		 * Class CPoller
		 * \brief Passes the controller-port accesses of the emulated system to the emulator.
		 *
		 * Description: Passes the controller-port accesses of the emulated system to the emulator.
		 */
		class CPoller : public CInputPoller {
		public :
			/**
			 * Polls the controllers and latches their buttons (a write to $4016).
			 *
			 * \param _ui8Value The value written to $4016.
			 */
			virtual void								PollPort( uint8_t _ui8Value ) override { m_ppeEmu->PollPort( _ui8Value ); }

			/**
			 * Reads a controller port.
			 *
			 * \param _ui16Address The address being read ($4016 or $4017).
			 * \return Returns the value read from the port.
			 */
			virtual uint8_t								Read( uint16_t _ui16Address ) override { return m_ppeEmu->ReadPort( _ui16Address ); }


			/** The emulator. */
			CPortableEmulator *							m_ppeEmu = nullptr;
		};


		/** The input poller given to the system. */
		CPoller											m_pPoller;
		/** Reads the CPU temperature (for the status line). */
		CCpuTemperatureReader							m_trTemperatureReader;
		/** Guards the peripherals and controllers. */
		std::mutex										m_mInput;
		/** The peripherals (controllers) plugged into the system. */
		std::vector<std::unique_ptr<IPeripheralBase>>	m_vPeripherals;
		/** The connected USB controllers. */
		std::vector<CUsbControllerBase *>				m_vControllers;
		/** The turbo patterns. */
		CTurboPatterns									m_tpTurboPatterns;
		/** The cheat manager. */
		CCheatManager									m_cmCheats;
		/** The folder of the per-game settings. */
		std::filesystem::path							m_pGameSettingsFolder;
		/** The path of the per-game input settings of the loaded ROM, or empty. */
		std::filesystem::path							m_pPerGameInput;
		/** The path of the per-game video settings of the loaded ROM, or empty. */
		std::filesystem::path							m_pPerGameVideo;
		/** The folder of the read-only resources. */
		std::filesystem::path							m_pResFolder;
		/** The region of the loaded system. */
		LSN_PPU_METRICS									m_pmSystem = LSN_PM_NTSC_M;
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
#ifdef LSN_VULKAN1
		/** The Vulkan palette filter. */
		CVulkanPaletteFilter							m_vpfVulkanPalette;
		/** The Vulkan NTSC (Blargg) filter. */
		CVulkanNtscBlarggFilter							m_vnbfVulkanBlarggNtscFilter;
		/** The Vulkan NTSC-J (Blargg) filter. */
		CVulkanNtscBlarggFilter							m_vnbfVulkanBlarggNtscJFilter;
		/** The Vulkan NTSC-CRT (EMMIR) filter. */
		CVulkanNtscCrtFullFilter						m_vncfVulkanEmmirNtscFullFilter;
		/** The Vulkan NTSC-J CRT (EMMIR) filter. */
		CVulkanNtscCrtFullFilter						m_vncfVulkanEmmirNtscJFullFilter;
		/** The Vulkan PAL-CRT (EMMIR) filter. */
		CVulkanPalCrtFullFilter							m_vncfVulkanEmmirPalFullFilter;
		/** The Vulkan PAL-CRT (EMMIR) filter (Dendy preset). */
		CVulkanPalCrtFullFilter							m_vncfVulkanEmmirDendyFullFilter;
		/** The Vulkan NTSC (L. Spiro) filter. */
		CVulkanNtscLSpiroFilter							m_vnlsfVulkanLSpiroNtsc;
		/** The Vulkan NTSC-J (L. Spiro) filter. */
		CVulkanNtscLSpiroFilter							m_vnlsfVulkanLSpiroNtscJ;
		/** The Vulkan PAL (L. Spiro) filter. */
		CVulkanPalLSpiroFilter							m_vplsfVulkanLSpiroPal;
		/** The Vulkan Dendy (L. Spiro) filter. */
		CVulkanPalLSpiroFilter							m_vplsfVulkanLSpiroDendy;
		/** The Vulkan PAL-M (L. Spiro) filter. */
		CVulkanPalLSpiroFilter							m_vplsfVulkanLSpiroPalM;
		/** The Vulkan PAL-N (L. Spiro) filter. */
		CVulkanPalLSpiroFilter							m_vplsfVulkanLSpiroPalN;
		/** The requested width of the GPU render target. */
		uint32_t										m_ui32GpuTargetW = 0;
		/** The requested height of the GPU render target. */
		uint32_t										m_ui32GpuTargetH = 0;
		/** The requested left of the GPU image in the render target. */
		int32_t											m_i32GpuLeft = 0;
		/** The requested top of the GPU image in the render target. */
		int32_t											m_i32GpuTop = 0;
		/** The requested width of the GPU image. */
		uint32_t										m_ui32GpuW = 0;
		/** The requested height of the GPU image. */
		uint32_t										m_ui32GpuH = 0;
		/** Set when the GPU target or image area changed and the render thread must apply it. */
		bool											m_bGpuResized = false;
		/** The width of the render target last applied to the GPU filters. */
		uint32_t										m_ui32GpuAppliedW = 0;
		/** The height of the render target last applied to the GPU filters. */
		uint32_t										m_ui32GpuAppliedH = 0;
		/** The left of the GPU image used by the render thread. */
		int32_t											m_i32GpuDrawLeft = 0;
		/** The top of the GPU image used by the render thread. */
		int32_t											m_i32GpuDrawTop = 0;
		/** The width of the GPU image used by the render thread. */
		uint32_t										m_ui32GpuDrawW = 0;
		/** The height of the GPU image used by the render thread. */
		uint32_t										m_ui32GpuDrawH = 0;
		/** The last GPU filter that rendered a frame (to redraw it after a resize). */
		CFilterBase *									m_pfbGpuLast = nullptr;
		/** The source pixels of the last GPU frame. */
		uint8_t *										m_pui8GpuLastSrc = nullptr;
		/** The width of the last GPU frame. */
		uint32_t										m_ui32GpuLastW = 0;
		/** The height of the last GPU frame. */
		uint32_t										m_ui32GpuLastH = 0;
		/** The stride of the last GPU frame. */
		uint32_t										m_ui32GpuLastStride = 0;
		/** The bits per pixel of the last GPU frame. */
		uint16_t										m_ui16GpuLastBits = 0;
		/** The PPU frame number of the last GPU frame. */
		uint64_t										m_ui64GpuLastPpuFrame = 0;
		/** The start cycle of the last GPU frame. */
		uint64_t										m_ui64GpuLastStartCycle = 0;
#endif
		/** The horizontal bi-linear sampling factors of the scaler. */
		std::vector<uint32_t>							m_vScaleFactorsX;
		/** The vertical (sharp scan-line) sampling factors of the scaler. */
		std::vector<uint32_t>							m_vScaleFactorsY;
		/** The rows of the scaler's intermediate image. */
		std::vector<uint32_t>							m_vScaleRows;
		/** The source width for which m_vScaleFactorsX was computed. */
		uint32_t										m_ui32ScaleSrcW = 0;
		/** The source height for which m_vScaleFactorsY was computed. */
		uint32_t										m_ui32ScaleSrcH = 0;
		/** The filters by filter and region. */
		CFilterBase *									m_pfbFilterTable[CFilterBase::LSN_F_TOTAL][LSN_PM_CONSOLE_TOTAL];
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
		/** Set if m_pui8Filtered is stored bottom-up. */
		bool											m_bFilteredMirrored = false;
		/** The PPU frame of the last finished frame. */
		uint64_t										m_ui64TargetPpuFrame = 0;
		/** The render-start cycle of the last finished frame. */
		uint64_t										m_ui64TargetStartCycle = 0;
		/** Set if the last finished frame is stored bottom-up. */
		bool											m_bMirrored = false;
		/** Set when the last finished frame has not been filtered yet. */
		bool											m_bDirty = false;
		/** Set while the user has paused emulation.  It survives loading another ROM, which starts paused. */
		bool											m_bPaused = false;
		/** The size the filters were initialized for. */
		uint32_t										m_ui32FiltersW = 0;
		/** The size the filters were initialized for. */
		uint32_t										m_ui32FiltersH = 0;
		/** The loaded palette. */
		CNesPalette										m_npPalette;
		/** Guards the render targets, the frame hand-offs, and m_ui64Frame. */
		std::mutex										m_mRender;
		/** Held while filtering (the filters and the filtered result).  Lock before m_mRender. */
		std::mutex										m_mFilter;
		/** Wakes the render thread. */
		std::condition_variable							m_cvRender;
		/** The render thread. */
		std::thread										m_tRenderThread;
		/** Tells the render thread to stop. */
		bool											m_bRenderStop = false;
		/** The input buffer the render thread is filtering. */
		const uint8_t *									m_pui8Busy = nullptr;
		/** The width at which to scale frames. */
		uint32_t										m_ui32OutW = 0;
		/** The height at which to scale frames. */
		uint32_t										m_ui32OutH = 0;
		/** Set when the output size changed. */
		bool											m_bResized = false;
		/** The scaled frame being built (render thread). */
		std::vector<uint32_t>							m_vWork;
		/** The last finished scaled frame. */
		std::vector<uint32_t>							m_vPublished;
		/** The width of m_vPublished. */
		uint32_t										m_ui32PubW = 0;
		/** The height of m_vPublished. */
		uint32_t										m_ui32PubH = 0;
		/** The frame number of m_vPublished. */
		uint64_t										m_ui64PubFrame = 0;
		/** Set when m_vPublished has not been taken yet. */
		bool											m_bPubNew = false;
		/** The time spent rendering since Start(), in microseconds (diagnostic). */
		std::atomic<uint64_t>							m_aui64RenderUs;
		/** The number of frames rendered since Start() (diagnostic). */
		std::atomic<uint64_t>							m_aui64RenderFrames;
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
		/** The loaded ROM's file name. */
		std::u16string									m_u16RomName;
		/** The loaded ROM's path ("archive.zip{file.nes}" for ZIP entries). */
		std::u16string									m_u16RomPath;
		/** The path of the per-game audio settings of the loaded ROM, or empty. */
		std::filesystem::path							m_pPerGameAudio;
		/** Guards the audio options and the recording streams. */
		std::mutex										m_mAudio;
		/** Set when the audio options changed and the emulation thread must apply them. */
		std::atomic<bool>								m_abAudioDirty;
		/** The recording of the raw APU output. */
		CWavFile										m_wfRawStream;
		/** The recording of the final output. */
		CWavFile										m_wfOutStream;
		/** Set when the application is in the background. */
		std::atomic<bool>								m_abInBackground;
		/** The number of gaps between Tick() calls of at least 0.25 seconds (diagnostic). */
		std::atomic<uint64_t>							m_aui64LongGaps;
		/** The longest gap between Tick() calls, in microseconds (diagnostic). */
		std::atomic<uint64_t>							m_aui64MaxGapUs;
		/** Set by the emulation thread when it exits. */
		std::atomic<bool>								m_abEmuThreadDone = true;

		// == Video recording (as CBeesNes).
		/** The movie exporter. */
		CVideoExporter									m_veExporter;
		/** The buffer into which rendered frames are captured while recording. */
		LSN_CAPTURE_BUFFER								m_cbVideoCapture;
		/** Set while rendered frames are captured (read by the render thread). */
		bool											m_bCaptureVideo = false;
		/** The number of frames swapped since recording started. */
		std::atomic<uint64_t>							m_aui64ExportSwapId = 0;
		/** The number of the last swapped frame that has been rendered and captured. */
		std::atomic<uint64_t>							m_aui64ExportDoneId = 0;
		/** The value of m_cbVideoCapture.ui64Captures when the last capture was exported (render thread). */
		uint64_t										m_ui64ExportLastCapture = 0;
		/** The PPU frame of the last exported capture, or ~0ULL (render thread). */
		uint64_t										m_ui64ExportLastPpuFrame = ~0ULL;
		/** The APU whose samples go to the exporter, or nullptr. */
		CApuBase *										m_pabExportApu = nullptr;
		/** Guards the wait for rendered frames. */
		std::mutex										m_mExportWait;
		/** Wakes the emulation thread when a frame has been rendered. */
		std::condition_variable							m_cvExportWait;
		/** Makes the waits for rendered frames return immediately. */
		std::atomic<bool>								m_abExportAbort = false;
		/** The number of rendered frames in a row that were not captured (render thread). */
		uint32_t										m_ui32ExportMissedCaptures = 0;
		/** The number of PPU frames that were never captured. */
		uint64_t										m_ui64ExportDroppedFrames = 0;
		/** The first PPU frame that was never captured. */
		uint64_t										m_ui64ExportFirstDropped = 0;
		/** The folder of the current recording. */
		std::wstring									m_wsExportFolder;
		/** The PPU frame at which recording starts (LSN_VSC_START_AT_FRAME). */
		uint64_t										m_ui64ExportStartFrame = 0;
		/** The PPU frame before which recording stops (LSN_VEC_END_AT_FRAME). */
		uint64_t										m_ui64ExportEndFrame = 0;
		/** The number of frames after which recording stops (LSN_VEC_DURATION). */
		uint64_t										m_ui64ExportDurationFrames = 0;
		/** The number of frames given to the exporter. */
		uint64_t										m_ui64ExportSubmitted = 0;
		/** Set once the start condition has been met (emulation thread). */
		std::atomic<bool>								m_abExportStarted = false;
		/** Set once the end condition has been met. */
		std::atomic<bool>								m_abExportEndReached = false;
		/** Set once the first frame has been given to the exporter. */
		std::atomic<bool>								m_abExportVideoStarted = false;
		/** Set when the recording failed or met its end condition and must be stopped by the UI thread. */
		std::atomic<bool>								m_abExportNeedsStop = false;
		/** The video format of the current recording. */
		LSN_VIDEO_FORMAT								m_vfExportFormat = LSN_VF_H264;
		/** The start condition of the current recording. */
		LSN_VIDEO_EXPORT_OPTIONS::LSN_START_CONDITION	m_scExportStart = LSN_VIDEO_EXPORT_OPTIONS::LSN_VSC_NONE;
		/** The end condition of the current recording. */
		LSN_VIDEO_EXPORT_OPTIONS::LSN_END_CONDITION		m_ecExportEnd = LSN_VIDEO_EXPORT_OPTIONS::LSN_VEC_NONE;


		// == Functions.
		/**
		 * The emulation thread.
		 */
		void											EmuThread();

		/**
		 * Starts exporting a movie with the current video-export options.  Must be called while the emulation and render threads are
		 *	stopped.
		 *
		 * \param _wsError Receives an error message on failure.
		 * \return Returns true if exporting started.
		 */
		bool											StartVideoExport( std::wstring &_wsError );

		/**
		 * Stops exporting a movie and waits for FFmpeg to finish the file.  Must be called while the emulation and render threads are
		 *	stopped.
		 *
		 * \param _wsError Receives an error message on failure (including an earlier failure that ended the export).
		 * \return Returns true if every movie file was finished without error.
		 */
		bool											StopVideoExport( std::wstring &_wsError );

		/**
		 * Called on the emulation thread at the end of each frame (before the frame is swapped) while exporting.  Waits until the previous
		 *	frame has been rendered and captured (so that no frame is ever skipped), then passes the captured frames and audio to FFmpeg.
		 *
		 * \return Returns false if the export has failed or its end condition has been met.
		 */
		bool											VideoExportFrameBoundary();

		/**
		 * Called on the render thread after each rendered frame while exporting.  Passes the newly captured frame to the exporter and lets
		 *	the emulation thread continue.
		 *
		 * \param _ui64SwapId The m_aui64ExportSwapId of the frame that was rendered.
		 */
		void											FinishRenderedFrame( uint64_t _ui64SwapId );

		/**
		 * Gives the most recently captured frame to the exporter if it is new, and keeps track of any PPU frames that were never captured.
		 *
		 * \return Returns true if a new capture was found.
		 */
		bool											ExportLatestCapture();

		/**
		 * Determines whether a captured frame belongs in the movie according to the start and end conditions.
		 *
		 * \param _ui64Frame The PPU frame that was captured.
		 * \return Returns true if the frame is to be exported.
		 */
		bool											ExportFrameWanted( uint64_t _ui64Frame );

		/**
		 * Makes the waits in VideoExportFrameBoundary() return immediately (true) or restores normal waiting (false).
		 *
		 * \param _bAbort Whether to abort waits.
		 */
		void											SetVideoExportAbort( bool _bAbort );

		/**
		 * Points the current system's APU's sample output at the exporter (or at nothing).
		 *
		 * \param _bAttach If true, the current APU's samples go to the exporter; if false, no APU's samples do.
		 */
		void											AttachExportApu( bool _bAttach );

		/**
		 * Gets the current audio output rate.
		 *
		 * \return Returns the audio output rate in Hz.
		 */
		uint32_t										AudioOutputHz();

		/**
		 * Gets the folder into which movies are exported:  the folder set in the video-export options, or DefaultMoviesFolder().
		 *
		 * \return Returns the movie folder, including the trailing separator.
		 */
		std::wstring									MovieFolder() const;

		/**
		 * Prepares the path to which to export a new movie (as CBeesNes::PrepareMoviePath()).
		 *
		 * \return Returns the full path of the new movie file or an empty string if the output folder could not be created.
		 */
		std::wstring									PrepareMoviePath() const;

		/**
		 * Generates the path of each new movie file for the exporter.
		 *
		 * \param _pvThis A pointer to this object.
		 * \return Returns the path of a new movie file, or an empty string if the movie folder could not be created.
		 */
		static std::wstring								ExportMoviePath( void * _pvThis );

		/**
		 * The render thread:  filters each finished frame and scales it to the output size.
		 */
		void											RenderThread();

		/**
		 * Gets every filter object.
		 *
		 * \return Returns pointers to all of the filters.
		 */
		std::vector<CFilterBase *>						AllFilters();

		/**
		 * Applies the filter, palette, and host display options to the GPU filters.
		 *
		 * \param _pmActive The region of the loaded system.
		 */
		void											ApplyGpuOptions( LSN_PPU_METRICS _pmActive );

		/**
		 * Uploads the current palette, converted for the host display, to the GPU filters.
		 */
		void											UpdateGpuPalette();

		/**
		 * Scales a 32-bit image with bilinear filtering (or copies it if the sizes match), using the shared thread pool.
		 *
		 * \param _pui8Src The source image.
		 * \param _ui32SrcW The width of the source image.
		 * \param _ui32SrcH The height of the source image.
		 * \param _ui32SrcStride The number of bytes between rows of the source image.
		 * \param _bMirrored If true, the source image is stored bottom-up.
		 * \param _ui32DstW The width of the destination image.
		 * \param _ui32DstH The height of the destination image.
		 * \param _pui32Dst The destination image, _ui32DstW by _ui32DstH 32-bit pixels.
		 */
		void											ScaleBiLinear( const uint8_t * _pui8Src, uint32_t _ui32SrcW, uint32_t _ui32SrcH, uint32_t _ui32SrcStride, bool _bMirrored,
			uint32_t _ui32DstW, uint32_t _ui32DstH, uint32_t * _pui32Dst );

		/**
		 * Renders a frame with a GPU filter into the GPU render target.
		 *
		 * \param _pfbFilter The GPU filter.
		 * \param _pui8Src The frame to filter.
		 * \param _ui32W The width of the frame.
		 * \param _ui32H The height of the frame.
		 * \param _ui16Bits The number of bits per pixel of the frame.
		 * \param _ui32Stride The number of bytes between rows of the frame.
		 * \param _ui64PpuFrame The PPU frame number of the frame.
		 * \param _ui64StartCycle The PPU cycle at which the frame started rendering.
		 * \return Returns true if the frame was rendered.
		 */
		bool											RenderGpu( CFilterBase * _pfbFilter, uint8_t * _pui8Src, uint32_t _ui32W, uint32_t _ui32H, uint16_t _ui16Bits, uint32_t _ui32Stride,
			uint64_t _ui64PpuFrame, uint64_t _ui64StartCycle );

		/**
		 * Shows the filter set by SetFilter() right away while the game is paused (as CBeesNes::ShowFilterChange() on Windows), since no
		 *	new frame (Swap()) is coming to switch filters.  If the new filter takes the same PPU output (format and size) as the filter
		 *	that rendered the last frame, the last frame is passed to the new filter and rendered again; otherwise the new filter renders
		 *	black.  The PPU moves to the new filter (as Swap() would).  Call with m_mFilter and m_mRender locked.
		 *
		 * \return Returns true if a frame was queued for rendering.
		 */
		bool											ShowFilterChange();

		/**
		 * Scales m_pui8Filtered to the given size into m_vWork.  Call on the render thread with m_mFilter locked.
		 *
		 * \param _ui32FinalW The final width.
		 * \param _ui32FinalH The final height.
		 * \param _ui32W Receives the width of the result.
		 * \param _ui32H Receives the height of the result.
		 * \param _ui64PpuFrame The PPU frame.
		 * \param _ui64StartCycle The render-start cycle.
		 * \return Returns true if m_vWork was filled.
		 */
		bool											Scale( uint32_t _ui32FinalW, uint32_t _ui32FinalH, uint32_t &_ui32W, uint32_t &_ui32H,
			uint64_t _ui64PpuFrame, uint64_t _ui64StartCycle );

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
		static void										ApplyLSpiroOptions( CLSpiroNtscFilterBase &_lsnfbFilter, const LSN_LSPIRO_OPTIONS &_lsoOptions, bool _bSoftware = true );

		/**
		 * Applies L. Spiro settings to an L. Spiro PAL filter (as CBeesNes::ApplyLSpiroOptions()).
		 *
		 * \param _lspfbFilter The filter to which to apply the settings.
		 * \param _lsoOptions The settings to apply.
		 */
		static void										ApplyLSpiroOptions( CLSpiroPalFilterBase &_lspfbFilter, const LSN_LSPIRO_OPTIONS &_lsoOptions, bool _bSoftware = true );

		/**
		 * Fills the signal-noise buffers according to the selected filter (as CBeesNes::UpdateNoise()).  Call with m_mFilter and m_mRender locked.
		 */
		void											UpdateNoise();

		/**
		 * Applies the audio options in effect (global or per-game) to the audio output and the loaded system, and starts or stops the audio
		 *	streams to files.
		 */
		void											ApplyAudio();

		/**
		 * Starts, restarts, or stops a stream of audio to a file to match its options.
		 *
		 * \param _stfoOptions The stream options.
		 */
		template <bool _bIsRaw>
		void											ApplyStream( const CWavFile::LSN_STREAM_TO_FILE_OPTIONS &_stfoOptions );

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

		/**
		 * Polls the controllers and latches their buttons (a write to $4016).
		 *
		 * \param _ui8Value The value written to $4016.
		 */
		void											PollPort( uint8_t _ui8Value );

		/**
		 * Reads a controller port.
		 *
		 * \param _ui16Address The address being read ($4016 or $4017).
		 * \return Returns the value read from the port.
		 */
		uint8_t											ReadPort( uint16_t _ui16Address );

		/**
		 * Applies the turbo patterns and button mappings in effect to the peripherals.
		 *
		 * \return Returns true if every peripheral accepted its configuration.
		 */
		bool											ApplyInputs();

		/**
		 * Creates the peripheral selected for each player and applies the inputs to them.
		 *
		 * \return Returns true if the peripherals were created and configured.
		 */
		bool											RebuildPeripherals();

		/**
		 * Handles a write to $4016:  latches the peripherals (or lets them shift) and passes the Famicom expansion bits on.
		 *
		 * \param _ui8Value The value written to $4016.
		 * \param _bPoll If false, the peripherals latch no input (the window does not have the focus).
		 */
		void											Write4016( uint8_t _ui8Value, bool _bPoll = true );

		/**
		 * Reads $4016:  player 1, plus the Famicom microphone bit.
		 *
		 * \return Returns the value read from $4016.
		 */
		uint8_t											Read4016();

		/**
		 * Reads $4017:  player 2, plus player 4 on the Famicom expansion port.
		 *
		 * \return Returns the value read from $4017.
		 */
		uint8_t											Read4017();
	};

}	// namespace lsn
