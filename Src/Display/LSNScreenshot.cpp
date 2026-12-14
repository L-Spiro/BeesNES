/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Saves captured frames (see LSN_CAPTURE_BUFFER) as PNG files (with libpng) that carry an ICC profile describing the
 *	display the frame was made for.
 */

#include "LSNScreenshot.h"
#include "../Video/LSNVideoFormat.h"
#include "../LibPng/png.h"

#include <cstring>
#include <fstream>

#ifdef _MSC_VER
#pragma warning( push )
#pragma warning( disable : 4611 )	// Interaction between '_setjmp' and C++ object destruction is non-portable (no objects are destroyed).
#endif	// #ifdef _MSC_VER

namespace lsn {

	/**
	 * The libpng error handler:  returns to the setjmp() of LsnPngEncode().
	 *
	 * \param _psPng The libpng write structure.
	 * \param _pcMsg The error message.
	 */
	static void PNGCBAPI										LsnPngError( png_structp _psPng, png_const_charp /*_pcMsg*/ ) {
		png_longjmp( _psPng, 1 );
	}

	/**
	 * The libpng warning handler:  warnings are ignored.
	 *
	 * \param _psPng The libpng write structure.
	 * \param _pcMsg The warning message.
	 */
	static void PNGCBAPI										LsnPngWarning( png_structp /*_psPng*/, png_const_charp /*_pcMsg*/ ) {
	}

	/**
	 * The libpng write function:  appends the data to the std::vector<uint8_t> given to png_set_write_fn().
	 *
	 * \param _psPng The libpng write structure.
	 * \param _pbData The data to write.
	 * \param _sLen The number of bytes to write.
	 */
	static void PNGCBAPI										LsnPngWrite( png_structp _psPng, png_bytep _pbData, size_t _sLen ) {
		std::vector<uint8_t> * pvOut = static_cast<std::vector<uint8_t> *>(png_get_io_ptr( _psPng ));
		bool bOk = true;
		try {
			(*pvOut).insert( (*pvOut).end(), _pbData, _pbData + _sLen );
		}
		catch ( ... ) { bOk = false; }
		if ( !bOk ) { png_error( _psPng, "Out of memory." ); }
	}

	/**
	 * The libpng flush function (nothing to flush).
	 *
	 * \param _psPng The libpng write structure.
	 */
	static void PNGCBAPI										LsnPngFlush( png_structp /*_psPng*/ ) {
	}

	/**
	 * Writes an RGB image with libpng.  libpng reports errors with longjmp(), so this function owns no objects that need destruction.
	 *
	 * \param _psPng The libpng write structure (its output is already set).
	 * \param _piInfo The libpng info structure.
	 * \param _ppbRows The pointers to the rows, top row first.
	 * \param _ui32Width The width of the image.
	 * \param _ui32Height The height of the image.
	 * \param _ui32BitDepth The bits per channel (8 or 16).
	 * \param _pui8Icc The ICC profile, or nullptr.
	 * \param _sIcc The size of the ICC profile.
	 * \return Returns false if libpng reported an error.
	 */
	static bool													LsnPngEncode( png_structp _psPng, png_infop _piInfo, png_bytepp _ppbRows, uint32_t _ui32Width, uint32_t _ui32Height,
		uint32_t _ui32BitDepth, const uint8_t * _pui8Icc, size_t _sIcc ) {
		if ( setjmp( png_jmpbuf( _psPng ) ) ) { return false; }
		png_set_IHDR( _psPng, _piInfo, _ui32Width, _ui32Height, int( _ui32BitDepth ), PNG_COLOR_TYPE_RGB, PNG_INTERLACE_NONE,
			PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT );
		if ( _pui8Icc && _sIcc ) {
			png_set_iCCP( _psPng, _piInfo, "BeesNES Host Display", PNG_COMPRESSION_TYPE_BASE, _pui8Icc, png_uint_32( _sIcc ) );
		}
		png_write_info( _psPng, _piInfo );
		png_write_image( _psPng, _ppbRows );
		png_write_end( _psPng, _piInfo );
		return true;
	}

