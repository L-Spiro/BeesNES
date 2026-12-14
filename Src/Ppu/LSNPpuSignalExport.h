/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Turns the dots of a PPU frame (CPpuBase::LSN_DOT_FRAME) into the composite video signal of the whole frame (sync, blanking,
 *	color burst, borders, and picture), using the look-up tables of CPpuSignalTables, and saves it for external decoders such as cvbs-decode
 *	(vhs-decode) or for other signal processing.
 *
 * Timing (https://www.nesdev.org/wiki/NTSC_video, https://www.nesdev.org/wiki/PAL_video):  each scanline of the signal starts with
 *	horizontal sync at dot 277 of the PPU scanline before it.
 *	2C02 (NTSC-M, NTSC-J, and PAL-M):  sync 25 dots, blanking 4, burst 15, blanking 5, pulse 1 (the backdrop in greyscale), left border 15
 *		(backdrop), picture 256, right border 11 (backdrop), blanking 9.  Scanlines 0-239 are the picture, 240-241 are the bottom border,
 *		242-244 are blank, 245-247 are vertical sync (sync for 318 dots, then blanking), and 248-261 are blank.
 *	2C07 (PAL, Dendy, and PAL-N):  sync 25 dots, blanking 4, burst 15, blanking 12, left border 11 (black), picture 256 (2 dots later than on
 *		the 2C02), right border 9 (black), blanking 9.  Scanlines 0-239 are the picture, 240-269 are blank, 270-272 are vertical sync (sync for
 *		320 dots, then blanking), and 273-311 are blank.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNPpuBase.h"

#include <filesystem>
#include <string>
#include <vector>

namespace lsn {

	/**
	 * Class CPpuSignalExport
	 * \brief Makes and saves the composite video signal of a whole PPU frame.
	 *
	 * Description: Turns the dots of a PPU frame (CPpuBase::LSN_DOT_FRAME) into the composite video signal of the whole frame (sync,
	 *	blanking, color burst, borders, and picture), using the look-up tables of CPpuSignalTables, and saves it for external decoders such as
	 *	cvbs-decode (vhs-decode) or for other signal processing.
	 */
	class CPpuSignalExport {
	public :
		// == Types.
		/**
		 * Struct LSN_SIGNAL
		 * \brief The composite signal of a frame.
		 *
		 * Description: The composite signal of a frame and how it was sampled.
		 */
		struct LSN_SIGNAL {
			std::vector<float>							vSamples;										/**< The samples (volts on NTSC, the units of CUtilities::m_fPalLevels on PAL). */
			LSN_PPU_METRICS								pmRegion = LSN_PM_NTSC_M;						/**< The region. */
			double										dSampleRate = 0.0;								/**< The sample rate in Hz (twice the master clock; 12 samples per color-subcarrier cycle). */
			uint32_t									ui32SamplesPerDot = 8;							/**< The samples per PPU dot. */
			uint32_t									ui32DotsPerLine = 341;							/**< The PPU dots per scanline. */
			uint32_t									ui32Lines = 262;								/**< The scanlines per frame. */
			uint32_t									ui32FirstLine = 0;								/**< The PPU scanline of the first sample (the scanline before vertical sync). */
			uint32_t									ui32FirstDot = 277;								/**< The PPU dot of the first sample (the start of horizontal sync). */
			uint32_t									ui32FirstPhase = 0;								/**< The color-subcarrier phase (0-11) of the first sample. */
			uint64_t									ui64Frame = 0;									/**< The PPU frame whose picture the signal holds. */
			bool										bSkippedDot = false;							/**< True if the frame is 1 dot short (the odd-frame skipped dot). */
			float										fSync = 0.0f;									/**< The sync level. */
			float										fBlank = 0.0f;									/**< The blanking level. */
			float										fPeak = 0.0f;									/**< The highest level (colors $20 and $30). */
		};


		// == Functions.
		/**
		 * Makes the composite signal of a frame, starting at the scanline before vertical sync so that the signal holds 1 complete field.
		 *	The scanlines before the picture come from the end of the previous frame.
		 *
		 * \param _pmRegion The region of the PPU.
		 * \param _dfPrevious The frame before _dfLast.
		 * \param _dfLast The frame whose picture is made.
		 * \param _sSignal Receives the signal.
		 * \return Returns false if the region is unknown, the frames do not match the region, or memory could not be allocated.
		 */
		static bool										Generate( LSN_PPU_METRICS _pmRegion, const CPpuBase::LSN_DOT_FRAME &_dfPrevious, const CPpuBase::LSN_DOT_FRAME &_dfLast,
			LSN_SIGNAL &_sSignal );

		/**
		 * Saves a signal as 3 files:  _wsName.u16 (unsigned 16-bit little-endian samples, for cvbs-decode), _wsName.f32 (32-bit float
		 *	little-endian samples, the exact levels), and _wsName.json (the sample rate, levels, timing, and a cvbs-decode command line).
		 *
		 * \param _pFolder The folder in which to save the files (created if needed).
		 * \param _wsName The name of the files, without an extension.
		 * \param _sSignal The signal to save.
		 * \return Returns false if any file could not be written.
		 */
		static bool										Save( const std::filesystem::path &_pFolder, const std::wstring &_wsName, const LSN_SIGNAL &_sSignal );

		/**
		 * Gets the name of a region, as used in file names.
		 *
		 * \param _pmRegion The region.
		 * \return Returns the name ("NTSC-M", "NTSC-J", "PAL", "Dendy", "PAL-M", or "PAL-N"), or "Unknown".
		 */
		static const char *								RegionName( LSN_PPU_METRICS _pmRegion );

		/**
		 * Converts a sample to its unsigned 16-bit value in the .u16 file:  the sync level is 4096 and the peak level is 61440.
		 *
		 * \param _fSample The sample.
		 * \param _sSignal The signal (for its sync and peak levels).
		 * \return Returns the 16-bit value.
		 */
		static uint16_t									ToU16( float _fSample, const LSN_SIGNAL &_sSignal );


	protected :
		// == Enumerations.
		/** What a dot of the signal shows. */
		enum LSN_DOT_KIND : uint8_t {
			LSN_DK_SYNC,																								/**< The sync level. */
			LSN_DK_BLANK,																								/**< The blanking level. */
			LSN_DK_BURST,																								/**< The color burst. */
			LSN_DK_PULSE,																								/**< The backdrop in greyscale (the 2C02 pulse before the left border). */
			LSN_DK_BORDER,																								/**< The backdrop. */
			LSN_DK_PICTURE,																								/**< The rendered picture. */
		};


		// == Types.
		/**
		 * Struct LSN_TIMING
		 * \brief The video timing of a region.
		 *
		 * Description: The video timing of a region.
		 */
		struct LSN_TIMING {
			uint32_t									ui32Lines;										/**< The scanlines per frame. */
			uint32_t									ui32SamplesPerDot;								/**< The samples per PPU dot (twice the master clocks per dot). */
			uint64_t									ui64Master;										/**< The master clock, before its divisor. */
			uint64_t									ui64MasterDiv;									/**< The divisor of the master clock. */
			bool										bPal;											/**< True to use the PAL table (with the phase alternation of PAL). */
			bool										b2C07;											/**< True for the 2C07 scanline timing (black borders, the picture 2 dots later). */
			uint32_t									ui32VsyncRow;									/**< The first scanline of vertical sync. */
		};


		// == Functions.
		/**
		 * Gets the video timing of a region.
		 *
		 * \param _pmRegion The region.
		 * \param _tTiming Receives the timing.
		 * \return Returns false if the region is unknown.
		 */
		static bool										Timing( LSN_PPU_METRICS _pmRegion, LSN_TIMING &_tTiming );

		/**
		 * Gets what a dot of the signal shows.
		 *
		 * \param _tTiming The timing of the region.
		 * \param _ui32Row The scanline of the signal (0-239 hold the picture).
		 * \param _ui32Pos The dot within the scanline of the signal (0 is the start of horizontal sync).
		 * \return Returns what the dot shows.
		 */
		static LSN_DOT_KIND								DotKind( const LSN_TIMING &_tTiming, uint32_t _ui32Row, uint32_t _ui32Pos );
	};

}	// namespace lsn
