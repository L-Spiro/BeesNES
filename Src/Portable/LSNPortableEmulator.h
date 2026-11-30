/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: A minimal, platform-neutral emulator host (no audio, input, or GPU).  Loads a ROM, runs it on its own thread, and
 *	converts each finished frame to 32-bit BGRA pixels that a platform front end can blit.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "../Audio/LSNAudioOptions.h"
#include "../Display/LSNDisplayHost.h"
#include "../Input/LSNInputPoller.h"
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
	 * Description: A minimal, platform-neutral emulator host (no audio, input, or GPU).  Loads a ROM, runs it on its own thread, and
	 *	converts each finished frame to 32-bit BGRA pixels that a platform front end can blit.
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
		 * Copies the most recent frame if it is newer than the given frame number.
		 *
		 * \param _vDst Receives Width() * Height() BGRA pixels (0xAARRGGBB in native endianness).
		 * \param _ui64Frame On input, the last frame the caller received.  On output, the frame number copied.
		 * \return Returns true if a newer frame was copied.
		 */
		bool											CopyFrame( std::vector<uint32_t> &_vDst, uint64_t &_ui64Frame );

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
		 * Informs the host that a frame has been rendered.  Converts it to BGRA.  Called on the emulation thread.
		 */
		virtual void									Swap() override;


	protected :
		// == Members.
		/** The running system. */
		std::unique_ptr<CSystemBase>					m_psbSystem;
		/** The input poller (reports no buttons pressed). */
		CInputPoller									m_ipPoller;
		/** The PPU render target (9-bit palette indices). */
		std::vector<uint16_t>							m_vRender;
		/** The most recent BGRA frame. */
		std::vector<uint32_t>							m_vFront;
		/** Guards m_vFront and m_ui64Frame. */
		std::mutex										m_mFront;
		/** The number of frames converted so far. */
		uint64_t										m_ui64Frame;
		/** The 512-entry palette as BGRA. */
		uint32_t										m_ui32Palette[512];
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
		 * Loads the palette for a region, falling back to the built-in palette.
		 *
		 * \param _pmRegion The region.
		 * \param _pResFolder The folder containing the Palettes/ folder.
		 */
		void											LoadPalette( LSN_PPU_METRICS _pmRegion, const std::filesystem::path &_pResFolder );

		/**
		 * Creates the system for the given region.
		 *
		 * \param _pmRegion The region.
		 * \return Returns the new system, or nullptr on failure.
		 */
		static std::unique_ptr<CSystemBase>				CreateSystem( LSN_PPU_METRICS _pmRegion );
	};

}	// namespace lsn