	// == Functions.
	/**
	 * Gets how the pixels of a capture are encoded for the given display settings.
	 *
	 * \param _dsDisplay The settings of the host display when the frame was captured.
	 * \param _bGpu True if the frame was made by a GPU filter (which applies the output range), false for software output (which does not).
	 * \param _cfFormat The format of the capture (the _SRGB formats were encoded by the hardware).
	 * \return Returns how the pixels are encoded.
	 */
	CScreenshot::LSN_COLOR_INFO CScreenshot::ColorInfo( const CColorSpace::LSN_DISPLAY_SETTINGS &_dsDisplay, bool _bGpu, LSN_CAPTURE_FORMAT _cfFormat ) {
		LSN_COLOR_INFO ciRet;
		ciRet.cspColorSpace = _dsDisplay.cspColorSpace < CColorSpace::LSN_CSP_TOTAL ? _dsDisplay.cspColorSpace : CColorSpace::LSN_CSP_SRGB;
		ciRet.gGamma = CColorSpace::IsMonitorGamma( _dsDisplay.gGamma ) ? _dsDisplay.gGamma : CNesPalette::LSN_G_sRGB;
		ciRet.orOutputRange = (_bGpu && _dsDisplay.orOutputRange == CColorSpace::LSN_OR_LIMITED) ? CColorSpace::LSN_OR_LIMITED : CColorSpace::LSN_OR_FULL;
		ciRet.bIecSrgb = IsSrgbFormat( _cfFormat ) && CColorSpace::IsHardwareSrgbGamma( ciRet.gGamma ) && ciRet.orOutputRange == CColorSpace::LSN_OR_FULL;
		return ciRet;
	}

	/**
	 * Creates the ICC profile that describes how the pixels of a capture are encoded.
	 *
	 * \param _ciColor How the pixels are encoded.
	 * \return Returns the profile, or an empty vector on failure.
	 */
	std::vector<uint8_t> CScreenshot::IccProfile( const LSN_COLOR_INFO &_ciColor ) {
		return CColorSpace::IccProfile( _ciColor.cspColorSpace, _ciColor.gGamma, _ciColor.bIecSrgb, _ciColor.orOutputRange );
	}

