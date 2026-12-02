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

		void											SetAudioOptions( const LSN_AUDIO_OPTIONS &_aoGlobal );

		void											SetAudioOptions( const LSN_OPTIONS &_oAudio );

		bool											SavePerGameAudio();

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

		static bool										IsVulkanFilter( CFilterBase::LSN_FILTERS _fFilter );

		static CFilterBase::LSN_FILTERS					SoftwareEquivalent( CFilterBase::LSN_FILTERS _fFilter );

		static bool										VulkanAvailable();

		static bool										SetVulkanTarget( void * _pvLayer, uint32_t _ui32W, uint32_t _ui32H );

		void											SetGpuViewport( uint32_t _ui32TargetW, uint32_t _ui32TargetH, int32_t _i32Left, int32_t _i32Top, uint32_t _ui32W, uint32_t _ui32H );

		bool											UsingGpuFilter() const;

		inline bool										IsRomLoaded() const { return m_psbSystem && m_psbSystem->IsRomLoaded(); }

		inline bool										IsRunning() const { return m_tThread.joinable(); }

		uint64_t										FrameCount();

		/**
		 * Pauses or unpauses the loaded ROM.  The state is remembered, so a ROM loaded while paused starts paused.
		 */
		void											TogglePause();

		/**
		 * Determines whether the loaded ROM is paused.
		 *
		 * \return Returns true if a ROM is loaded and paused.
		 */
		bool											IsPaused() const;

		void											Reset();

		void											PowerCycle();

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

		inline LSN_OPTIONS &							Options() { return m_oOptions; }

		inline CTurboPatterns &							TurboPatterns() { return m_tpTurboPatterns; }

		void											SetInputFolders( const std::filesystem::path &_pTurboFolder, const std::filesystem::path &_pGameSettingsFolder );

		void											UpdatePeripherals( const std::vector<CUsbControllerBase *> &_vControllers );

		void											SetInputOptions( const LSN_INPUT_OPTIONS &_ioGlobal, const LSN_INPUT_OPTIONS &_ioThisGame );

		bool											SavePerGameInput();

		inline bool										HasPerGameInput() const { return !m_pPerGameInput.empty(); }

		void											SetResourceFolder( const std::filesystem::path &_pResFolder );

		const LSN_FILTER_REGION_OPTIONS &				FilterOptions( LSN_PPU_METRICS _pmRegion ) const;

		const LSN_PALETTE_OPTIONS &						PaletteOptions( LSN_PPU_METRICS _pmRegion ) const;

		void											ApplyVideoOptions();

		bool											SavePerGameVideo();

		inline bool										HasPerGameVideo() const { return !m_pPerGameVideo.empty(); }

		inline LSN_PPU_METRICS							ActiveRegion() const { return Region(); }

		bool											LoadPaletteFile( CNesPalette &_npPalette, const LSN_PALETTE_OPTIONS &_poOptions, LSN_PPU_METRICS _pmRegion ) const;

		static CNesPalette::PaletteF64					BakePalette( CNesPalette &_npPalette, CNesPalette::LSN_GAMMA _gCrtGamma, const LSN_GPU_FILTER_OPTIONS &_gfoPalette,
			const CColorSpace::LSN_DISPLAY_SETTINGS &_dsDisplay, bool _bEncode );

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
		class CPoller : public CInputPoller {
		public :
			virtual void								PollPort( uint8_t _ui8Value ) override { m_ppeEmu->PollPort( _ui8Value ); }

			virtual uint8_t								Read( uint16_t _ui16Address ) override { return m_ppeEmu->ReadPort( _ui16Address ); }


			CPortableEmulator *							m_ppeEmu = nullptr;
		};


		CPoller											m_pPoller;
		CCpuTemperatureReader							m_trTemperatureReader;
		std::mutex										m_mInput;
		std::vector<std::unique_ptr<IPeripheralBase>>	m_vPeripherals;
		std::vector<CUsbControllerBase *>				m_vControllers;
		CTurboPatterns									m_tpTurboPatterns;
		std::filesystem::path							m_pGameSettingsFolder;
		std::filesystem::path							m_pPerGameInput;
		std::filesystem::path							m_pPerGameVideo;
		std::filesystem::path							m_pResFolder;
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
		CVulkanPaletteFilter							m_vpfVulkanPalette;
		CVulkanNtscBlarggFilter							m_vnbfVulkanBlarggNtscFilter;
		CVulkanNtscBlarggFilter							m_vnbfVulkanBlarggNtscJFilter;
		CVulkanNtscCrtFullFilter						m_vncfVulkanEmmirNtscFullFilter;
		CVulkanNtscCrtFullFilter						m_vncfVulkanEmmirNtscJFullFilter;
		CVulkanPalCrtFullFilter							m_vncfVulkanEmmirPalFullFilter;
		CVulkanPalCrtFullFilter							m_vncfVulkanEmmirDendyFullFilter;
		CVulkanNtscLSpiroFilter							m_vnlsfVulkanLSpiroNtsc;
		CVulkanNtscLSpiroFilter							m_vnlsfVulkanLSpiroNtscJ;
		CVulkanPalLSpiroFilter							m_vplsfVulkanLSpiroPal;
		CVulkanPalLSpiroFilter							m_vplsfVulkanLSpiroDendy;
		CVulkanPalLSpiroFilter							m_vplsfVulkanLSpiroPalM;
		CVulkanPalLSpiroFilter							m_vplsfVulkanLSpiroPalN;
		uint32_t										m_ui32GpuTargetW = 0;
		uint32_t										m_ui32GpuTargetH = 0;
		int32_t											m_i32GpuLeft = 0;
		int32_t											m_i32GpuTop = 0;
		uint32_t										m_ui32GpuW = 0;
		uint32_t										m_ui32GpuH = 0;
		bool											m_bGpuResized = false;
		uint32_t										m_ui32GpuAppliedW = 0;
		uint32_t										m_ui32GpuAppliedH = 0;
		int32_t											m_i32GpuDrawLeft = 0;
		int32_t											m_i32GpuDrawTop = 0;
		uint32_t										m_ui32GpuDrawW = 0;
		uint32_t										m_ui32GpuDrawH = 0;
		CFilterBase *									m_pfbGpuLast = nullptr;
		uint8_t *										m_pui8GpuLastSrc = nullptr;
		uint32_t										m_ui32GpuLastW = 0;
		uint32_t										m_ui32GpuLastH = 0;
		uint32_t										m_ui32GpuLastStride = 0;
		uint16_t										m_ui16GpuLastBits = 0;
		uint64_t										m_ui64GpuLastPpuFrame = 0;
		uint64_t										m_ui64GpuLastStartCycle = 0;
