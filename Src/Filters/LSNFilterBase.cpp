/**
 * Copyright L. Spiro 2023
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The base class for all filters.
 */

#include "LSNFilterBase.h"

#include <algorithm>
#include <cstring>


namespace lsn {

	CFilterBase::CFilterBase() :
		m_stBufferIdx( 0 ),
		m_stStride( 0 ) {
	}
	CFilterBase::~CFilterBase() {
	}


	// == Functions.
	/**
	 * Fills a PPU render target with black (palette entry 0x0F, or RGB 0 with opaque alpha).
	 *
	 * \param _pui8Dst The render target to fill.
	 * \param _ui32W The width of the render target in pixels.
	 * \param _ui32H The height of the render target in pixels.
	 * \param _ui32Stride The stride of the render target in bytes.
	 * \param _pofFormat The format of the render target.
	 */
	void CFilterBase::FillPpuBlack( uint8_t * _pui8Dst, uint32_t _ui32W, uint32_t _ui32H, uint32_t _ui32Stride, CDisplayClient::LSN_PPU_OUT_FORMAT _pofFormat ) {
		if ( !_pui8Dst ) { return; }
		uint32_t ui32BytesPerPixel;
		switch ( _pofFormat ) {
			case CDisplayClient::LSN_POF_6BIT_PALETTE : { ui32BytesPerPixel = 1; break; }
			case CDisplayClient::LSN_POF_9BIT_PALETTE : { ui32BytesPerPixel = 2; break; }
			case CDisplayClient::LSN_POF_RGB32 : { ui32BytesPerPixel = 4; break; }
			default : { ui32BytesPerPixel = 3; }
		}
		_ui32W = std::min( _ui32W, _ui32Stride / ui32BytesPerPixel );
		for ( uint32_t Y = 0; Y < _ui32H; ++Y ) {
			uint8_t * pui8Row = &_pui8Dst[size_t( Y )*_ui32Stride];
			switch ( _pofFormat ) {
				case CDisplayClient::LSN_POF_6BIT_PALETTE : {
					std::memset( pui8Row, 0x0F, _ui32W );
					break;
				}
				case CDisplayClient::LSN_POF_9BIT_PALETTE : {
					uint16_t * pui16Row = reinterpret_cast<uint16_t *>(pui8Row);
					for ( uint32_t X = 0; X < _ui32W; ++X ) { pui16Row[X] = 0x0F; }
					break;
				}
				case CDisplayClient::LSN_POF_RGB32 : {
					for ( uint32_t X = 0; X < _ui32W; ++X ) {
						pui8Row[X*4+0] = 0;
						pui8Row[X*4+1] = 0;
						pui8Row[X*4+2] = 0;
						pui8Row[X*4+3] = 0xFF;
					}
					break;
				}
				default : {
					std::memset( pui8Row, 0, size_t( _ui32W ) * 3 );
				}
			}
		}
	}

}	// namespace lsn