	/**
	 * Converts a captured frame to the rows of an RGB PNG image:  8 bits per channel for 8-bit captures (and the 16-bit DIB formats),
	 *	otherwise 16 bits per channel, big-endian.
	 *
	 * \param _cbFrame The captured frame.
	 * \param _vRows Receives the rows, top row first, with no padding.
	 * \param _ui32BitDepth Receives the bits per channel (8 or 16).
	 * \return Returns false if the frame is not valid, its format is unknown, or memory could not be allocated.
	 */
	bool CScreenshot::ToPngRows( const LSN_CAPTURE_BUFFER &_cbFrame, std::vector<uint8_t> &_vRows, uint32_t &_ui32BitDepth ) {
		if ( !_cbFrame.Valid() ) { return false; }
		size_t sR = 0, sG = 1, sB = 2, sSrcBpp = 0;
		_ui32BitDepth = 8;
		switch ( _cbFrame.cfFormat ) {
			case LSN_CF_B5G5R5X1 : {}							LSN_FALLTHROUGH
			case LSN_CF_B5G6R5 : { sSrcBpp = 2; break; }
			case LSN_CF_RGB8 : { sSrcBpp = 3; break; }
			case LSN_CF_BGR8 : { sSrcBpp = 3; sR = 2; sB = 0; break; }
			case LSN_CF_RGBA8 : {}								LSN_FALLTHROUGH
			case LSN_CF_RGBX8 : {}								LSN_FALLTHROUGH
			case LSN_CF_RGBA8_SRGB : { sSrcBpp = 4; break; }
			case LSN_CF_BGRA8 : {}								LSN_FALLTHROUGH
			case LSN_CF_BGRX8 : {}								LSN_FALLTHROUGH
			case LSN_CF_BGRA8_SRGB : { sSrcBpp = 4; sR = 2; sB = 0; break; }
			case LSN_CF_R10G10B10A2 : {}						LSN_FALLTHROUGH
			case LSN_CF_RGBA16 : {}								LSN_FALLTHROUGH
			case LSN_CF_RGBA16F : {}							LSN_FALLTHROUGH
			case LSN_CF_RGBA32F : { _ui32BitDepth = 16; break; }
			default : { return false; }
		}
		const size_t sW = _cbFrame.ui32Width;
		const size_t sDstRow = sW * 3 * (_ui32BitDepth / 8);
		try {
			_vRows.resize( sDstRow * _cbFrame.ui32Height );
		}
		catch ( ... ) { return false; }

		auto aExpand5 = []( uint32_t _ui32V ) { return uint8_t( (_ui32V << 3) | (_ui32V >> 2) ); };
		auto aExpand6 = []( uint32_t _ui32V ) { return uint8_t( (_ui32V << 2) | (_ui32V >> 4) ); };
		auto aPut16 = []( uint8_t * _pui8Dst, uint16_t _ui16V ) {
			_pui8Dst[0] = uint8_t( _ui16V >> 8 );
			_pui8Dst[1] = uint8_t( _ui16V );
		};
		for ( uint32_t Y = 0; Y < _cbFrame.ui32Height; ++Y ) {
			const uint8_t * pui8Src = &_cbFrame.vBuffer[size_t( Y )*_cbFrame.ui32Pitch];
			uint8_t * pui8Dst = &_vRows[size_t( Y )*sDstRow];
			switch ( _cbFrame.cfFormat ) {
				case LSN_CF_B5G5R5X1 : {
					for ( size_t X = 0; X < sW; ++X ) {
						uint16_t ui16V;
						std::memcpy( &ui16V, pui8Src + X * 2, sizeof( ui16V ) );
						pui8Dst[X*3+0] = aExpand5( (ui16V >> 10) & 0x1F );
						pui8Dst[X*3+1] = aExpand5( (ui16V >> 5) & 0x1F );
						pui8Dst[X*3+2] = aExpand5( ui16V & 0x1F );
					}
					break;
				}
				case LSN_CF_B5G6R5 : {
					for ( size_t X = 0; X < sW; ++X ) {
						uint16_t ui16V;
						std::memcpy( &ui16V, pui8Src + X * 2, sizeof( ui16V ) );
						pui8Dst[X*3+0] = aExpand5( (ui16V >> 11) & 0x1F );
						pui8Dst[X*3+1] = aExpand6( (ui16V >> 5) & 0x3F );
						pui8Dst[X*3+2] = aExpand5( ui16V & 0x1F );
					}
					break;
				}
				case LSN_CF_R10G10B10A2 : {
					for ( size_t X = 0; X < sW; ++X ) {
						uint32_t ui32V;
						std::memcpy( &ui32V, pui8Src + X * 4, sizeof( ui32V ) );
						for ( size_t C = 0; C < 3; ++C ) {
							const uint32_t ui32C = (ui32V >> (C * 10)) & 0x3FF;
							aPut16( pui8Dst + X * 6 + C * 2, uint16_t( (ui32C << 6) | (ui32C >> 4) ) );
						}
					}
					break;
				}
				case LSN_CF_RGBA16 : {
					for ( size_t X = 0; X < sW; ++X ) {
						for ( size_t C = 0; C < 3; ++C ) {
							uint16_t ui16V;
							std::memcpy( &ui16V, pui8Src + X * 8 + C * 2, sizeof( ui16V ) );
							aPut16( pui8Dst + X * 6 + C * 2, ui16V );
						}
					}
					break;
				}
				case LSN_CF_RGBA16F : {
					for ( size_t X = 0; X < sW; ++X ) {
						for ( size_t C = 0; C < 3; ++C ) {
							uint16_t ui16V;
							std::memcpy( &ui16V, pui8Src + X * 8 + C * 2, sizeof( ui16V ) );
							aPut16( pui8Dst + X * 6 + C * 2, CVideoFormat::FloatToUnorm16( CVideoFormat::Float16ToFloat32( ui16V ) ) );
						}
					}
					break;
				}
				case LSN_CF_RGBA32F : {
					for ( size_t X = 0; X < sW; ++X ) {
						for ( size_t C = 0; C < 3; ++C ) {
							float fV;
							std::memcpy( &fV, pui8Src + X * 16 + C * 4, sizeof( fV ) );
							aPut16( pui8Dst + X * 6 + C * 2, CVideoFormat::FloatToUnorm16( fV ) );
						}
					}
					break;
				}
				default : {
					for ( size_t X = 0; X < sW; ++X ) {
						const uint8_t * pui8Pix = pui8Src + X * sSrcBpp;
						pui8Dst[X*3+0] = pui8Pix[sR];
						pui8Dst[X*3+1] = pui8Pix[sG];
						pui8Dst[X*3+2] = pui8Pix[sB];
					}
				}
			}
		}
		return true;
	}

