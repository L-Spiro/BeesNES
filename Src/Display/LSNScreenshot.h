/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Saves captured frames (see LSN_CAPTURE_BUFFER) as PNG files (with libpng) that carry an ICC profile describing the
 *	display the frame was made for.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "../ColorSpace/LSNColorSpace.h"
#include "LSNCaptureBuffer.h"

#include <filesystem>
#include <vector>

namespace lsn {

	/**
	 * Class CScreenshot
	 * \brief Saves captured frames as PNG files.
	 *
	 * Description: Saves captured frames (see LSN_CAPTURE_BUFFER) as PNG files (with libpng) that carry an ICC profile describing the
	 *	display the frame was made for.  8-bit captures become 8-bit RGB PNG files and deeper captures become 16-bit RGB PNG files.  Alpha
	 *	is dropped.
	 */
	class CScreenshot {
	public :
		// == Types.
		/**
		 * Struct LSN_COLOR_INFO
		 * \brief How the pixels of a captured frame are encoded.
		 *
		 * Description: How the pixels of a captured frame are encoded:  the color space and gamma curve of the display and the output range.
		 */
		struct LSN_COLOR_INFO {
			CColorSpace::LSN_COLOR_SPACE						cspColorSpace = CColorSpace::LSN_CSP_SRGB;			/**< The color space (primaries and white point) of the display. */
			CNesPalette::LSN_GAMMA								gGamma = CNesPalette::LSN_G_sRGB;					/**< The gamma curve with which the pixels are encoded. */
			CColorSpace::LSN_OUTPUT_RANGE						orOutputRange = CColorSpace::LSN_OR_FULL;			/**< The range of the pixel values. */
			bool												bIecSrgb = false;									/**< For the sRGB curve, true if the hardware applied the IEC 61966-2-1 curve, false if the shaders or the software palette applied the continuous curve. */
		};


		// == Functions.
		/**
		 * Gets how the pixels of a capture are encoded for the given display settings.
		 *
		 * \param _dsDisplay The settings of the host display when the frame was captured.
		 * \param _bGpu True if the frame was made by a GPU filter (which applies the output range), false for software output (which does not).
		 * \param _cfFormat The format of the capture (the _SRGB formats were encoded by the hardware).
		 * \return Returns how the pixels are encoded.
		 */
		static LSN_COLOR_INFO									ColorInfo( const CColorSpace::LSN_DISPLAY_SETTINGS &_dsDisplay, bool _bGpu, LSN_CAPTURE_FORMAT _cfFormat );

		/**
		 * Creates the ICC profile that describes how the pixels of a capture are encoded.
		 *
		 * \param _ciColor How the pixels are encoded.
		 * \return Returns the profile, or an empty vector on failure.
		 */
		static std::vector<uint8_t>								IccProfile( const LSN_COLOR_INFO &_ciColor );

		/**
		 * Converts a captured frame to the rows of an RGB PNG image:  8 bits per channel for 8-bit captures (and the 16-bit DIB formats),
		 *	otherwise 16 bits per channel, big-endian.
		 *
		 * \param _cbFrame The captured frame.
		 * \param _vRows Receives the rows, top row first, with no padding.
		 * \param _ui32BitDepth Receives the bits per channel (8 or 16).
		 * \return Returns false if the frame is not valid, its format is unknown, or memory could not be allocated.
		 */
		static bool												ToPngRows( const LSN_CAPTURE_BUFFER &_cbFrame, std::vector<uint8_t> &_vRows, uint32_t &_ui32BitDepth );

		/**
		 * Encodes a captured frame as a PNG file in memory.
		 *
		 * \param _cbFrame The captured frame.
		 * \param _vIcc The ICC profile to embed, or an empty vector for none.
		 * \param _vPng Receives the PNG file.
		 * \return Returns false on failure.
		 */
		static bool												EncodePng( const LSN_CAPTURE_BUFFER &_cbFrame, const std::vector<uint8_t> &_vIcc, std::vector<uint8_t> &_vPng );

		/**
		 * Saves a captured frame as a PNG file.
		 *
		 * \param _pPath The path of the file to create.
		 * \param _cbFrame The captured frame.
		 * \param _ciColor How the pixels are encoded (the ICC profile in the file describes this).
		 * \return Returns false on failure.
		 */
		static bool												SavePng( const std::filesystem::path &_pPath, const LSN_CAPTURE_BUFFER &_cbFrame, const LSN_COLOR_INFO &_ciColor );

		/**
		 * Determines whether a capture format was encoded with the sRGB curve by the hardware (an _SRGB format).
		 *
		 * \param _cfFormat The format to test.
		 * \return Returns true for LSN_CF_RGBA8_SRGB and LSN_CF_BGRA8_SRGB.
		 */
		static constexpr bool									IsSrgbFormat( LSN_CAPTURE_FORMAT _cfFormat ) {
			return _cfFormat == LSN_CF_RGBA8_SRGB || _cfFormat == LSN_CF_BGRA8_SRGB;
		}
	};

}	// namespace lsn