#endif
		std::vector<uint32_t>							m_vScaleFactorsX;
		std::vector<uint32_t>							m_vScaleFactorsY;
		std::vector<uint32_t>							m_vScaleRows;
		uint32_t										m_ui32ScaleSrcW = 0;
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
		/** The display aspect ratio. */
		double											m_dRatio;
		/** The loaded ROM's file name. */
		std::u16string									m_u16RomName;
		/** The loaded ROM's path ("archive.zip{file.nes}" for ZIP entries). */
		std::u16string									m_u16RomPath;
		std::filesystem::path							m_pPerGameAudio;
		std::mutex										m_mAudio;
		std::atomic<bool>								m_abAudioDirty;
		CWavFile										m_wfRawStream;
		CWavFile										m_wfOutStream;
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
		 * The render thread:  filters each finished frame and scales it to the output size.
		 */
		void											RenderThread();

		std::vector<CFilterBase *>						AllFilters();

		void											ApplyGpuOptions( LSN_PPU_METRICS _pmActive );

		void											UpdateGpuPalette();

		void											ScaleBiLinear( const uint8_t * _pui8Src, uint32_t _ui32SrcW, uint32_t _ui32SrcH, uint32_t _ui32SrcStride, bool _bMirrored,
			uint32_t _ui32DstW, uint32_t _ui32DstH, uint32_t * _pui32Dst );

		bool											RenderGpu( CFilterBase * _pfbFilter, uint8_t * _pui8Src, uint32_t _ui32W, uint32_t _ui32H, uint16_t _ui16Bits, uint32_t _ui32Stride,
			uint64_t _ui64PpuFrame, uint64_t _ui64StartCycle );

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

		void											ApplyAudio();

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

		void											PollPort( uint8_t _ui8Value );

		uint8_t											ReadPort( uint16_t _ui16Address );

		bool											ApplyInputs();

		bool											RebuildPeripherals();

		void											Write4016( uint8_t _ui8Value );

		uint8_t											Read4016();

		uint8_t											Read4017();
	};

}	// namespace lsn