	/**
	 * Encodes a captured frame as a PNG file in memory.
	 *
	 * \param _cbFrame The captured frame.
	 * \param _vIcc The ICC profile to embed, or an empty vector for none.
	 * \param _vPng Receives the PNG file.
	 * \return Returns false on failure.
	 */
	bool CScreenshot::EncodePng( const LSN_CAPTURE_BUFFER &_cbFrame, const std::vector<uint8_t> &_vIcc, std::vector<uint8_t> &_vPng ) {
		_vPng.clear();
		std::vector<uint8_t> vRows;
		uint32_t ui32BitDepth = 8;
		if ( !ToPngRows( _cbFrame, vRows, ui32BitDepth ) ) { return false; }
		const size_t sRowSize = size_t( _cbFrame.ui32Width ) * 3 * (ui32BitDepth / 8);
		std::vector<png_bytep> vRowPtrs;
		try {
			vRowPtrs.resize( _cbFrame.ui32Height );
			_vPng.reserve( vRows.size() / 2 + 1024 );
		}
		catch ( ... ) { return false; }
		for ( size_t I = 0; I < vRowPtrs.size(); ++I ) { vRowPtrs[I] = vRows.data() + I * sRowSize; }

		png_structp psPng = png_create_write_struct( PNG_LIBPNG_VER_STRING, nullptr, LsnPngError, LsnPngWarning );
		if ( !psPng ) { return false; }
		png_infop piInfo = png_create_info_struct( psPng );
		if ( !piInfo ) {
			png_destroy_write_struct( &psPng, nullptr );
			return false;
		}
		png_set_write_fn( psPng, &_vPng, LsnPngWrite, LsnPngFlush );
		const bool bRet = LsnPngEncode( psPng, piInfo, vRowPtrs.data(), _cbFrame.ui32Width, _cbFrame.ui32Height, ui32BitDepth,
			_vIcc.empty() ? nullptr : _vIcc.data(), _vIcc.size() );
		png_destroy_write_struct( &psPng, &piInfo );
		if ( !bRet ) { _vPng.clear(); }
		return bRet;
	}

	/**
	 * Saves a captured frame as a PNG file.
	 *
	 * \param _pPath The path of the file to create.
	 * \param _cbFrame The captured frame.
	 * \param _ciColor How the pixels are encoded (the ICC profile in the file describes this).
	 * \return Returns false on failure.
	 */
	bool CScreenshot::SavePng( const std::filesystem::path &_pPath, const LSN_CAPTURE_BUFFER &_cbFrame, const LSN_COLOR_INFO &_ciColor ) {
		std::vector<uint8_t> vPng;
		if ( !EncodePng( _cbFrame, IccProfile( _ciColor ), vPng ) ) { return false; }
		try {
			std::ofstream ofFile( _pPath, std::ios::binary | std::ios::trunc );
			if ( !ofFile ) { return false; }
			ofFile.write( reinterpret_cast<const char *>(vPng.data()), std::streamsize( vPng.size() ) );
			ofFile.close();
			if ( !ofFile ) {
				std::error_code ecErr;
				std::filesystem::remove( _pPath, ecErr );
				return false;
			}
		}
		catch ( ... ) { return false; }
		return true;
	}

}	// namespace lsn

#ifdef _MSC_VER
#pragma warning( pop )
#endif	// #ifdef _MSC_VER
