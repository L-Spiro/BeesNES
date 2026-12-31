/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The emulator host of the macOS and Linux front ends:  what the main window is on Windows.  It owns the CBeesNes (which
 *	holds the systems, filters, palettes, options, cheats, and video recording on every platform), runs the ROM on an emulation thread,
 *	and renders each finished frame on a render thread, either to 32-bit BGRA pixels that the front end blits or into the Vulkan target.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "../BeesNES/LSNBeesNes.h"
#include "../Display/LSNDisplayHost.h"
#include "../Input/LSNInputPoller.h"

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
	 * \brief The emulator host of the macOS and Linux front ends.
	 *
	 * Description: The emulator host of the macOS and Linux front ends:  what the main window is on Windows.  It owns the CBeesNes (which
	 *	holds the systems, filters, palettes, options, cheats, and video recording on every platform), runs the ROM on an emulation thread,
	 *	and renders each finished frame on a render thread, either to 32-bit BGRA pixels that the front end blits or into the Vulkan target.
	 */
	class CPortableEmulator : public CDisplayHost, public CInputPoller {
	public :
		CPortableEmulator();
		virtual ~CPortableEmulator();


		// == Functions.
		/**
		 * Sets the folders of the resources, of the writable data and of the caches.  Call once, before creating a CPortableEmulator.
		 *
		 * \param _pResFolder The folder holding the read-only resources (Palettes/, Database/, and Cheats/Cheats.zip).
		 * \param _pDataFolder The writable folder holding the settings (Settings.lsn), the per-game settings (GameSettings/), the presets
		 *	(Presets/), the custom cheats (Cheats/), the save states (Save States/) and the battery saves (Saves/).
		 * \param _pCacheFolder The folder for temporary caches (the converted database and the WAV Editor's disk-backed buffers).
		 */
		static void										SetFolders( const std::filesystem::path &_pResFolder, const std::filesystem::path &_pDataFolder, const std::filesystem::path &_pCacheFolder );

		/**
		 * Loads the settings (Settings.lsn in the data folder, as on Windows).  A saved Vulkan filter is kept as the preferred filter
		 *	(PreferredFilter()) but a software filter is used until Vulkan is available.
		 *
		 * \return Returns true if the settings file was loaded.
		 */
		bool											LoadSettings();

		/**
		 * Saves the settings (Settings.lsn in the data folder), with the preferred filter.
		 *
		 * \return Returns true if the settings file was saved.
		 */
		bool											SaveSettings();

		/**
		 * Gets the filter the user last selected (which is saved), even if Vulkan is not available to use it.
		 *
		 * \return Returns the preferred filter.
		 */
		inline CFilterBase::LSN_FILTERS					PreferredFilter() const { return m_fPreferredFilter; }

		/**
		 * Gets the window scale (the client area is Height() * scale tall).
		 *
		 * \return Returns the window scale.
		 */
		inline double									Scale() const { return m_pbnEmu->GetScale(); }

		/**
		 * Sets the window scale, snapped to the steps of the main window (CBeesNes::SnapScale()).
		 *
		 * \param _dScale The window scale.
		 */
		inline void										SetScale( double _dScale ) { m_pbnEmu->SetScale( CBeesNes::SnapScale( _dScale ) ); }

		/**
		 * Gets the recently loaded ROMs, most recent first ("archive.zip{file.nes}" for ROMs inside ZIP files).
		 *
		 * \return Returns the recent files.
		 */
		inline const std::vector<std::u16string> &		RecentFiles() const { return m_pbnEmu->RecentFiles(); }

		/**
		 * Clears the list of recently loaded ROMs.
		 */
		inline void										ClearRecentFiles() { m_pbnEmu->ClearRecentFiles(); }

		/**
		 * Gets the folder last used to open a ROM.
		 *
		 * \return Returns the folder last used to open a ROM, or an empty path.
		 */
		std::filesystem::path							DefaultRomFolder() { return std::filesystem::path( Options().wsDefaultRomPath ); }

		/**
		 * Loads a ROM file (.nes, or a .nes inside a .zip) and prepares the matching system.  Stops any running ROM first.
		 *
		 * \param _pRomPath The ROM or ZIP file to load.
		 * \param _u16ZipEntry For a ZIP file, the entry to load (see GatherZipRoms()).  If empty, the ZIP must hold exactly 1 ROM.
		 * \param _sError Receives a description of any error.
		 * \return Returns true if the ROM was loaded.
		 */
		bool											LoadRomFile( const std::filesystem::path &_pRomPath, const std::u16string &_u16ZipEntry, std::string &_sError );

		/**
		 * Gets the path of the loaded ROM ("archive.zip{file.nes}" for a ROM inside a ZIP file).
		 *
		 * \return Returns the path of the loaded ROM, or an empty string.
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
		 * Sets the global audio options.  They are applied at once if the emulation thread is not running, otherwise by the thread before its
		 *	next frame.
		 *
		 * \param _aoGlobal The global audio options.
		 */
		void											SetAudioOptions( const LSN_AUDIO_OPTIONS &_aoGlobal );

		/**
		 * Sets the global and per-game audio options and the stream-to-file options and histories.  They are applied at once if the emulation
		 *	thread is not running, otherwise by the thread before its next frame.
		 *
		 * \param _oAudio The options from which to copy the audio settings.
		 */
		void											SetAudioOptions( const LSN_OPTIONS &_oAudio );

		/**
		 * Saves the per-game settings (audio, input, palettes, and filters) of the loaded ROM.
		 *
		 * \return Returns true if a ROM is loaded and its settings were saved.
		 */
		bool											SavePerGameAudio() { return SavePerGame(); }

		/**
		 * Gets the APU clock rate of the loaded system.
		 *
		 * \return Returns the APU clock rate, in Hz.
		 */
		double											ApuHz();

		/**
		 * Sets whether the application is in the background (no input is read and the background volume is used).
		 *
		 * \param _bInBg True if the application is in the background.
		 */
		void											SetInBackground( bool _bInBg ) { m_abInBackground = _bInBg; }

		/**
		 * Gets the number of gaps of at least 0.25 seconds between ticks of the emulation thread (diagnostic).
		 *
		 * \return Returns the number of long gaps.
		 */
		inline uint64_t									LongGaps() const { return m_aui64LongGaps; }

		/**
		 * Gets the longest gap between ticks of the emulation thread (diagnostic).
		 *
		 * \return Returns the longest gap, in microseconds.
		 */
		inline uint64_t									MaxGapMicros() const { return m_aui64MaxGapUs; }

		/**
		 * Gets the time spent rendering and the number of frames rendered since the ROM was loaded (diagnostic).
		 *
		 * \param _ui64Micros Receives the time spent rendering, in microseconds.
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
		 * Loads the ROM database (Database/nes20db.zip), converting it once to a fast .lsdb file in the cache folder.
		 *
		 * \param _pResFolder The folder containing the Database/ folder.
		 * \param _pCacheFolder A writable cache folder for the converted database.
		 * \return Returns the number of database entries loaded.
		 */
		static size_t									LoadDatabase( const std::filesystem::path &_pResFolder, const std::filesystem::path &_pCacheFolder );

		/**
		 * Starts running the loaded ROM on the emulation thread (and starts the render thread).
		 */
		void											Start();

		/**
		 * Stops the emulation and render threads.
		 */
		void											Stop();

		/**
		 * Gets the most recent frame rendered by software and sets the size at which later frames are rendered.  Call on the UI thread.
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
		 * Sets the video filter.  It takes effect at the next frame, or right away while the game is paused.  Vulkan filters are accepted
		 *	only while Vulkan is available.
		 *
		 * \param _fFilter The filter to use.
		 */
		void											SetFilter( CFilterBase::LSN_FILTERS _fFilter );

		/**
		 * Gets the selected video filter.
		 *
		 * \return Returns the selected video filter.
		 */
		inline CFilterBase::LSN_FILTERS					Filter() const { return m_pbnEmu->GetCurFilter(); }

		/**
		 * Determines whether a filter is one of the software filters.
		 *
		 * \param _fFilter The filter to check.
		 * \return Returns true if the filter renders in software.
		 */
		static inline bool								IsSoftwareFilter( CFilterBase::LSN_FILTERS _fFilter ) { return size_t( _fFilter ) < LSN_SOFTWARE_FILTERS; }

		/**
		 * Determines whether a filter is one of the Vulkan (GPU) filters.
		 *
		 * \param _fFilter The filter to check.
		 * \return Returns true if the filter renders with Vulkan.
		 */
		static bool										IsVulkanFilter( CFilterBase::LSN_FILTERS _fFilter ) { return CBeesNes::IsVulkan1Filter( _fFilter ); }

		/**
		 * Gets the software filter that produces the same image as a Vulkan filter (used when Vulkan is not available).
		 *
		 * \param _fFilter The filter.
		 * \return Returns the software equivalent of a Vulkan filter, or _fFilter itself if it is a software filter.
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
		 * Sets the size of the GPU render target and the rectangle within it in which the image is drawn.  The render thread applies a change
		 *	before its next frame.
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
		 * Determines whether the selected filter renders with the GPU.
		 *
		 * \return Returns true if the selected filter is a GPU filter.
		 */
		bool											UsingGpuFilter() const { return IsVulkanFilter( Filter() ); }

		/**
		 * Determines whether a ROM is loaded.
		 *
		 * \return Returns true if a ROM is loaded.
		 */
		inline bool										IsRomLoaded() const { return m_pbnEmu->IsRomLoaded(); }

		/**
		 * Determines whether the emulation thread is running.
		 *
		 * \return Returns true if the emulation thread is running.
		 */
		inline bool										IsRunning() const { return m_tThread.joinable(); }

		/**
		 * Gets the number of frames finished since the ROM was loaded.
		 *
		 * \return Returns the frame number.
		 */
		uint64_t										FrameCount();

		/**
		 * Pauses or unpauses emulation.  This works whether or not a ROM is loaded.
		 */
		void											TogglePause();

		/**
		 * Determines whether emulation is paused.
		 *
		 * \return Returns true if emulation is paused, whether or not a ROM is loaded.
		 */
		bool											IsPaused() const { return m_pbnEmu->RomIsPaused(); }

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
		 * Gets the width of the frame of the loaded system.
		 *
		 * \return Returns the width of the frame, in pixels.
		 */
		inline uint32_t									Width() const { return m_ui32Width; }

		/**
		 * Gets the height of the frame of the loaded system.
		 *
		 * \return Returns the height of the frame, in pixels.
		 */
		inline uint32_t									Height() const { return m_ui32Height; }

		/**
		 * Gets the display aspect ratio of the output frame (CBeesNes::GetRatioActual()).
		 *
		 * \return Returns the width-to-height ratio at which to display the frame.
		 */
		double											Ratio() const { return m_pbnEmu->GetRatioActual(); }

		/**
		 * Gets the file name of the loaded ROM.
		 *
		 * \return Returns the file name of the loaded ROM, or an empty string.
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
		inline LSN_OPTIONS &							Options() { return m_pbnEmu->Options(); }

		/**
		 * Gets the turbo-pattern presets.
		 *
		 * \return Returns a reference to the turbo-pattern presets.
		 */
		inline CTurboPatterns &							TurboPatterns() { return m_pbnEmu->TurboPatterns(); }

		/**
		 * Gets the cheat manager.
		 *
		 * \return Returns a reference to the cheat manager.
		 */
		inline CCheatManager &							CheatManager() { return m_pbnEmu->CheatManager(); }

		/**
		 * Passes a key press to the cheat hotkeys.  Call from the UI thread for every key press.
		 *
		 * \param _ui32NativeKey The native key code.
		 * \param _ui8Modifiers The CCheatManager::LSN_KEY_MODIFIERS held with the key.
		 */
		void											CheatKeyPressed( uint32_t _ui32NativeKey, uint8_t _ui8Modifiers );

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
		 * Saves the per-game settings (audio, input, palettes, and filters) of the loaded ROM.
		 *
		 * \return Returns true if a ROM is loaded and its settings were saved.
		 */
		bool											SavePerGameInput() { return SavePerGame(); }

		/**
		 * Determines whether the loaded ROM has per-game settings.
		 *
		 * \return Returns true if a ROM is loaded.
		 */
		inline bool										HasPerGameInput() const { return HasPerGame(); }

		/**
		 * Gets the filter options in effect for a region (CBeesNes::FilterOptions()).
		 *
		 * \param _pmRegion The region.
		 * \return Returns the filter options of the region.
		 */
		const LSN_FILTER_REGION_OPTIONS &				FilterOptions( LSN_PPU_METRICS _pmRegion ) const { return m_pbnEmu->FilterOptions( _pmRegion ); }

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
		 * Saves the per-game settings (audio, input, palettes, and filters) of the loaded ROM.
		 *
		 * \return Returns true if a ROM is loaded and its settings were saved.
		 */
		bool											SavePerGameVideo() { return SavePerGame(); }

		/**
		 * Determines whether the loaded ROM has per-game settings.
		 *
		 * \return Returns true if a ROM is loaded.
		 */
		inline bool										HasPerGameVideo() const { return HasPerGame(); }

		/**
		 * Gets the region of the loaded system.
		 *
		 * \return Returns the region of the loaded system.
		 */
		inline LSN_PPU_METRICS							ActiveRegion() const { return m_pbnEmu->GetCurPpuRegion(); }

		/**
		 * Loads the palette selected in palette options:  the selected file, then a file with the same name in the palette folder, then the
		 *	default palette of the region.
		 *
		 * \param _npPalette The palette into which to load the file.
		 * \param _poOptions The palette options.
		 * \param _pmRegion The region, which selects the default palette.
		 * \return Returns true if a palette was loaded.
		 */
		static bool										LoadPaletteFile( CNesPalette &_npPalette, const LSN_PALETTE_OPTIONS &_poOptions, LSN_PPU_METRICS _pmRegion );

		/**
		 * Converts a palette to 512 colors for the host display (CBeesNes::BakePalette()).
		 *
		 * \param _npPalette The palette.
		 * \param _gCrtGamma The CRT gamma curve with which to decode the palette.
		 * \param _gfoPalette The palette filter options (color space and CRT parameters).
		 * \param _dsDisplay The host display settings.
		 * \param _bEncode If true, the colors are encoded with the gamma curve of the display, otherwise they are left linear.
		 * \return Returns the 512 converted colors, or an empty palette on failure.
		 */
		static CNesPalette::PaletteF64					BakePalette( CNesPalette &_npPalette, CNesPalette::LSN_GAMMA _gCrtGamma, const LSN_GPU_FILTER_OPTIONS &_gfoPalette,
			const CColorSpace::LSN_DISPLAY_SETTINGS &_dsDisplay, bool _bEncode ) {
			return CBeesNes::BakePalette( _npPalette, _gCrtGamma, _gfoPalette, _dsDisplay, _bEncode );
		}

		/**
		 * Informs the host that a frame has been rendered:  swaps the render targets (CBeesNes::Swap()) and wakes the render thread.  Called
		 *	on the emulation thread.
		 */
		virtual void									Swap() override;

		/**
		 * Polls the controllers and latches their buttons (a write to $4016).  Called on the emulation thread.
		 *
		 * \param _ui8Value The value written to $4016.
		 */
		virtual void									PollPort( uint8_t _ui8Value ) override;

		/**
		 * Reads a controller port.  Called on the emulation thread.
		 *
		 * \param _ui16Address The address being read ($4016 or $4017).
		 * \return Returns the value read from the port.
		 */
		virtual uint8_t									Read( uint16_t _ui16Address ) override;

		/**
		 * Gets the default folder for movies:  ~/Movies/BeesNES on macOS and ~/Videos/BeesNES elsewhere.
		 *
		 * \return Returns the default movie folder, including the trailing separator.
		 */
		static std::wstring								DefaultMoviesFolder() { return CBeesNes::DefaultMoviesFolder(); }

		/**
		 * Gets one of the folders into which the emulator saves files (movies, screenshots, or PPU signals), creating it if it does not exist
		 *	yet.
		 *
		 * \param _ofFolder The folder to get.
		 * \return Returns the folder, including the trailing separator, or an empty string if it could not be created.
		 */
		std::wstring									PrepareOutputFolder( CBeesNes::LSN_OUTPUT_FOLDER _ofFolder ) const { return m_pbnEmu->PrepareOutputFolder( _ofFolder ); }

		/**
		 * Gets the frame rate of the current console.
		 *
		 * \return Returns the frame rate of the current console as a fraction.
		 */
		CVideoExporter::LSN_RATE						ConsoleFrameRate() const { return m_pbnEmu->ConsoleFrameRate(); }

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
		 * Determines whether a movie is being recorded (or is waiting for its start condition).
		 *
		 * \return Returns true while recording.
		 */
		inline bool										IsRecordingVideo() const { return m_pbnEmu->IsExportingVideo(); }

		/**
		 * Determines whether a recording is waiting for its start condition.
		 *
		 * \return Returns true if a recording has started but no frame has been recorded because of its start condition.
		 */
		inline bool										IsVideoRecordingPending() const { return m_pbnEmu->IsVideoExportPending(); }

		/**
		 * Takes a screenshot of the next frame that is rendered (the current frame is rendered again if no new frame is coming) and saves
		 *	it in the Screenshots folder (see CBeesNes::DefaultScreenshotsFolder()).  Does nothing if no ROM is loaded.  Call on the UI thread.
		 */
		void											TakeScreenshot();

		/**
		 * Exports the composite signal of the last complete frame (every PPU dot, including sync, blanking, color burst, and borders) to
		 *	the Signals folder (see CBeesNes::DefaultSignalsFolder()).  Does nothing if no ROM is loaded.  Can be called from any thread.
		 */
		void											ExportPpuSignal() { if ( IsRomLoaded() ) { m_pbnEmu->ExportPpuSignal(); } }

		/**
		 * Determines whether the recording failed or met its end condition and must be stopped by the UI thread (StopVideoRecording()).
		 *
		 * \return Returns true if the recording must be stopped.
		 */
		inline bool										VideoRecordingNeedsStop() const { return m_pbnEmu->IsExportingVideo() && m_abExportNeedsStop; }

		/**
		 * Starts playing an input-playback file (and recording a video of it if asked; the recording stops by itself when the movie ends).
		 *	The emulation is stopped meanwhile.  Call on the UI thread.
		 *
		 * \param _imMovie The movie to play.  It is moved into the player.
		 * \param _imoOptions How to play it.
		 * \param _sError Receives a UTF-8 error message (on failure, or if only the recording failed to start).
		 * \return Returns true if playback started.
		 */
		bool											StartInputMovie( CInputMovie &&_imMovie, const LSN_INPUT_MOVIE_OPTIONS &_imoOptions, std::string &_sError );

		/**
		 * Stops playing the input-playback file, and stops the video recording that was started with it.  The emulation is stopped
		 *	meanwhile.  Call on the UI thread.
		 *
		 * \param _sError Receives a UTF-8 error message if the recording could not be finished.
		 */
		void											StopInputMovie( std::string &_sError );

		/**
		 * Determines whether an input-playback file is playing.
		 *
		 * \return Returns true if an input-playback file is playing.
		 */
		inline bool										IsPlayingInputMovie() const { return m_pbnEmu->IsPlayingInputMovie(); }


		// == Members.
		/** The number of software filters (LSN_F_INDEXED through LSN_F_DENDY_CRT_FULL). */
		static constexpr size_t							LSN_SOFTWARE_FILTERS = size_t( CFilterBase::LSN_F_DENDY_CRT_FULL ) + 1;


	protected :
		// == Members.
		/** The emulator (shared with Windows). */
		std::unique_ptr<CBeesNes>						m_pbnEmu;
		/** Guards CBeesNes' swapping, rendering, and filter changes (the critical section of the main window on Windows). */
		std::mutex										m_mRender;
		/** Guards the peripherals and controllers. */
		std::mutex										m_mInput;
		/** Guards the audio options. */
		std::mutex										m_mAudio;
		/** Guards the hand-offs between the threads (the members below up to m_bGpuSelected). */
		std::mutex										m_mSignal;
		/** Wakes the render thread. */
		std::condition_variable							m_cvRender;
		/** Tells the render thread to stop. */
		bool											m_bRenderStop = false;
		/** Set when a frame has been swapped and not yet rendered. */
		bool											m_bDirty = false;
		/** Set when the output size changed. */
		bool											m_bResized = false;
		/** The width at which to render frames in software. */
		uint32_t										m_ui32OutW = 0;
		/** The height at which to render frames in software. */
		uint32_t										m_ui32OutH = 0;
		/** The last finished frame. */
		std::vector<uint32_t>							m_vPublished;
		/** The width of m_vPublished. */
		uint32_t										m_ui32PubW = 0;
		/** The height of m_vPublished. */
		uint32_t										m_ui32PubH = 0;
		/** The frame number of m_vPublished. */
		uint64_t										m_ui64PubFrame = 0;
		/** Set when m_vPublished has not been taken yet. */
		bool											m_bPubNew = false;
		/** The number of frames finished so far. */
		uint64_t										m_ui64Frame = 0;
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
		/** Set while the selected filter is a GPU filter (frames are rendered even with no software output size). */
		bool											m_bGpuSelected = false;
		/** The scaled frame being built (render thread). */
		std::vector<uint32_t>							m_vWork;
		/** The width of the render target last applied to the GPU filters (render thread). */
		uint32_t										m_ui32GpuAppliedW = 0;
		/** The height of the render target last applied to the GPU filters (render thread). */
		uint32_t										m_ui32GpuAppliedH = 0;
		/** The render thread. */
		std::thread										m_tRenderThread;
		/** The emulation thread. */
		std::thread										m_tThread;
		/** Tells the emulation thread to stop. */
		std::atomic<bool>								m_abStop = false;
		/** Set by the emulation thread when it exits. */
		std::atomic<bool>								m_abEmuThreadDone = true;
		/** Set when the audio options changed and the emulation thread must apply them. */
		std::atomic<bool>								m_abAudioDirty = false;
		/** Set when the application is in the background. */
		std::atomic<bool>								m_abInBackground = false;
		/** Set when the recording failed or met its end condition and must be stopped by the UI thread. */
		std::atomic<bool>								m_abExportNeedsStop = false;
		/** The time spent rendering since the ROM was loaded, in microseconds (diagnostic). */
		std::atomic<uint64_t>							m_aui64RenderUs = 0;
		/** The number of frames rendered since the ROM was loaded (diagnostic). */
		std::atomic<uint64_t>							m_aui64RenderFrames = 0;
		/** The number of gaps between Tick() calls of at least 0.25 seconds (diagnostic). */
		std::atomic<uint64_t>							m_aui64LongGaps = 0;
		/** The longest gap between Tick() calls, in microseconds (diagnostic). */
		std::atomic<uint64_t>							m_aui64MaxGapUs = 0;
		/** The connected USB controllers. */
		std::vector<CUsbControllerBase *>				m_vControllers;
		/** The width of the frame of the loaded system. */
		uint32_t										m_ui32Width = 256;
		/** The height of the frame of the loaded system. */
		uint32_t										m_ui32Height = 240;
		/** The loaded ROM's file name. */
		std::u16string									m_u16RomName;
		/** The loaded ROM's path ("archive.zip{file.nes}" for ZIP entries). */
		std::u16string									m_u16RomPath;
		/** The filter the user last selected (saved even if Vulkan is not available to use it). */
		CFilterBase::LSN_FILTERS						m_fPreferredFilter = CFilterBase::LSN_F_AUTO_LSPIRO;


		// == Functions.
		/**
		 * The emulation thread.
		 */
		void											EmuThread();

		/**
		 * The render thread:  renders each finished frame (CBeesNes::Render()) and copies software results for the UI thread.
		 */
		void											RenderThread();

		/**
		 * Wakes the render thread to render the frame again (after a filter or option change, or while a recording waits for a frame).
		 */
		void											RequestRender();

		/**
		 * Copies the last software result of CBeesNes::Render() into m_vWork as top-down BGRA pixels, scaling it to the given size if it
		 *	is not that size already.  Call on the render thread with m_mRender locked.
		 *
		 * \param _ui32W The width of the result, in pixels.
		 * \param _ui32H The height of the result, in pixels.
		 * \return Returns true if m_vWork was filled.
		 */
		bool											CopySoftwareFrame( uint32_t _ui32W, uint32_t _ui32H );

		/**
		 * Saves the per-game settings of the loaded ROM.
		 *
		 * \return Returns true if a ROM is loaded and its settings were saved.
		 */
		bool											SavePerGame();

		/**
		 * Determines whether the loaded ROM has per-game settings.
		 *
		 * \return Returns true if a ROM is loaded.
		 */
		bool											HasPerGame() const { return m_pbnEmu->IsRomLoaded() && m_pbnEmu->PerGameSettingsPath().size(); }

		/**
		 * Called by CBeesNes (on the emulation thread) while it waits for a frame to be rendered for a recording.
		 *
		 * \param _pvParm A pointer to this object.
		 */
		static void										ExportRedraw( void * _pvParm );
	};

}	// namespace lsn
