/**
 * Copyright L. Spiro 2022
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Handles all emulator functionality.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "../Cheats/LSNCheatManager.h"
#include "../ColorSpace/LSNColorSpace.h"
#include "../Display/LSNCaptureBuffer.h"
#include "../Display/LSNScreenshot.h"
#include "../Ppu/LSNPpuSignalExport.h"
#include "../Filters/LSNBiLinearPostProcess.h"
#include "../Filters/LSNBleedPostProcess.h"
#ifdef LSN_DX12
#include "../Filters/LSNDx12NtscBlarggFilter.h"
#include "../Filters/LSNDx12NtscCrtFullFilter.h"
#include "../Filters/LSNDx12NtscLSpiroFilter.h"
#include "../Filters/LSNDx12PalCrtFullFilter.h"
#include "../Filters/LSNDx12PaletteFilter.h"
#include "../Filters/LSNDx12PalLSpiroFilter.h"
#endif	// #ifdef LSN_DX12
#ifdef LSN_DX9
#include "../Filters/LSNDx9NtscBlarggFilter.h"
#include "../Filters/LSNDx9NtscCrtFullFilter.h"
#include "../Filters/LSNDx9NtscLSpiroFilter.h"
#include "../Filters/LSNDx9PalCrtFullFilter.h"
#include "../Filters/LSNDx9PaletteFilter.h"
#include "../Filters/LSNDx9PalLSpiroFilter.h"
#endif	// #ifdef LSN_DX9
#include "../Filters/LSNNesPalette.h"
#include "../Filters/LSNNtscBlarggFilter.h"
#include "../Filters/LSNNtscCrtFullFilter.h"
#include "../Filters/LSNNtscLSpiroFilter.h"
#include "../Filters/LSNPalCrtFullFilter.h"
#include "../Filters/LSNPalLSpiroFilter.h"
#include "../Filters/LSNRgb24Filter.h"
#include "../Filters/LSNSrgbPostProcess.h"
#ifdef LSN_VULKAN1
#include "../Filters/LSNVulkanNtscBlarggFilter.h"
#include "../Filters/LSNVulkanNtscCrtFullFilter.h"
#include "../Filters/LSNVulkanNtscLSpiroFilter.h"
#include "../Filters/LSNVulkanPalCrtFullFilter.h"
#include "../Filters/LSNVulkanPaletteFilter.h"
#include "../Filters/LSNVulkanPalLSpiroFilter.h"
#endif	// #ifdef LSN_VULKAN1
#include "../Movie/LSNInputMoviePlayer.h"
#include "../Options/LSNOptions.h"
#include "../Options/LSNVideoSettingsIo.h"
#include "../Peripherals/LSNPeripheralBase.h"
#include "../System/LSNSystem.h"
#include "../Utilities/LSNCpuTemperatureReader.h"
#include "../Utilities/LSNHotkeyManager.h"
#include "../Utilities/LSNStream.h"
#include "../Video/LSNVideoExporter.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <mutex>
#include <thread>


namespace lsn {

	/**
	 * Class CBeesNes
	 * \brief Handles all emulator functionality.
	 *
	 * Description: Handles all emulator functionality.
	 */
	class CBeesNes {
	public :
		CBeesNes( CDisplayHost * _pdhDisplayHost, CInputPoller * _pipPoller );
		~CBeesNes();


		// == Types.
		/** The current render target/filter. */
		struct LSN_CUR_FILTER_AND_RENDER_TARGET {
			uint64_t							ui64Frame = 0;								/**< The PPU frame count associated with the render target. */
			uint64_t							ui64RenderStartCycle = 0;					/**< The cycle at which rendering began. */
			CFilterBase *						pfbCurFilter = nullptr;						/**< The current filter. */
			CFilterBase *						pfbNextFilter = nullptr;					/**< The next filter. */
			CFilterBase *						pfbPrevFilter = nullptr;					/**< The previous filter. */
			mutable CFilterBase *				pfbDeactivateMe = nullptr;					/**< Needs DeActivate() called after the next render. */
			uint8_t *							pui8CurRenderTarget = nullptr;				/**< The current render target. */
			uint8_t *							pui8LastFilteredResult = nullptr;			/**< The last filtered result. */
			uint32_t							ui32Width = 0;								/**< The current render target's width in pixels. */
			uint32_t							ui32Height = 0;								/**< The current render target's height in pixels. */
			uint32_t							ui32Stride = 0;								/**< The current render target's stride in bytes. */
			uint16_t							ui16Bits = 0;								/**< The current render target's bit depth. */
			bool								bDirty = true;								/**< The dirty flag. */
			bool								bMirrored = false;							/**< If true, the image was rendered up-side down and does not need to be flipped by ::StretchDIBits() or ::SetDIBitsToDevice() to render properly. */


			~LSN_CUR_FILTER_AND_RENDER_TARGET() {
				if ( pfbNextFilter && pfbNextFilter != pfbCurFilter ) {
					// It was set but no Swap() took place to make it current.  Very rare case.
					pfbNextFilter->DeActivate();
					pfbNextFilter = nullptr;
				}
				else if ( pfbCurFilter && pfbCurFilter != pfbDeactivateMe ) {
					// It was already made current.  Check against pfbDeactivateMe should never return true but just in case.
					pfbCurFilter->DeActivate();
					pfbCurFilter = nullptr;
				}
				DeActivate();
			}


			// == Functions.
			/**
			 * Safely performs deactivation.
			 **/
			void								DeActivate() const {
				if LSN_UNLIKELY( pfbDeactivateMe ) {
					pfbDeactivateMe->DeActivate();
					pfbDeactivateMe = nullptr;
				}
			}
		};


		// == Members.
		/** The scale steps per 1.0 of the main window (it is sized in steps of 1/LSN_SCALE_STEPS of the console's resolution). */
		static constexpr double					LSN_SCALE_STEPS = 8.0;


		// == Functions.
		/**
		 * Sets the current folder.
		 *
		 * \param _pwcFolder The current folder.
		 */
		void									SetFolder( const wchar_t * _pwcFolder ) { m_wsFolder = _pwcFolder; }

		/**
		 * Gets the current folder.
		 * 
		 * \return Returns the current root folder where the emulator should be located.
		 **/
		inline const std::wstring &				GetFolder() const { return m_wsFolder; }

		/**
		 * Sets the folders used in place of the executable's folder (call before creating a CBeesNes).  Front ends whose resources and
		 *	writable data are not next to the executable (an application bundle, an installed program) set them; if a folder is empty,
		 *	the folder of the executable is used.
		 *
		 * When a data folder is given, it is laid out as follows (on macOS it is ~/Library/Application Support/BeesNES/):
		 *	Settings.lsn and GameSettings/ (configuration), Presets/ (turbo patterns and WAV Editor characteristics), Cheats/ (user
		 *	cheats), Save States/, and Saves/ (battery-backed saves).  Files from older layouts (Turbo/, WAVEditor/, battery saves in
		 *	GameSettings/) are moved into place, and the folders are created so that they can be found before anything is saved in them.
		 *
		 * \param _pResources The folder holding the read-only resources (Palettes/ and Cheats/Cheats.zip).
		 * \param _pData The writable folder holding the configuration, presets, cheats and saves.
		 * \param _pCache The folder for temporary caches that can be deleted at any time (the converted game database and the
		 *	disk-backed buffers of the WAV Editor), or empty for the system's temporary folder.
		 */
		static void								SetFolders( const std::filesystem::path &_pResources, const std::filesystem::path &_pData, const std::filesystem::path &_pCache );

		/**
		 * Gets the writable data folder given to SetFolders().
		 *
		 * \return Returns the data folder, or an empty path if the executable's folder is used.
		 */
		static const std::filesystem::path &	DataFolder() { return m_pDataFolder; }

		/**
		 * Gets the folder of the user-defined presets (Presets/ in the data folder).
		 *
		 * \return Returns the presets folder, or an empty path if no data folder was given.
		 */
		static std::filesystem::path			PresetsFolder() { return m_pDataFolder.empty() ? std::filesystem::path() : m_pDataFolder / "Presets"; }

		/**
		 * Gets the folder of the save states (Save States/ in the data folder).
		 *
		 * \return Returns the save-states folder, or an empty path if no data folder was given.
		 */
		static std::filesystem::path			SaveStatesFolder() { return m_pDataFolder.empty() ? std::filesystem::path() : m_pDataFolder / "Save States"; }

		/**
		 * Gets the folder of the battery-backed saves (Saves/ in the data folder).
		 *
		 * \return Returns the saves folder, or an empty path if no data folder was given (the saves are then kept with the per-game
		 *	settings).
		 */
		static std::filesystem::path			SavesFolder() { return m_pDataFolder.empty() ? std::filesystem::path() : m_pDataFolder / "Saves"; }

		/**
		 * Gets the folder for temporary caches given to SetFolders().
		 *
		 * \return Returns the cache folder, or an empty path if the system's temporary folder is used.
		 */
		static const std::filesystem::path &	CacheFolder() { return m_pCacheFolder; }

		/**
		 * Gets the path of the per-game settings of the loaded ROM.
		 *
		 * \return Returns the path of the per-game settings file, or an empty string if no ROM is loaded.
		 */
		inline const std::u16string &			PerGameSettingsPath() const { return m_u16PerGameSettings; }

		/**
		 * Loads the settings file.
		 *
		 * \return Returns true if the settings file was loaded.
		 */
		bool									LoadSettings();

		/**
		 * Saves the settings file.
		 *
		 * \return Returns true if the settings file was created.
		 */
		bool									SaveSettings();

		/**
		 * Loads the per-game settings from the given path.
		 * 
		 * \param _u16Path The path from which to load per-game settings.
		 * \return Returns true if the file was found and the settings were loaded from it.
		 **/
		bool									LoadPerGameSettings( const std::u16string &_u16Path );

		/**
		 * Saves the per-game settings to a given path.
		 * 
		 * \param _u16Path The path to which to save per-game settings.
		 * \return Returns true if the file was created and fully written.
		 **/
		bool									SavePerGameSettings( const std::u16string &_u16Path );

		/**
		 * Gets the filter options that apply to a given region:  the per-game options if a game is loaded and its options for that region
		 *	are not set to use the global options, otherwise the global options.
		 *
		 * \param _pmRegion The region whose options are to be returned.
		 * \return Returns the filter options that apply to the given region.
		 */
		const LSN_FILTER_REGION_OPTIONS &		FilterOptions( LSN_PPU_METRICS _pmRegion ) const;

		/**
		 * Applies the filter options (see FilterOptions()) and the host-display options to every filter.  A filter object made for one region
		 *	(the L. Spiro filters and the NTSC-J GPU filters) receives the settings of that region.  A filter object shared by several regions
		 *	receives the preset nearest the active region (m_pmSystem; see LSN_FILTER_REGION_OPTIONS).  Some settings reallocate buffers or
		 *	regenerate tables, so this should not be called while a frame is being filtered or rendered.  The palette's color space and CRT1
		 *	parameters and the host-display settings are baked into the palettes, which ApplyPaletteOptions() rebuilds.
		 */
		void									ApplyFilterOptions();

		/**
		 * Fills the signal-noise buffers (shared by all L. Spiro filters) according to the settings of the selected filter.  If the selected
		 *	filter is not an L. Spiro filter, nothing changes.
		 */
		void									UpdateNoise();

		/**
		 * Gets the screen scale.
		 *
		 * \return Returns the emulation screen scale.
		 */
		inline double							GetScale() const { return m_dScale; }

		/**
		 * Sets the screen scale.
		 *
		 * \param _dScale The new emulation output screen scale.
		 */
		inline void								SetScale( double _dScale ) { m_dScale = _dScale; }

		/**
		 * Snaps a scale to the steps used by the main window (1/LSN_SCALE_STEPS) and keeps it in range.
		 *
		 * \param _dScale The scale to snap.
		 * \return Returns the snapped scale (never below one step).
		 */
		static double							SnapScale( double _dScale ) {
			if ( !std::isfinite( _dScale ) ) { return 3.0; }
			return std::clamp( std::round( _dScale * LSN_SCALE_STEPS ) / LSN_SCALE_STEPS, 1.0 / LSN_SCALE_STEPS, 64.0 );
		}

		/**
		 * Gets the screen ratio.
		 *
		 * \return Returns the emulation screen ratio.
		 */
		inline double							GetRatio() const { return m_dRatio; }

		/**
		 * Sets the screen ratio.
		 *
		 * \param _dRatio The new screen ratio.
		 */
		inline void								SetRatio( double _dRatio ) { m_dRatio = _dRatio; }

		/**
		 * Gets the screen ratio (actual).  The actual ratio is the actual desired ratio, whereas GetRatio() returns the multiplier for the width after converting the actual ratio to a width multiplier.
		 *
		 * \return Returns the emulation screen actual ratio.
		 */
		inline double							GetRatioActual() const { return m_dRatioActual; }

		/**
		 * Sets the screen actual ratio.
		 *
		 * \param _dRatio The new screen actual ratio.
		 */
		inline void								SetRatioActual( double _dRatio ) { m_dRatioActual = _dRatio; }

		/**
		 * Sets the actual ratio from the pixel aspect ratio of the host-display settings (CVideoOptionsFields::FrameAspect()) and the
		 *	picture of the current system.
		 *
		 * \return Returns true if the actual ratio changed.
		 */
		bool									UpdateRatioActual();

		/**
		 * Gets the current filter.
		 *
		 * \return Returns the current filter.
		 */
		inline CFilterBase::LSN_FILTERS			GetCurFilter() const { return m_oOptions.fFilter; }

		/**
		 * Sets the current filter.  Changes are not applied to rendering output until Swap() is called.
		 *
		 * \param _fFilter The new filter to be applied after the next Swap().
		 */
		void									SetCurFilter( CFilterBase::LSN_FILTERS _fFilter );

		/**
		 * Determines if a given filter is a Direct3D 9 filter.
		 * 
		 * \param _fFilter The filter to test.
		 * \return Returns true if Direct3D 9 is enabled and the filter is one of the Direct3D 9 filters.
		 **/
		static bool								IsDirect3D9Filter( CFilterBase::LSN_FILTERS _fFilter );

		/**
		 * Determines if a given filter is a Direct3D 12 filter.
		 * 
		 * \param _fFilter The filter to test.
		 * \return Returns true if Direct3D 12 is enabled and the filter is one of the Direct3D 12 filters.
		 **/
		static bool								IsDirect3D12Filter( CFilterBase::LSN_FILTERS _fFilter );

		/**
		 * Determines if a given filter is a Vulkan 1 filter.
		 * 
		 * \param _fFilter The filter to test.
		 * \return Returns true if Vulkan 1 is enabled and the filter is one of the Vulkan 1 filters.
		 **/
		static bool								IsVulkan1Filter( CFilterBase::LSN_FILTERS _fFilter );

		/**
		 * Determines if a given filter is a Metal filter.
		 * 
		 * \param _fFilter The filter to test.
		 * \return Returns true if Metal is enabled and the filter is one of the Metal filters.
		 **/
		static bool								IsMetalFilter( CFilterBase::LSN_FILTERS _fFilter );

		/**
		 * Converts a Direct3d 9 filter to a software filter.
		 * 
		 * \param _fFilter The filter to convert.
		 * \return Returns the software implementation for the given filter.
		 **/
		static CFilterBase::LSN_FILTERS			Direct3D9FilterToSoftware( CFilterBase::LSN_FILTERS _fFilter );

		/**
		 * Converts a Direct3d 12 filter to a software filter.
		 * 
		 * \param _fFilter The filter to convert.
		 * \return Returns the software implementation for the given filter.
		 **/
		static CFilterBase::LSN_FILTERS			Direct3D12FilterToSoftware( CFilterBase::LSN_FILTERS _fFilter );

		/**
		 * Converts a Vulkan 1 filter to a software filter.
		 * 
		 * \param _fFilter The filter to convert.
		 * \return Returns the software implementation for the given filter.
		 **/
		static CFilterBase::LSN_FILTERS			Vulkan1FilterToSoftware( CFilterBase::LSN_FILTERS _fFilter );

		/**
		 * Converts a Metal filter to a software filter.
		 * 
		 * \param _fFilter The filter to convert.
		 * \return Returns the software implementation for the given filter.
		 **/
		static CFilterBase::LSN_FILTERS			MetalFilterToSoftware( CFilterBase::LSN_FILTERS _fFilter );

		/**
		 * Gets the current region.
		 *
		 * \return Returns the current region.
		 */
		LSN_PPU_METRICS							GetCurPpuRegion() const;

		/**
		 * Gets the current display client.
		 *
		 * \return Returns the display client or nullptr.
		 */
		inline CDisplayClient *					GetDisplayClient() { return m_psbSystem->GetDisplayClient(); }

		/**
		 * Gets the current display client.
		 *
		 * \return Returns the display client or nullptr.
		 */
		inline const CDisplayClient *			GetDisplayClient() const { return m_psbSystem->GetDisplayClient(); }

		/**
		 * Gets the render target width, accounting for any extra debug information to be displayed on the side.
		 *
		 * \return Returns the width of the console screen plus any side debug information.
		 */
		uint32_t								RenderTargetWidth() const {
			return GetDisplayClient() ? uint32_t( GetDisplayClient()->DisplayWidth() + (GetDisplayClient()->DebugSideDisplay() ? 128 : 0) ) :
				0;
		}

		/**
		 * Gets the current render target height.
		 *
		 * \return Returns the height of the console screen.
		 */
		uint32_t								RenderTargetHeight() const {
			return GetDisplayClient() ? GetDisplayClient()->DisplayHeight() :
				0;
		}

		/**
		 * Informs the current filter of a window resize.  Only sent to GPU filters.
		 **/
		void									WindowResized();

		/**
		 * Gets the current system.
		 *
		 * \return Returns a pointer to the current console system.
		 */
		CSystemBase *							GetSystem() { return m_psbSystem; }

		/**
		 * Gets the current system.
		 *
		 * \return Returns a constant pointer to the current console system.
		 */
		const CSystemBase *						GetSystem() const { return m_psbSystem; }

		/**
		 * Determines whether a ROM is loaded or not.
		 *
		 * \return Returns true if the system pointer is valid and the system has a loaded ROM file.
		 */
		bool									IsRomLoaded() const;

		/**
		 * Gets the current render information.
		 *
		 * \return Returns a constant reference to the render state.
		 */
		const LSN_CUR_FILTER_AND_RENDER_TARGET &RenderInfo() const { return m_cfartCurFilterAndTargets; }

		/**
		 * If the render buffer is dirty, a render is performed (PPU buffer -> Filters -> Post-Processing).
		 *	This should be called inside the same critical section/mutex that calls Swap().
		 *
		 * \param _i32Left The left of the display region (GPU only).
		 * \param _i32Top The top of the display region (GPU only).
		 * \param _ui32FinalW The final display width.
		 * \param _ui32FinalH The final display height.
		 */
		void									Render( int32_t _i32Left, int32_t _i32Top, uint32_t _ui32FinalW, uint32_t _ui32FinalH );

		/**
		 * Swaps PPU render targets and switches to the next filter if a new filter has been set.
		 *	Should be called inside the same citical section/mutex as Render().
		 *
		 * \param _bActuallySwap If true, the source buffer is swapped.  Set to false to re-render the previous source buffer. 
		 */
		void									Swap( bool _bActuallySwap = true );

		/**
		 * Prepares a black frame (palette entry 0x0F) for the next Render():  a temporary buffer in the input format of the selected filter
		 *	(the pending one if a filter change is pending), filled with black, becomes the render target and the selected filter renders
		 *	it.  Unless forced, does nothing once anything has been rendered (it is then only for start-up).  Should be called inside the
		 *	same citical section/mutex as Render().
		 *
		 * \param _bForce If true, the black frame is prepared even if something has already been rendered.
		 * \return Returns true if a black frame was prepared.
		 */
		bool									PrepareBlankFrame( bool _bForce = false );

		/**
		 * Shows the selected filter right away after a filter change (or a change to the settings of the filter), so that the window never
		 *	shows the leftovers of another filter.  If no ROM has made a frame yet, the new filter renders black (palette entry 0x0F).
		 *	Otherwise, if the new filter takes the same PPU output (format and size) as the filter that rendered the last frame, the last
		 *	frame is passed to the new filter and rendered again; if not, the new filter renders black (and the PPU writes the rest of the
		 *	current frame over black).  Call only while the emulation thread is stopped (or no ROM is loaded), inside the same critical
		 *	section/mutex as Render().
		 *
		 * \return Returns true if there is something to draw.
		 **/
		bool									ShowFilterChange();

		/**
		 * Prepares the frame on screen to be drawn again without changing filters (after the window or its swap chain changed size, entered
		 *	or left full screen, or was uncovered):  black (palette entry 0x0F) if no ROM has made a frame yet, otherwise the last PPU output
		 *	through the filter that rendered it.  Should be called inside the same citical section/mutex as Render().
		 *
		 * \return Returns true if there is something to draw.
		 **/
		bool									RefreshFrame();

		/**
		 * Determines if swapping is safe (the new filter has all of the same inputs as the current filter).
		 * 
		 * \return Returns true if the queued filter has all of the same inputs (format, bit depth, dimensions, etc.) as the current filter.
		 **/
		bool									SwapIsSafe();

		/**
		 * Makes the filter set by SetCurFilter() current without waiting for the next frame (Swap()), so that a paused game shows the new
		 *	filter (and the changes made to its settings).  The last frame is copied into the new filter's render targets, flipped if the
		 *	filters want their input flipped differently.  Call only while the emulation thread is stopped or the game is paused, inside the
		 *	same critical section/mutex as Render() and Swap().
		 *
		 * \return Returns true if a pending filter was made current.  Returns false if no filter is pending or if the new filter takes
		 *	input that differs from the last frame (its format or size), in which case the change happens at the next Swap() as usual.
		 **/
		bool									CommitPendingFilter();

		/**
		 * Dirties the render flag.  Allow re-rendering of the last frame.
		 **/
		void									DirtyRender() {
			m_cfartCurFilterAndTargets.ui16Bits = uint16_t( m_cfartCurFilterAndTargets.pfbCurFilter->OutputBits() );
			m_cfartCurFilterAndTargets.ui32Width = m_cfartCurFilterAndTargets.pfbCurFilter->OutputWidth();
			m_cfartCurFilterAndTargets.ui32Height = m_cfartCurFilterAndTargets.pfbCurFilter->OutputHeight();
			m_cfartCurFilterAndTargets.ui32Stride = uint32_t( m_cfartCurFilterAndTargets.pfbCurFilter->OutputStride() );
			m_cfartCurFilterAndTargets.bDirty = true;
		}

		/**
		 * Starts or stops capturing each rendered frame into the video-capture buffer (CaptureBuffer()).  Software output is captured as it
		 *	is blitted to the screen; GPU output is captured from the swap chain.  Must be called from the thread that calls Render().
		 *
		 * \param _bCapture If true, rendered frames are captured; if false, capturing stops and the last captured frame is kept.
		 **/
		void									SetVideoCapture( bool _bCapture ) {
			if ( _bCapture && !m_bCaptureVideo ) { m_cbVideoCapture.Reset(); }
			m_bCaptureVideo = _bCapture;
		}

		/**
		 * Determines whether rendered frames are being captured.
		 *
		 * \return Returns true if rendered frames are being captured into CaptureBuffer().
		 **/
		inline bool								IsCapturingVideo() const { return m_bCaptureVideo; }

		/**
		 * Gets the video-capture buffer, which holds the most recently captured frame.
		 *
		 * \return Returns a constant reference to the video-capture buffer.
		 **/
		inline const LSN_CAPTURE_BUFFER &		CaptureBuffer() const { return m_cbVideoCapture; }

		/**
		 * Starts exporting a movie with the current video-export options:  checks FFmpeg and the selected format, starts capturing
		 *	rendered frames, and starts receiving the APU's output samples.  Must be called while the emulation thread is stopped, from the
		 *	thread that calls Render().
		 * 
		 * \param _wsError Receives an error message on failure.
		 * \return Returns true if exporting started.
		 **/
		bool									StartVideoExport( std::wstring &_wsError, bool _bForInputMovie = false );

		/**
		 * Stops exporting a movie and waits for FFmpeg to finish the file.  Must be called while the emulation thread is stopped, from the
		 *	thread that calls Render().
		 * 
		 * \param _wsError Receives an error message on failure (including an earlier failure that ended the export).
		 * \return Returns true if every movie file was finished without error.
		 **/
		bool									StopVideoExport( std::wstring &_wsError );

		/**
		 * Determines whether a movie is being exported.
		 * 
		 * \return Returns true between StartVideoExport() and StopVideoExport().
		 **/
		inline bool								IsExportingVideo() const { return m_veExporter.IsActive(); }

		/**
		 * Determines whether a recording has been started but is waiting for its start condition (no frame has been recorded yet).  Call
		 *	from the thread that calls Render().
		 * 
		 * \return Returns true if exporting has started but is waiting for the start frame.
		 **/
		inline bool								IsVideoExportPending() const {
			return m_veExporter.IsActive() && m_scExportStart != LSN_VIDEO_EXPORT_OPTIONS::LSN_VSC_NONE && !m_bExportVideoStarted;
		}

		/**
		 * Called on the emulation thread at the end of each frame (before the frame is swapped) while exporting.  Waits until the previous
		 *	frame has been rendered and captured (so that no frame is ever skipped), then passes the captured frames and audio to FFmpeg,
		 *	waiting if FFmpeg is behind.
		 * 
		 * \return Returns false if the export has failed or its end condition has been met; call StopVideoExport() (from the rendering
		 *	thread) to finish it and get any error.
		 **/
		bool									VideoExportFrameBoundary();

		/**
		 * Called on the rendering thread after each Render() (and after any capture that follows it, such as
		 *	CDx9FilterBase::CaptureBackBuffer()).  Passes the newly captured frame to the exporter and lets the emulation thread continue.
		 **/
		void									FinishRenderedFrame();

		/**
		 * Asks for a screenshot:  the next frame that is rendered is captured (as frames are for movies) and saved as a PNG file in the
		 *	Screenshots folder (see DefaultScreenshotsFolder()) on a background thread.  The file carries an ICC profile that describes the
		 *	host display settings.  Can be called from any thread.  If no new frame is coming (such as while paused), the front end should
		 *	call RefreshFrame() (inside the render critical section/mutex) and redraw.
		 **/
		void									RequestScreenshot() { m_abScreenshotRequested = true; }

		/**
		 * Saves the most recently captured frame as a screenshot on a background thread once a new frame has been captured since the
		 *	screenshot was requested (a late GPU capture is read at once).  Gives up if nothing is captured after many calls.  Call on the
		 *	rendering thread after each Render() and anything that follows it (such as CDx9FilterBase::CaptureBackBuffer() or
		 *	CVulkanFilterBase::Present()), inside the same critical section/mutex as Render().
		 **/
		void									FinishScreenshot();

		/**
		 * Exports the composite video signal of the last complete frame (every dot, including sync, blanking, color burst, and borders) to
		 *	the Signals folder (see DefaultSignalsFolder()) on a background thread:  a .u16 file for cvbs-decode, a .f32 file with the exact
		 *	levels, and a .json file describing them.  Can be called from any thread.
		 * 
		 * \return Returns false if no ROM is loaded or fewer than 2 frames have been emulated since the last reset.
		 **/
		bool									ExportPpuSignal();

		/**
		 * Determines whether the emulation thread is waiting for a frame to be rendered so that it can be exported.
		 * 
		 * \return Returns true if exporting and a swapped frame has not yet been rendered.
		 **/
		bool									ExportFramePending() const;

		/**
		 * Makes the waits in VideoExportFrameBoundary() return immediately (true) or restores normal waiting (false).  Set while stopping the
		 *	emulation thread.
		 * 
		 * \param _bAbort Whether to abort waits.
		 **/
		void									SetVideoExportAbort( bool _bAbort );

		/** A function that asks the rendering thread to draw (again). */
		typedef void (*							PfExportRedraw)( void * _pvParm );

		/**
		 * Sets the function VideoExportFrameBoundary() calls while it waits for a frame to be rendered, to ask the rendering thread to draw
		 *	(again).  A draw that could not render (no swap chain while a window changes size or goes full-screen, a lost device) is
		 *	otherwise never retried, because the next request comes only with the next frame, which waits for this one.
		 * 
		 * \param _pfFunc The function, or nullptr.
		 * \param _pvParm The parameter passed to _pfFunc.
		 **/
		void									SetExportRedrawFunc( PfExportRedraw _pfFunc, void * _pvParm ) {
			m_pfExportRedraw = _pfFunc;
			m_pvExportRedrawParm = _pvParm;
		}

		/**
		 * Gets the current audio output rate:  the sample box's output rate, or the audio device's rate if the sample box has not been
		 *	initialized.
		 * 
		 * \return Returns the audio output rate in Hz.
		 **/
		uint32_t								AudioOutputHz();

		/**
		 * Loads a ROM.
		 *
		 * \param _vRom The in-memory ROM file.
		 * \param _s16Path The full path to the ROM.
		 * \param _pmRegion The region to use when loading the ROM.  If LSN_PM_UNKNOWN, the ROM data is used to determine the region.
		 * \return Returns true if the ROM was loaded successfully.
		 */
		bool									LoadRom( const std::vector<uint8_t> &_vRom, const std::u16string &_s16Path, LSN_PPU_METRICS _pmRegion = LSN_PM_UNKNOWN );

		/**
		 * Closes the current ROM.
		 **/
		void									CloseRom();

		/**
		 * Pauses the current ROM.
		 **/
		void									PauseRom();

		/**
		 * Unpauses the current ROM.
		 **/
		void									UnpauseRom();

		/**
		 * Toggles the current ROM's pause state.
		 **/
		void									TogglePauseRom();

		/**
		 * Determines whether the ROM is paused or not.
		 * 
		 * \return Returns true if the ROM is paused.
		 **/
		bool									RomIsPaused() const;

		/**
		 * Resets the ROM.
		 **/
		void									ResetRom();

		/**
		 * Resets the ROM.
		 **/
		void									PowerCycle();

		/**
		 * Applies controller settings to the applied input peripherals.  Pointers to the given USB controllers can be stored but
		 *	must be cleared when DestroyControllers() is called.
		 * 
		 * \param _vControllers The registered controllers.
		 * \return Returns true if all inputs were assigned correctly.
		 **/
		bool									ApplyInputs( const std::vector<lsn::CUsbControllerBase *> &_vControllers );

		/**
		 * Called when the source controller storage is about to be deleted.  Any references to them should be removed.
		 **/
		void									DestroyControllers();

		/**
		 * Updates inputs based off settings. Peripherals are created and buttons are assigned (ApplyInputs() is called).
		 * 
		 * \param _vControllers The registered controllers.
		 * \return Returns true if the peripherals were allocated and buttons assigned.
		 **/
		bool									UpdatePeripherals( const std::vector<lsn::CUsbControllerBase *> &_vControllers );

		/**
		 * Handles writes to $4016.
		 * 
		 * \param _ui8Value The value being written.  If it is 1, inputs are polled.
		 * \param _bPoll If false, the inputs are not read and the peripherals report that nothing is pressed.
		 **/
		void									Write4016( uint8_t _ui8Value, bool _bPoll = true );

		 /**
		  * Handles reads from $4016. Passes off to peripherals to get the return value.
		  * 
		  * \return Returns the value to be returned from reading register $4016.
		  **/
		uint8_t									Read4016();

		/**
		  * Handles reads from $4017. Passes off to peripherals to get the return value.
		  * 
		  * \return Returns the value to be returned from reading register $4017.
		  **/
		uint8_t									Read4017();

		/**
		 * Starts playing an input-playback file:  power-cycles the console and sets its RAM first if asked, and starts recording a video if
		 *	asked (the recording stops by itself when the movie ends).  Must be called while the emulation thread is stopped, from the thread
		 *	that calls Render().
		 *
		 * \param _imMovie The movie to play.  It is moved into the player.
		 * \param _imoOptions How to play it.
		 * \param _wsError Receives an error message on failure.
		 * \return Returns true if playback started.  If only the recording failed to start, playback has still started.
		 **/
		bool									StartInputMovie( CInputMovie &&_imMovie, const LSN_INPUT_MOVIE_OPTIONS &_imoOptions, std::wstring &_wsError );

		/**
		 * Stops playing an input-playback file.  The controllers go back to the host's inputs.  A recording started with the movie is not
		 *	stopped; call StopVideoExport() for that (InputMovieOwnsExport() tells whether it was started with the movie).
		 **/
		void									StopInputMovie();

		/**
		 * Determines whether an input-playback file is playing.
		 *
		 * \return Returns true if an input-playback file is playing.
		 **/
		inline bool								IsPlayingInputMovie() const { return m_impMoviePlayer.IsActive(); }

		/**
		 * Determines whether the current video recording was started with the input-playback file.
		 *
		 * \return Returns true if the current video recording was started with the input-playback file.
		 **/
		inline bool								InputMovieOwnsExport() const { return m_bInputMovieOwnsExport && m_veExporter.IsActive(); }

		/**
		 * Gets the movie being played (or last played).
		 *
		 * \return Returns the movie being played.
		 **/
		inline const CInputMovie &				InputMovie() const { return m_impMoviePlayer.Movie(); }

		/**
		 * Gets the row of the movie in effect (negative before the movie starts).
		 *
		 * \return Returns the row of the movie in effect.
		 **/
		inline int64_t							InputMovieRow() const { return m_psbSystem ? m_impMoviePlayer.Row( m_psbSystem->GetVBlankCount() ) : 0; }

		/**
		 * Gets and clears the flag that is set when a movie plays to its end.
		 *
		 * \return Returns true if a movie has played to its end since the last call.
		 **/
		inline bool								TakeInputMovieEnded() { return m_abInputMovieEnded.exchange( false ); }

		/**
		 * Called on the emulation thread by the display host at the end of each frame's picture (from its Swap()).  Ends playback at the
		 *	end of the movie and asks the system to stop ticking if a Reset or Power command is due at the next vertical blank.
		 **/
		void									InputMovieFrameEnd();

		/**
		 * Called on the emulation thread before each Tick() of the system:  carries out a Reset or Power command found by
		 *	InputMovieFrameEnd().
		 **/
		void									InputMovieTick();

		/**
		 * Sets the CPU's internal RAM to a pattern.
		 *
		 * \param _rpPattern The pattern.
		 * \param _vCustom The bytes of CInputMovie::LSN_RP_CUSTOM.
		 **/
		void									SetCpuRam( CInputMovie::LSN_RAM_PATTERN _rpPattern, const std::vector<uint8_t> &_vCustom );

		/**
		 * Loads the current ROM again from its file image without loading or saving its battery-backed save, so that the cartridge starts
		 *	blank, as emulators clear it before playing an input-playback file.  The save file on disk is left as it was, and it is not
		 *	written again until a ROM is loaded normally.
		 *
		 * \return Returns true if the ROM was loaded again.
		 **/
		bool									ReloadRomWithoutBatteryFiles();

		/**
		 * Gets the program options.
		 *
		 * \return Returns a constant reference to the program options.
		 */
		const LSN_OPTIONS &						Options() const { return m_oOptions; }

		/**
		 * Gets the program options.
		 *
		 * \return Returns a reference to the program options.
		 */
		LSN_OPTIONS &							Options() { return m_oOptions; }

		/**
		 * Gets the vector of recent ROM files loaded.
		 * 
		 * \return Returns a constant vector to the most recently loaded ROM files.
		 **/
		const std::vector<std::u16string> &		RecentFiles() const { return m_vRecentFiles; }

		/**
		 * Adds or move to the top a given file path.
		 * 
		 * \param _s16Path The file path to add or move to the top.
		 **/
		void									AddPath( const std::u16string &_s16Path );

		/**
		 * Clears the list of recent ROM files.
		 **/
		void									ClearRecentFiles() { m_vRecentFiles.clear(); }

		/**
		 * Applies the current audio options.
		 **/
		void									ApplyAudioOptions();

		/**
		 * Sets whether BeesNES is in the background (the speakers then get the background volume).  The state is kept and given to
		 *	every system that is created later.
		 * 
		 * \param _bInBg True if BeesNES is in the background.
		 **/
		void									SetInBackground( bool _bInBg ) {
			m_bInBackground = _bInBg;
			if ( m_psbSystem ) { m_psbSystem->SetInBackground( _bInBg ); }
		}

		/**
		 * Gets a reference to the Cheat Manager.
		 * 
		 * \return Returns a reference to the Cheat Manager.
		 **/
		CCheatManager &							CheatManager() { return m_cmCheatManager; }

		/**
		 * Gets a constant reference to the Cheat Manager.
		 * 
		 * \return Returns a constant reference to the Cheat Manager.
		 **/
		const CCheatManager &					CheatManager() const { return m_cmCheatManager; }

		/**
		 * Gets a reference to the Hotkey Manager.
		 * 
		 * \return Returns a reference to the Hotkey Manager.
		 **/
		CHotkeyManager &						HotkeyManager() { return m_hmHotkeyManager; }

		/**
		 * Gets a constant reference to the Hotkey Manager.
		 * 
		 * \return Returns a constant reference to the Hotkey Manager.
		 **/
		const CHotkeyManager &					HotkeyManager() const { return m_hmHotkeyManager; }

		/**
		 * Gets the default folder for cheats.
		 * 
		 * \return Returns the default folder where default cheats can be found.
		 **/
		static std::wstring						DefaultCheatsFolder();

		/**
		 * Gets the folder for turbo patterns (Turbo next to the executable, or Presets/Turbo in the data folder).
		 * 
		 * \return Returns the folder in which turbo-pattern presets are saved, with a trailing separator.
		 **/
		static std::wstring						DefaultTurboFolder();

		/**
		 * Gets the turbo-pattern presets.
		 * 
		 * \return Returns a reference to the turbo-pattern presets.
		 **/
		inline CTurboPatterns &					TurboPatterns() { return m_tpTurboPatterns; }

		/**
		 * Applies the current palette:  loads it, bakes its CRT gamma curve, its CRT color space, and the monitor settings into it, and
		 *	sends it to the software palette and to the GPU palette filters (see BakedPalette() and UpdateGpuPalette()).
		 * 
		 * \return Returns true if a palette was opened.
		 **/
		bool									ApplyPaletteOptions();

		/**
		 * Gets the loaded palette with the CRT gamma curve (and its CRT1 parameters), the CRT color space, and (optionally) the monitor
		 *	gamma curve baked in, so that the palette filters need no gamma or color-space pass at run time.
		 * 
		 * \param _bEncode If true, the colors are encoded with the monitor gamma curve (for the software palette); otherwise they are
		 *	left in linear light (for the GPU palette filters, which encode them at the end of their pipelines).
		 * \return Returns the 512 colors of the palette in the color space of the monitor, or an empty vector if no palette is loaded.
		 **/
		CNesPalette::PaletteF64					BakedPalette( bool _bEncode );

		/**
		 * Gets a palette with a CRT gamma curve (and its CRT1 parameters), a CRT color space, and (optionally) a monitor gamma curve baked in.
		 * 
		 * \param _npPalette The loaded palette.  Its CRT1 parameters are set from _gfoPalette.
		 * \param _gCrtGamma The CRT gamma curve of the palette.
		 * \param _gfoPalette The palette-filter settings (the CRT color space and the CRT1 parameters).
		 * \param _dsDisplay The settings of the monitor.
		 * \param _bEncode If true, the colors are encoded with the monitor gamma curve; otherwise they are left in linear light.
		 * \return Returns the 512 colors of the palette in the color space of the monitor, or an empty vector if no palette is loaded.
		 **/
		static CNesPalette::PaletteF64			BakePalette( CNesPalette &_npPalette, CNesPalette::LSN_GAMMA _gCrtGamma, const LSN_GPU_FILTER_OPTIONS &_gfoPalette,
			const CColorSpace::LSN_DISPLAY_SETTINGS &_dsDisplay, bool _bEncode );

		/**
		 * Gets the default folder for palettes.
		 * 
		 * \return Returns the default folder where default palettes can be found.
		 **/
		static std::wstring						DefaultPaletteFolder();

		/**
		 * Gets the default NTSC palette path.
		 * 
		 * \return Return the default NTSC palette path.
		 **/
		static std::wstring						DefaultNtscPalette() {
			return DefaultPaletteFolder() + L"2C02G_wiki.fpal";
		}

		/**
		 * Gets the default PAL palette path.
		 * 
		 * \return Return the default PAL palette path.
		 **/
		static std::wstring						DefaultPalPalette() {
			return DefaultPaletteFolder() + L"2C07_wiki.fpal";
		}

		/**
		 * Gets the default NTSC-J palette path.
		 * 
		 * \return Return the default NTSC-J palette path.
		 **/
		static std::wstring						DefaultNtscJPalette() {
			return DefaultPaletteFolder() + L"2C02G_phs_aps_ela_applysrgb_NTSC-J.fpal";
		}

		/**
		 * Gets the default folder for exported movies.
		 * 
		 * \return Returns the default folder into which movies are exported.
		 **/
		static std::wstring						DefaultMoviesFolder();

		/**
		 * Gets the folder for screenshots:  Screenshots next to the executable on Windows, ~/Pictures/BeesNES/Screenshots on macOS and Linux.
		 * 
		 * \return Returns the folder into which screenshots are saved, including the trailing separator.
		 **/
		static std::wstring						DefaultScreenshotsFolder();

		/**
		 * Gets the folder for exported PPU signals:  Signals next to the executable on Windows, ~/Documents/BeesNES/Signals on macOS and Linux.
		 * 
		 * \return Returns the folder into which PPU signals are exported, including the trailing separator.
		 **/
		static std::wstring						DefaultSignalsFolder();

		/**
		 * Gets the folder into which movies are exported:  the folder set in the video-export options, or the default Movies folder if none
		 *	is set.
		 * 
		 * \return Returns the movie folder, including the trailing separator.
		 **/
		std::wstring							MovieFolder() const;

		/** The folders into which the emulator saves files. */
		enum LSN_OUTPUT_FOLDER {
			LSN_OF_MOVIES,																			/**< MovieFolder(). */
			LSN_OF_SCREENSHOTS,																		/**< DefaultScreenshotsFolder(). */
			LSN_OF_SIGNALS,																			/**< DefaultSignalsFolder(). */
			LSN_OF_DATA,																			/**< The folder of the settings, presets, cheats and saves (GetFolder()). */
		};

		/**
		 * Gets one of the folders into which the emulator saves files, creating it if it does not exist yet (so that it can be opened in
		 *	Explorer/Finder before anything has been saved).
		 * 
		 * \param _ofFolder The folder to get.
		 * \return Returns the folder, including the trailing separator, or an empty string if it could not be created.
		 **/
		std::wstring							PrepareOutputFolder( LSN_OUTPUT_FOLDER _ofFolder ) const;

		/**
		 * Gets the frame rate of the current console.
		 * 
		 * \return Returns the frame rate of the current console as a fraction.
		 **/
		CVideoExporter::LSN_RATE				ConsoleFrameRate() const;

		/**
		 * Generates a movie file name from the current local date and time, in the form BeesNES_DD-MM-YYYY_HH-MM-SS.  The name has no
		 *	folder and no extension.
		 * 
		 * \return Returns the generated movie file name.
		 **/
		std::wstring							MovieFileName() const;

		/**
		 * Prepares the path to which to export a new movie.  The Movies folder is created if it does not exist, and the returned path
		 *	(folder, MovieFileName(), and the extension of the current video-export format) names a file that does not yet exist.
		 * 
		 * \return Returns the full path of the new movie file or an empty string if the Movies folder could not be created.
		 **/
		std::wstring							PrepareMoviePath() const;

		/**
		 * Gets a reference to the current palette.
		 * 
		 * \return Returns a reference to the current palette.
		 **/
		CNesPalette &							Palette() { return m_npPalette; }

		/**
		 * Gets a constant reference to the current palette.
		 * 
		 * \return Returns a constant reference to the current palette.
		 **/
		const CNesPalette &						Palette() const { return m_npPalette; }

		/**
		 * Gets the CRT palette gamma.
		 * 
		 * \return Returns the CRT palette gamma.
		 **/
		CNesPalette::LSN_GAMMA					PaletteCrtGamma() const { return m_gCrtGamma[m_pmSystem]; }

		/**
		 * Gets the monitor palette gamma.
		 * 
		 * \return Returns the monitor palette gamma.
		 **/
		CNesPalette::LSN_GAMMA					PaletteMonitorGamma() const { return m_gMonitorGamma; }

		/**
		 * Updates the GPU palette for GPU-enabled palette rendering.  The palette is sent in linear light with its CRT gamma curve and
		 *	color space baked in (see BakedPalette()).
		 **/
		void									UpdateGpuPalette();

		/**
		 * Shuts down the emulator.  Needs to happen outside of the destructor in order for some inheritance parts to work properly.
		 **/
		void									ShutDown();

		/**
		 * Gets the black level for a given system.
		 * 
		 * \param _pmSystem The system whose black level to get.
		 * \return Returns the black level for the given system.
		 **/
		static float							SystemBlackLevel( LSN_PPU_METRICS _pmSystem ) {
			switch ( _pmSystem ) {
				case LSN_PM_NTSC_M : {}				LSN_FALLTHROUGH
				case LSN_PM_NTSC_J : {}				LSN_FALLTHROUGH
				case LSN_PM_PALM : { return 0.312f; }
			}
			return 0.0f;
		}

		/**
		 * Gets the white level for a given system.
		 * 
		 * \param _pmSystem The system whose white level to get.
		 * \return Returns the white level for the given system.
		 **/
		static float							SystemWhiteLevel( LSN_PPU_METRICS /*_pmSystem*/ ) {
			return 1.1f;
		}


	protected :
		// == Members.
		/** The output scale. */
		double									m_dScale;
		/** The output ratio. */
		double									m_dRatio;
		/** Used to derive m_dRatio. */
		double									m_dRatioActual;
		/** The current/next filter/render target. */
		LSN_CUR_FILTER_AND_RENDER_TARGET		m_cfartCurFilterAndTargets;
		/** The black frame drawn at start-up (see PrepareBlankFrame()); it stays the render target until the first Swap(). */
		std::vector<uint8_t>					m_vBlankFrame;
		/** Set once a ROM has made a frame (Swap() with a real frame), after which a filter change shows the last frame instead of black. */
		bool									m_bHaveRomFrame = false;
		/** The most recently captured frame, filled by Render() while capturing video. */
		LSN_CAPTURE_BUFFER						m_cbVideoCapture;
		/** True while capturing video. */
		bool									m_bCaptureVideo = false;
		/** Set by RequestScreenshot() (on any thread); Render() starts the screenshot. */
		std::atomic<bool>						m_abScreenshotRequested = false;
		/** True on the rendering thread while a screenshot waits for its frame to be captured. */
		bool									m_bScreenshotPending = false;
		/** The capture count of m_cbVideoCapture when the pending screenshot started (a new capture is the screenshot). */
		uint64_t								m_ui64ScreenshotCaptures = 0;
		/** The number of times FinishScreenshot() has found no new capture for the pending screenshot. */
		uint32_t								m_ui32ScreenshotWaits = 0;
		/** True if the last frame rendered for the pending screenshot came from a GPU filter. */
		bool									m_bScreenshotGpu = false;
		/** The host display settings when the last frame for the pending screenshot was rendered. */
		CColorSpace::LSN_DISPLAY_SETTINGS		m_dsScreenshot;
		/** Saves the last screenshot. */
		std::thread								m_tScreenshot;
		/** Saves the last exported PPU signal. */
		std::thread								m_tSignalExport;
		/** Guards m_tSignalExport (ExportPpuSignal() can be called from any thread). */
		std::mutex								m_mSignalExport;
		/** Streams frames and audio to FFmpeg. */
		CVideoExporter							m_veExporter;
		/** Incremented each time a frame is swapped while exporting. */
		std::atomic<uint64_t>					m_aui64ExportSwapId = 0;
		/** The swap ID of the last frame that has been rendered and captured. */
		std::atomic<uint64_t>					m_aui64ExportDoneId = 0;
		/** The swap ID of the frame rendered by the last Render() (read by FinishRenderedFrame()). */
		uint64_t								m_ui64ExportRenderedId = 0;
		/** The capture count of the last frame given to the exporter. */
		uint64_t								m_ui64ExportLastCapture = 0;
		/** The PPU frame of the last frame given to the exporter (a re-render of the same frame is not exported twice). */
		uint64_t								m_ui64ExportLastPpuFrame = ~0ULL;
		/** The APU whose output samples go to the exporter. */
		CApuBase *								m_pabExportApu = nullptr;
		/** Guards the wait for a frame to be rendered. */
		std::mutex								m_mExportWait;
		/** Signaled when a frame has been rendered. */
		std::condition_variable					m_cvExportWait;
		/** Makes the wait for a frame to be rendered return immediately. */
		std::atomic<bool>						m_abExportAbort = false;
		/** The number of frames rendered in a row without producing a capture. */
		uint32_t								m_ui32ExportMissedCaptures = 0;
		/** The number of PPU frames that were never exported (should always be 0). */
		uint64_t								m_ui64ExportDroppedFrames = 0;
		/** The first PPU frame that was never exported. */
		uint64_t								m_ui64ExportFirstDropped = 0;
		/** Set by Render() when it renders a new frame while exporting. */
		bool									m_bExportRenderPending = false;
		/** The folder into which the movies of the current export are written (copied from the options when exporting starts). */
		std::wstring							m_wsExportFolder;
		/** The PPU frame at which the current export starts (LSN_VIDEO_EXPORT_OPTIONS::LSN_VSC_START_AT_FRAME). */
		uint64_t								m_ui64ExportStartFrame = 0;
		/** The PPU frame before which the current export ends (LSN_VIDEO_EXPORT_OPTIONS::LSN_VEC_END_AT_FRAME). */
		uint64_t								m_ui64ExportEndFrame = 0;
		/** The number of frames after which the current export ends (LSN_VIDEO_EXPORT_OPTIONS::LSN_VEC_DURATION). */
		uint64_t								m_ui64ExportDurationFrames = 0;
		/** The number of frames given to the exporter since exporting started. */
		uint64_t								m_ui64ExportSubmitted = 0;
		/** Set on the emulation thread once the start frame has been emulated (immediately if there is no start condition). */
		std::atomic<bool>						m_abExportStarted = false;
		/** Set once the end condition has been met; no more frames are exported and the export is to be stopped. */
		std::atomic<bool>						m_abExportEndReached = false;
		/** The PPU frame before which a recording started with an input-playback file ends (~0 until the movie ends). */
		std::atomic<uint64_t>					m_aui64InputMovieExportEnd = ~0ULL;
		/** Set when an input-playback file plays to its end. */
		std::atomic<bool>						m_abInputMovieEnded = false;
		/** The current recording was started with the input-playback file. */
		bool									m_bInputMovieOwnsExport = false;
		/** The input-playback player. */
		CInputMoviePlayer						m_impMoviePlayer;
		/** The last value written to OUT0-OUT2 ($4016), to detect controller latches. */
		uint8_t									m_ui8LastOut0 = 0;
		/** The RAM pattern of the movie being played (for its Power commands). */
		CInputMovie::LSN_RAM_PATTERN			m_rpInputMovieRam = CInputMovie::LSN_RP_EMULATOR;
		/** The custom RAM pattern of the movie being played. */
		std::vector<uint8_t>					m_vInputMovieRam;
		/** The file image of the loaded ROM, for ReloadRomWithoutBatteryFiles(). */
		std::vector<uint8_t>					m_vRomImage;
		/** The path of the loaded ROM. */
		std::u16string							m_u16RomPath;
		/** The region with which the loaded ROM was loaded. */
		LSN_PPU_METRICS							m_pmRomRegion = LSN_PPU_METRICS::LSN_PM_UNKNOWN;
		/** The next LoadRom() neither loads nor saves battery-backed saves. */
		bool									m_bLoadRomWithoutBatteryFiles = false;
		/** The video format of the current export (copied from the options when exporting starts). */
		LSN_VIDEO_FORMAT						m_vfExportFormat = LSN_VF_H264;
		/** When the current export starts. */
		LSN_VIDEO_EXPORT_OPTIONS::LSN_START_CONDITION
												m_scExportStart = LSN_VIDEO_EXPORT_OPTIONS::LSN_VSC_NONE;
		/** When the current export ends by itself. */
		LSN_VIDEO_EXPORT_OPTIONS::LSN_END_CONDITION
												m_ecExportEnd = LSN_VIDEO_EXPORT_OPTIONS::LSN_VEC_NONE;
		/** Set on the rendering thread once the first frame has been given to the exporter. */
		bool									m_bExportVideoStarted = false;
		/** Asks the rendering thread to draw while VideoExportFrameBoundary() waits. */
		PfExportRedraw							m_pfExportRedraw = nullptr;
		/** The parameter passed to m_pfExportRedraw. */
		void *									m_pvExportRedrawParm = nullptr;
		/** The standard RGB filter. */
		CRgb24Filter							m_r24fRgb24Filter;
		/** L. Spiro's NTSC filter. */
		CNtscLSpiroFilter						m_nbfLSpiroNtscFilter;
		/** L. Spiro's PAL filter. */
		CPalLSpiroFilter						m_nbfLSpiroPalFilter;
		/** L. Spiro's Dendy filter. */
		CPalLSpiroFilter						m_nbfLSpiroDendyFilter;
		/** L. Spiro's PAL-M filter. */
		CPalLSpiroFilter						m_nbfLSpiroPalMFilter;
		/** L. Spiro's PAL-N filter. */
		CPalLSpiroFilter						m_nbfLSpiroPalNFilter;
		/** Blargg's NTSC filter. */
		CNtscBlarggFilter						m_nbfBlarggNtscFilter;
		/** EMMIR (LMP88959)'s NTSC-CRT filter. */
		CNtscCrtFullFilter						m_ncfEmmirNtscFullFilter;
		/** EMMIR (LMP88959)'s PAL-CRT filter. */
		CPalCrtFullFilter						m_ncfEmmirPalFullFilter;
		/** The EMMIR (LMP88959) PAL-CRT (full) filter with the PAL-D/K (Dendy) preset. */
		CPalCrtFullFilter						m_ncfEmmirDendyFullFilter;
#ifdef LSN_DX9
		/** Direct3D 9 palette filter. */
		CDx9PaletteFilter						m_d9pfDx9Palette;
		/** Direct3D 9 Blargg NTSC filter. */
		CDx9NtscBlarggFilter					m_d9nbfDx9BlarggNtscFilter;
		/** Direct3D 9 LMP88959 NTSC CTR filter. */
		CDx9NtscCrtFullFilter					m_d9ncfDx9EmmirNtscFullFilter;
		/** Direct3D 9 LMP88959 PAL CTR filter. */
		CDx9PalCrtFullFilter					m_d9ncfDx9EmmirPalFullFilter;
		/** The EMMIR (LMP88959) PAL-CRT (full) filter with the PAL-D/K (Dendy) preset. */
		CDx9PalCrtFullFilter					m_d9ncfDx9EmmirDendyFullFilter;
		/** Direct3D 9 L. Spiro NTSC filter. */
		CDx9NtscLSpiroFilter					m_d9nlsfDx9LSpiroNtsc;
		/** Direct3D 9 L. Spiro PAL filter. */
		CDx9PalLSpiroFilter						m_d9plsfDx9LSpiroPal;
		/** Direct3D 9 L. Spiro Dendy filter. */
		CDx9PalLSpiroFilter						m_d9plsfDx9LSpiroDendy;
		/** Direct3D 9 L. Spiro PAL-M filter. */
		CDx9PalLSpiroFilter						m_d9plsfDx9LSpiroPalM;
		/** Direct3D 9 L. Spiro PAL-N filter. */
		CDx9PalLSpiroFilter						m_d9plsfDx9LSpiroPalN;
		/** Direct3D 9 Blargg NTSC-J filter. */
		CDx9NtscBlarggFilter					m_d9nbfDx9BlarggNtscJFilter;
		/** Direct3D 9 LMP88959 NTSC-J CTR filter. */
		CDx9NtscCrtFullFilter					m_d9ncfDx9EmmirNtscJFullFilter;
		/** Direct3D 9 L. Spiro NTSC-J filter. */
		CDx9NtscLSpiroFilter					m_d9nlsfDx9LSpiroNtscJ;
#endif	// #ifdef LSN_DX9
#ifdef LSN_DX12
		/** Direct3D 12 palette filter. */
		CDx12PaletteFilter						m_d12pfDx12Palette;
		/** Direct3D 12 Blargg NTSC filter. */
		CDx12NtscBlarggFilter					m_d12nbfDx12BlarggNtscFilter;
		/** Direct3D 12 LMP88959 NTSC CTR filter. */
		CDx12NtscCrtFullFilter					m_d12ncfDx12EmmirNtscFullFilter;
		/** Direct3D 12 LMP88959 PAL CTR filter. */
		CDx12PalCrtFullFilter					m_d12ncfDx12EmmirPalFullFilter;
		/** The EMMIR (LMP88959) PAL-CRT (full) filter with the PAL-D/K (Dendy) preset. */
		CDx12PalCrtFullFilter					m_d12ncfDx12EmmirDendyFullFilter;
		/** Direct3D 12 L. Spiro NTSC filter. */
		CDx12NtscLSpiroFilter					m_d12nlsfDx12LSpiroNtsc;
		/** Direct3D 12 L. Spiro PAL filter. */
		CDx12PalLSpiroFilter					m_d12plsfDx12LSpiroPal;
		/** Direct3D 12 L. Spiro Dendy filter. */
		CDx12PalLSpiroFilter					m_d12plsfDx12LSpiroDendy;
		/** Direct3D 12 L. Spiro PAL-M filter. */
		CDx12PalLSpiroFilter					m_d12plsfDx12LSpiroPalM;
		/** Direct3D 12 L. Spiro PAL-N filter. */
		CDx12PalLSpiroFilter					m_d12plsfDx12LSpiroPalN;
		/** Direct3D 12 Blargg NTSC-J filter. */
		CDx12NtscBlarggFilter					m_d12nbfDx12BlarggNtscJFilter;
		/** Direct3D 12 LMP88959 NTSC-J CTR filter. */
		CDx12NtscCrtFullFilter					m_d12ncfDx12EmmirNtscJFullFilter;
		/** Direct3D 12 L. Spiro NTSC-J filter. */
		CDx12NtscLSpiroFilter					m_d12nlsfDx12LSpiroNtscJ;
#endif	// #ifdef LSN_DX12
#ifdef LSN_VULKAN1
		/** Vulkan 1 palette filter. */
		CVulkanPaletteFilter					m_vpfVulkanPalette;
		/** Vulkan 1 Blargg NTSC filter. */
		CVulkanNtscBlarggFilter					m_vnbfVulkanBlarggNtscFilter;
		/** Vulkan 1 LMP88959 NTSC CTR filter. */
		CVulkanNtscCrtFullFilter				m_vncfVulkanEmmirNtscFullFilter;
		/** Vulkan 1 LMP88959 PAL CTR filter. */
		CVulkanPalCrtFullFilter					m_vncfVulkanEmmirPalFullFilter;
		/** The EMMIR (LMP88959) PAL-CRT (full) filter with the PAL-D/K (Dendy) preset. */
		CVulkanPalCrtFullFilter					m_vncfVulkanEmmirDendyFullFilter;
		/** Vulkan 1 L. Spiro NTSC filter. */
		CVulkanNtscLSpiroFilter					m_vnlsfVulkanLSpiroNtsc;
		/** Vulkan 1 L. Spiro PAL filter. */
		CVulkanPalLSpiroFilter					m_vplsfVulkanLSpiroPal;
		/** Vulkan 1 L. Spiro Dendy filter. */
		CVulkanPalLSpiroFilter					m_vplsfVulkanLSpiroDendy;
		/** Vulkan 1 L. Spiro PAL-M filter. */
		CVulkanPalLSpiroFilter					m_vplsfVulkanLSpiroPalM;
		/** Vulkan 1 L. Spiro PAL-N filter. */
		CVulkanPalLSpiroFilter					m_vplsfVulkanLSpiroPalN;
		/** Vulkan 1 Blargg NTSC-J filter. */
		CVulkanNtscBlarggFilter					m_vnbfVulkanBlarggNtscJFilter;
		/** Vulkan 1 LMP88959 NTSC-J CTR filter. */
		CVulkanNtscCrtFullFilter				m_vncfVulkanEmmirNtscJFullFilter;
		/** Vulkan 1 L. Spiro NTSC-J filter. */
		CVulkanNtscLSpiroFilter					m_vnlsfVulkanLSpiroNtscJ;
#endif	// #ifdef LSN_VULKAN1


		/** A filter table. */
		CFilterBase *							m_pfbFilterTable[CFilterBase::LSN_F_TOTAL][LSN_PM_CONSOLE_TOTAL];
		/** The default palettes for each system. */
		CNesPalette								m_npPalette;
		/** The current system type. */
		LSN_PPU_METRICS							m_pmSystem = LSN_PM_NTSC_M;
		/** CRT gamma. */
		CNesPalette::LSN_GAMMA					m_gCrtGamma[LSN_PM_CONSOLE_TOTAL];
		/** Monitor gamma. */
		CNesPalette::LSN_GAMMA					m_gMonitorGamma;
		/** "NONE" post-processing. */
		CPostProcessBase						m_ppbNoPostProcessing;
		/** Bleed post-processing. */
		CBleedPostProcess						m_bppBleedPostProcessing;
		/** A bi-linear post-process filter. */
		CBiLinearPostProcess					m_blppBiLinearPost;
		/** Linear -> sRGB conversion. */
		CSrgbPostProcess						m_sppLinearTosRGBPost;
		/** A post-processing table. */
		CPostProcessBase *						m_pppbPostTable[CPostProcessBase::LSN_PP_TOTAL];
		/** The display host. */
		CDisplayHost *							m_pdhDisplayHost = nullptr;
		/** The input poller. */
		CInputPoller *							m_pipPoller = nullptr;
		/** The NTSC console. */
		CNtscSystem								m_nsNtscSystem;
		/** The NTSC-J (Famicom) console. */
		CNtscJSystem							m_nsNtscJSystem;
		/** The PAL console. */
		CPalSystem								m_nsPalSystem;
		/** The Dendy console. */
		CDendySystem							m_nsDendySystem;
		/** The PAL-M console. */
		CPalMSystem								m_nsPalMSystem;
		/** The PAL-N console. */
		CPalNSystem								m_nsPalNSystem;
		/** The array of console pointers. */
		CSystemBase *							m_psbSystems[LSN_PM_CONSOLE_TOTAL]{};
		/** The console pointer. */
		CSystemBase *							m_psbSystem = nullptr;
		/** The path to the executable folder. */
		std::wstring							m_wsFolder;
		/** The folder of the read-only resources, or empty for the executable's folder (see SetFolders()). */
		static std::filesystem::path			m_pResourceFolder;
		/** The writable folder of the configuration, presets, cheats and saves, or empty for the executable's folder (see SetFolders()). */
		static std::filesystem::path			m_pDataFolder;
		/** The folder for temporary caches, or empty for the system's temporary folder (see SetFolders()). */
		static std::filesystem::path			m_pCacheFolder;

		/** The Cheat Manager. */
		CCheatManager							m_cmCheatManager;
		/** The turbo-pattern presets. */
		CTurboPatterns							m_tpTurboPatterns;
		/** The Hotkey Manager. */
		CHotkeyManager							m_hmHotkeyManager;

		/** The CPU temperature. */
		CCpuTemperatureReader					m_trTemperatureReader;
		
		/** The current post-processing filter. */
		std::vector<CPostProcessBase::LSN_POST_PROCESSES>
												m_vPostProcesses;
		/** A temporary buffer for thread-safe copying of the PPU output for filtering. */
		std::vector<uint8_t>					m_vTmpBuffer;
		/** The attached peripherals. */
		std::vector<std::unique_ptr<IPeripheralBase>>
												m_vPeripherals;
		/** The emulation options. */
		LSN_OPTIONS								m_oOptions;
		
		/** The per-game settings path. */
		std::u16string							m_u16PerGameSettings;

		/** The list of recently opened ROM's. */
		std::vector<std::u16string>				m_vRecentFiles;
		/** The total number of recently opened to allow. */
		uint32_t								m_ui32RecentLimit;

		/** Is this the first time setting the filter? */
		bool									m_bHaveSetFilter = false;

		/** Is BeesNES in the background? */
		bool									m_bInBackground = false;

		/** The raw WAV stream. */
		static CWavFile							m_wfRawStream;
		/** The output-capture WAV stream. */
		static CWavFile							m_wfOutStream;


		// == Functions.
		/**
		 * Updates the current system with render information, display hosts, etc.
		 */
		void									UpdateCurrentSystem();

		/**
		 * Sets the stream-to-file options.
		 * 
		 * \param _stfoStreamOptions The stream-to-file options to set.
		 * \tparam _bIsRaw If true, the options are applied to the raw signal, otherwise to the output.
		 **/
		template <bool _bIsRaw>
		void									SetStreamToFileOptions( const CWavFile::LSN_STREAM_TO_FILE_OPTIONS &_stfoStreamOptions ) {
			uint32_t ui32Hz = _bIsRaw ? static_cast<uint32_t>(std::ceil( m_psbSystem->GetApuHz() )) : _stfoStreamOptions.ui32Hz;
			constexpr uint32_t ui32BufferSize = _bIsRaw ? 1024 * 1024 : 10 * 1024;
			try {
				CWavFile * pwfFile;
				if constexpr ( _bIsRaw ) {
					pwfFile = &m_wfRawStream;
				}
				else {
					pwfFile = &m_wfOutStream;
				}

				std::filesystem::path pAbsolutePath = _stfoStreamOptions.wsPath.size() ? std::filesystem::absolute( std::filesystem::path( _stfoStreamOptions.wsPath ) ) : std::filesystem::path();
				if ( pwfFile->GetStreamData().bStreaming ) {
					// If it is already exporting, determine if it needs to be stopped.
					if ( !_stfoStreamOptions.bEnabled ) {
						pwfFile->StopStream();
						return;
					}
					// Streaming is enabled.
					uint16_t ui16Bits = _stfoStreamOptions.fFormat == CWavFile::LSN_F_IEEE_FLOAT ? 32 : uint16_t( _stfoStreamOptions.ui32Bits );
					// Already streaming and will continue to stream, but maybe some parameters have changed.
					if ( pwfFile->GetStreamData().wsPath != pAbsolutePath.generic_wstring() ||
						pwfFile->GetStreamData().ui16Bits != ui16Bits ||
						pwfFile->GetStreamData().ui16Channels != 1 ||
						pwfFile->GetStreamData().fFormat != _stfoStreamOptions.fFormat ||
						pwfFile->GetStreamData().bDither != _stfoStreamOptions.bDither ) {
						// An entirely new recording should begin.
						if ( !pwfFile->StreamToFile( _stfoStreamOptions, ui32Hz, ui32BufferSize ) ) {
							pwfFile->StopStream();
							return;
						}
					}
					// TODO: Update starting and stopping condition.
				}
				else if ( _stfoStreamOptions.bEnabled ) {
					// Streaming is not being done.  Start a new stream.
					if ( !pwfFile->StreamToFile( _stfoStreamOptions, ui32Hz, ui32BufferSize ) ) {
						pwfFile->StopStream();
						return;
					}
				}
			}
			catch ( ... ) {}
		}

		/**
		 * Loads the settings file.
		 *
		 * \param _sFile The in-memory stream of the settings file.
		 * \return Returns true if the settings file was loaded.
		 */
		bool									LoadSettings( CStream &_sFile );

		/**
		 * Saves the settings file.
		 *
		 * \param _sFile The in-memory stream of the settings file.
		 * \return Returns true if the settings file was saved.
		 */
		bool									SaveSettings( CStream &_sFile );

		/**
		 * Loads input settings.
		 *
		 * \param _ui32Version The file version.
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _ioInputOptions The input options into which to load the settings data.
		 * \return Returns true if the settings data was loaded.
		 */
		bool									LoadInputSettings( uint32_t _ui32Version, CStream &_sFile, LSN_INPUT_OPTIONS &_ioInputOptions );

		/**
		 * Saves input settings.
		 *
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _ioInputOptions The input options to write to the settings data.
		 * \return Returns true if the settings data was saved.
		 */
		bool									SaveInputSettings( CStream &_sFile, const LSN_INPUT_OPTIONS &_ioInputOptions );

		/**
		 * Loads input settings.
		 *
		 * \param _ui32Version The file version.
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _ieInputOptions The input options into which to load the settings data.
		 * \return Returns true if the settings data was loaded.
		 */
		bool									LoadInputSettings( uint32_t _ui32Version, CStream &_sFile, lsn::LSN_INPUT_EVENT &_ieInputOptions );

		/**
		 * Saves input settings.
		 *
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _ieInputOptions The input options to write to the settings data.
		 * \return Returns true if the settings data was saved.
		 */
		bool									SaveInputSettings( CStream &_sFile, const lsn::LSN_INPUT_EVENT &_ieInputOptions );

		/**
		 * Loads the recent-files list.
		 *
		 * \param _ui32Version The file version.
		 * \param _sFile The in-memory stream of the settings file.
		 * \return Returns true if the settings data was loaded.
		 */
		bool									LoadRecentFiles( uint32_t _ui32Version, CStream &_sFile );

		/**
		 * Saves the recent-files list.
		 *
		 * \param _sFile The in-memory stream of the settings file.
		 * \return Returns true if the settings data was saved.
		 */
		bool									SaveRecentFiles( CStream &_sFile );

		/**
		 * Loads audio settings.
		 *
		 * \param _ui32Version The file version.
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _aoAudioOptions The audio options into which to load the settings data.
		 * \return Returns true if the settings data was loaded.
		 */
		bool									LoadAudioSettings( uint32_t _ui32Version, CStream &_sFile, LSN_AUDIO_OPTIONS &_aoAudioOptions );

		/**
		 * Saves audio settings.
		 *
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _aoAudioOptions The audio options to write to the settings data.
		 * \return Returns true if the settings data was saved.
		 */
		bool									SaveAudioSettings( CStream &_sFile, LSN_AUDIO_OPTIONS &_aoAudioOptions );

		/**
		 * Loads audio stream-to-file settings.
		 *
		 * \param _ui32Version The file version.
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _stfoAudioOptions The audio options into which to load the settings data.
		 * \return Returns true if the settings data was loaded.
		 */
		bool									LoadAudioStreamSettings( uint32_t _ui32Version, CStream &_sFile, CWavFile::LSN_STREAM_TO_FILE_OPTIONS &_stfoAudioOptions );

		/**
		 * Saves audio stream-to-file settings.
		 *
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _stfoAudioOptions The audio options to write to the settings data.
		 * \return Returns true if the settings data was saved.
		 */
		bool									SaveAudioStreamSettings( CStream &_sFile, CWavFile::LSN_STREAM_TO_FILE_OPTIONS &_stfoAudioOptions );

		/**
		 * Loads WAV Editor window settings.
		 *
		 * \param _ui32Version The file version.
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _wewoOptions The WAV Editor window settings into which to load the settings data.
		 * \return Returns true if the settings data was loaded.
		 */
		bool									LoadWavEditorWindowSettings( uint32_t _ui32Version, CStream &_sFile, LSN_WAV_EDITOR_WINDOW_OPTIONS &_wewoOptions );

		/**
		 * Saves WAV Editor window settings.
		 *
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _wewoOptions The WAV Editor window settings to write to the settings data.
		 * \return Returns true if the settings data was saved.
		 */
		bool									SaveWavEditorWindowSettings( CStream &_sFile, const LSN_WAV_EDITOR_WINDOW_OPTIONS &_wewoOptions );

		/**
		 * Loads video-export settings.
		 *
		 * \param _ui32Version The file version.
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _veoOptions The video-export settings into which to load the settings data.
		 * \return Returns true if the settings data was loaded.
		 */
		bool									LoadVideoExportSettings( uint32_t _ui32Version, CStream &_sFile, LSN_VIDEO_EXPORT_OPTIONS &_veoOptions );

		/**
		 * Saves video-export settings.
		 *
		 * \param _sFile The in-memory stream of the settings file.
		 * \param _veoOptions The video-export settings to write to the settings data.
		 * \return Returns true if the settings data was saved.
		 */
		bool									SaveVideoExportSettings( CStream &_sFile, const LSN_VIDEO_EXPORT_OPTIONS &_veoOptions );

		/**
		 * Applies the settings shared by all GPU filters (and the host-display settings) to a GPU filter.
		 *
		 * \param _gfbFilter The filter to which to apply the settings.
		 * \param _gfoOptions The settings to apply.
		 * \param _dsDisplay The settings of the host display.
		 */
		static void								ApplyGpuFilterOptions( CGpuFilterBase &_gfbFilter, const LSN_GPU_FILTER_OPTIONS &_gfoOptions, const CColorSpace::LSN_DISPLAY_SETTINGS &_dsDisplay );

		/**
		 * Gets the L. Spiro settings that apply to a filter object, if it is one of the L. Spiro filters.
		 *
		 * \param _pfbFilter The filter object.
		 * \return Returns the L. Spiro settings of the filter or nullptr if it is not an L. Spiro filter.
		 */
		const LSN_LSPIRO_OPTIONS *				LSpiroOptionsOfFilter( const CFilterBase * _pfbFilter ) const;

		/**
		 * Applies L. Spiro settings to an L. Spiro NTSC filter.
		 *
		 * \param _lsnfbFilter The filter to which to apply the settings.
		 * \param _lsoOptions The settings to apply.
		 * \param _bSoftware If true, the software-only settings (phosphor decay) are also applied.
		 */
		static void								ApplyLSpiroOptions( CLSpiroNtscFilterBase &_lsnfbFilter, const LSN_LSPIRO_OPTIONS &_lsoOptions, bool _bSoftware );

		/**
		 * Applies L. Spiro settings to an L. Spiro PAL filter.
		 *
		 * \param _lspfbFilter The filter to which to apply the settings.
		 * \param _lsoOptions The settings to apply.
		 * \param _bSoftware If true, the software-only settings (phosphor decay) are also applied.
		 */
		static void								ApplyLSpiroOptions( CLSpiroPalFilterBase &_lspfbFilter, const LSN_LSPIRO_OPTIONS &_lsoOptions, bool _bSoftware );

		/**
		 * Generates the path of each new movie file for the exporter.
		 *
		 * \param _pvThis A pointer to this object.
		 * \return Returns the path of a new movie file, or an empty string if the Movies folder could not be created.
		 */
		static std::wstring						ExportMoviePath( void * _pvThis );

		/**
		 * Gives the most recently captured frame to the exporter if it is new, and keeps track of any PPU frames that were never captured.
		 * 
		 * \return Returns true if a new capture was found.
		 **/
		bool									ExportLatestCapture();

		/**
		 * Gets a folder for files made by the emulator:  a folder next to the executable on Windows, or a folder in the home folder on macOS
		 *	and Linux.
		 * 
		 * \param _pwcWindows The name of the folder next to the executable (Windows).
		 * \param _pwcMac The path of the folder relative to the home folder (macOS).
		 * \param _pwcLinux The path of the folder relative to the home folder (Linux).
		 * \return Returns the folder, including the trailing separator, or an empty string on failure.
		 **/
		static std::wstring						OutputFolder( const wchar_t * _pwcWindows, const wchar_t * _pwcMac, const wchar_t * _pwcLinux );

		/**
		 * Moves files from older layouts of the data folder into the standard folders:  Turbo/ to Presets/Turbo/, WAVEditor/ to
		 *	Presets/WAVEditor/, and battery saves (.bat) in GameSettings/ to Saves/.  The old converted database (nes20db.lsdb), now
		 *	kept in the cache folder, is deleted.  Nothing that already exists at the destination is replaced.
		 */
		static void								MoveLegacyDataFiles();

		/**
		 * Determines whether a captured frame belongs in the movie according to the start and end conditions.  Called on the rendering
		 *	thread for each new captured frame.  Sets m_abExportEndReached once the end frame is reached.
		 * 
		 * \param _ui64Frame The PPU frame that was captured.
		 * \return Returns true if the frame is to be exported.
		 **/
		bool									ExportFrameWanted( uint64_t _ui64Frame );

		/**
		 * Points the current system's APU's sample output at the exporter (or at nothing).
		 *
		 * \param _bAttach If true, the current APU's samples go to the exporter; if false, no APU's samples do.
		 */
		void									AttachExportApu( bool _bAttach );
	};

}	// namespace lsn
