/**
 * Copyright L. Spiro 2023
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The base class for all filters.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "../Display/LSNDisplayClient.h"

#include <vector>


namespace lsn {

	/**
	 * Class CFilterBase
	 * \brief The base class for all filters.
	 *
	 * Description: The base class for all filters.
	 */
	class CFilterBase {
	public :
		CFilterBase();
		virtual ~CFilterBase();


		// == Enumerations.
		/** The types of filters. */
		enum LSN_FILTERS {
			LSN_F_INDEXED,									/**< Standard RGB24. No filter. */
			LSN_F_NTSC_BLARGG,								/**< Blargg's NTSC filter. */
			LSN_F_NTSC_LSPIRO,								/**< L. Spiro's NTSC filter. */
			LSN_F_PAL_LSPIRO,								/**< L. Spiro's PAL filter. */
			LSN_F_DENDY_LSPIRO,								/**< L. Spiro's Dendy filter. */
			LSN_F_PALM_LSPIRO,								/**< L. Spiro's PAL-M filter. */
			LSN_F_PALN_LSPIRO,								/**< L. Spiro's PAL-N filter. */
			LSN_F_NTSC_CRT_FULL,							/**< EMMIR (LMP88959)'s NTSC-CRT (full) filter. */
			LSN_F_PAL_CRT_FULL,								/**< EMMIR (LMP88959)'s PAL-CRT (full) filter. */
			LSN_F_AUTO_CRT_FULL,							/**< NTSC-CRT (full) for NTSC and PAL. */
			LSN_F_AUTO_LSPIRO,								/**< L. Spiro's NTSC/PAL filter. */
			LSN_F_DENDY_CRT_FULL,							/**< EMMIR (LMP88959)'s PAL-CRT (full) filter with the PAL-D/K (Dendy) preset. */

#ifdef LSN_DX9
			LSN_F_INDEXED_DX9,								/**< Basic paletted Direct3D 9. */
			LSN_F_NTSC_BLARGG_DX9,							/**< Blargg's NTSC up-scaled Direct3D 9. */
			LSN_F_NTSC_CRT_FULL_DX9,						/**< EMMIR (LMP88959)'s NTSC-CRT (full) up-scaled Direct3D 9. */
			LSN_F_PAL_CRT_FULL_DX9,							/**< EMMIR (LMP88959)'s PAL-CRT (full) up-scaled Direct3D 9. */
			LSN_F_LSPIRONTSC_DX9,							/**< L. Spiro NTSC up-scaled Direct3D 9. */
			LSN_F_LSPIROPAL_DX9,							/**< L. Spiro PAL up-scaled Direct3D 9. */
			LSN_F_LSPIRODENDY_DX9,							/**< L. Spiro Dendy up-scaled Direct3D 9. */
			LSN_F_LSPIROPALM_DX9,							/**< L. Spiro PAL-M up-scaled Direct3D 9. */
			LSN_F_LSPIROPALN_DX9,							/**< L. Spiro PAL-N up-scaled Direct3D 9. */
			
			LSN_F_AUTO_CRT_FULL_DX9,						/**< NTSC-CRT (full) for NTSC and PAL up-scaled Direct3D 9. */
			LSN_F_LSPIRO_AUTO_DX9,							/**< L. Spiro auto up-scaled Direct3D 9. */

			LSN_F_NTSC_J_BLARGG_DX9,						/**< Blargg's NTSC-J up-scaled Direct3D 9. */
			LSN_F_NTSC_J_CRT_FULL_DX9,						/**< EMMIR (LMP88959)'s NTSC-CRT (full) NTSC-J up-scaled Direct3D 9. */
			LSN_F_LSPIRONTSC_J_DX9,							/**< L. Spiro NTSC-J up-scaled Direct3D 9. */
			LSN_F_DENDY_CRT_FULL_DX9,						/**< EMMIR (LMP88959)'s PAL-CRT (full) PAL-D/K (Dendy) up-scaled Direct3D 9. */
#endif	// #ifdef LSN_DX9
#ifdef LSN_DX12
			LSN_F_INDEXED_DX12,								/**< Basic paletted Direct3D 12. */
			LSN_F_NTSC_BLARGG_DX12,							/**< Blargg's NTSC up-scaled Direct3D 12. */
			LSN_F_NTSC_CRT_FULL_DX12,						/**< EMMIR (LMP88959)'s NTSC-CRT (full) up-scaled Direct3D 12. */
			LSN_F_PAL_CRT_FULL_DX12,						/**< EMMIR (LMP88959)'s PAL-CRT (full) up-scaled Direct3D 12. */
			LSN_F_LSPIRONTSC_DX12,							/**< L. Spiro NTSC up-scaled Direct3D 12. */
			LSN_F_LSPIROPAL_DX12,							/**< L. Spiro PAL up-scaled Direct3D 12. */
			LSN_F_LSPIRODENDY_DX12,							/**< L. Spiro Dendy up-scaled Direct3D 12. */
			LSN_F_LSPIROPALM_DX12,							/**< L. Spiro PAL-M up-scaled Direct3D 12. */
			LSN_F_LSPIROPALN_DX12,							/**< L. Spiro PAL-N up-scaled Direct3D 12. */
			
			LSN_F_AUTO_CRT_FULL_DX12,						/**< NTSC-CRT (full) for NTSC and PAL up-scaled Direct3D 12. */
			LSN_F_LSPIRO_AUTO_DX12,							/**< L. Spiro auto up-scaled Direct3D 12. */

			LSN_F_NTSC_J_BLARGG_DX12,						/**< Blargg's NTSC-J up-scaled Direct3D 12. */
			LSN_F_NTSC_J_CRT_FULL_DX12,						/**< EMMIR (LMP88959)'s NTSC-CRT (full) NTSC-J up-scaled Direct3D 12. */
			LSN_F_LSPIRONTSC_J_DX12,						/**< L. Spiro NTSC-J up-scaled Direct3D 12. */
			LSN_F_DENDY_CRT_FULL_DX12,						/**< EMMIR (LMP88959)'s PAL-CRT (full) PAL-D/K (Dendy) up-scaled Direct3D 12. */
#endif	// #ifdef LSN_DX12
#ifdef LSN_VULKAN1
			LSN_F_INDEXED_VULKAN1,							/**< Basic paletted Vulkan 1. */
			LSN_F_NTSC_BLARGG_VULKAN1,						/**< Blargg's NTSC up-scaled Vulkan 1. */
			LSN_F_NTSC_CRT_FULL_VULKAN1,					/**< EMMIR (LMP88959)'s NTSC-CRT (full) up-scaled Vulkan 1. */
			LSN_F_PAL_CRT_FULL_VULKAN1,						/**< EMMIR (LMP88959)'s PAL-CRT (full) up-scaled Vulkan 1. */
			LSN_F_LSPIRONTSC_VULKAN1,						/**< L. Spiro NTSC up-scaled Vulkan 1. */
			LSN_F_LSPIROPAL_VULKAN1,						/**< L. Spiro PAL up-scaled Vulkan 1. */
			LSN_F_LSPIRODENDY_VULKAN1,						/**< L. Spiro Dendy up-scaled Vulkan 1. */
			LSN_F_LSPIROPALM_VULKAN1,						/**< L. Spiro PAL-M up-scaled Vulkan 1. */
			LSN_F_LSPIROPALN_VULKAN1,						/**< L. Spiro PAL-N up-scaled Vulkan 1. */
			
			LSN_F_AUTO_CRT_FULL_VULKAN1,					/**< NTSC-CRT (full) for NTSC and PAL up-scaled Vulkan 1. */
			LSN_F_LSPIRO_AUTO_VULKAN1,						/**< L. Spiro auto up-scaled Vulkan 1. */

			LSN_F_NTSC_J_BLARGG_VULKAN1,					/**< Blargg's NTSC-J up-scaled Vulkan 1. */
			LSN_F_NTSC_J_CRT_FULL_VULKAN1,					/**< EMMIR (LMP88959)'s NTSC-CRT (full) NTSC-J up-scaled Vulkan 1. */
			LSN_F_LSPIRONTSC_J_VULKAN1,						/**< L. Spiro NTSC-J up-scaled Vulkan 1. */
			LSN_F_DENDY_CRT_FULL_VULKAN1,					/**< EMMIR (LMP88959)'s PAL-CRT (full) PAL-D/K (Dendy) up-scaled Vulkan 1. */
#endif	// #ifdef LSN_VULKAN1
#ifdef LSN_METAL
			LSN_F_INDEXED_METAL,							/**< Basic paletted Direct3D 12. */
			LSN_F_NTSC_BLARGG_METAL,						/**< Blargg's NTSC up-scaled Direct3D 12. */
			LSN_F_NTSC_CRT_FULL_METAL,						/**< EMMIR (LMP88959)'s NTSC-CRT (full) up-scaled Direct3D 12. */
			LSN_F_PAL_CRT_FULL_METAL,						/**< EMMIR (LMP88959)'s PAL-CRT (full) up-scaled Direct3D 12. */
			LSN_F_LSPIRONTSC_METAL,							/**< L. Spiro NTSC up-scaled Direct3D 12. */
			LSN_F_LSPIROPAL_METAL,							/**< L. Spiro PAL up-scaled Direct3D 12. */
			LSN_F_LSPIRODENDY_METAL,						/**< L. Spiro Dendy up-scaled Direct3D 12. */
			LSN_F_LSPIROPALM_METAL,							/**< L. Spiro PAL-M up-scaled Direct3D 12. */
			LSN_F_LSPIROPALN_METAL,							/**< L. Spiro PAL-N up-scaled Direct3D 12. */
			
			LSN_F_AUTO_CRT_FULL_METAL,						/**< NTSC-CRT (full) for NTSC and PAL up-scaled Direct3D 12. */
			LSN_F_LSPIRO_AUTO_METAL,						/**< L. Spiro auto up-scaled Direct3D 12. */

			LSN_F_NTSC_J_BLARGG_METAL,						/**< Blargg's NTSC-J up-scaled Metal. */
			LSN_F_NTSC_J_CRT_FULL_METAL,					/**< EMMIR (LMP88959)'s NTSC-CRT (full) NTSC-J up-scaled Metal. */
			LSN_F_LSPIRONTSC_J_METAL,						/**< L. Spiro NTSC-J up-scaled Metal. */
			LSN_F_DENDY_CRT_FULL_METAL,					/**< EMMIR (LMP88959)'s PAL-CRT (full) PAL-D/K (Dendy) up-scaled Metal. */
#endif	// #ifdef LSN_METAL


			LSN_F_TOTAL,									/**< The total number of filters.  Must be last. */
		};

		// == Enumerations.
		/** The graphics API used by a GPU filter. */
		enum LSN_GRAPHICS_API {
			LSN_GA_NONE,
			LSN_GA_DX9,
			LSN_GA_DX12,
			LSN_GA_VULKAN,
			LSN_GA_METAL
		};


		// == Functions.
		/**
		 * Sets the basic parameters for the filter.
		 *
		 * \param _stBuffers The number of render targets to create.
		 * \param _ui16Width The console screen width.  Typically 256.
		 * \param _ui16Height The console screen height.  Typically 240.
		 * \return Returns the input format requested of the PPU.
		 */
		virtual CDisplayClient::LSN_PPU_OUT_FORMAT			Init( size_t /*_stBuffers*/, uint16_t /*_ui16Width*/, uint16_t /*_ui16Height*/ ) { return InputFormat(); }

		/**
		 * Gets the PPU output format.
		 *
		 * \return Returns the output format from the PPU/input format for this filter.
		 */
		virtual CDisplayClient::LSN_PPU_OUT_FORMAT			InputFormat() const { return CDisplayClient::LSN_POF_RGB; }

		/**
		 * If true, the PPU is requested to provide a frame that has been flipped vertically.
		 *
		 * \return Returns true to receive a vertically flipped image from the PPU, false to receive an unflipped image.
		 */
		virtual bool										FlipInput() const { return true; }

		/**
		 * Gets a pointer to the current render target.
		 *
		 * \return Returns a pointer to the current render target.
		 */
		virtual uint8_t *									CurTarget() { return m_vBasicRenderTarget[m_stBufferIdx].data(); }

		/**
		 * Gets a pointer to the next render target.
		 *
		 * \return Returns a pointer to the next render target.
		 */
		virtual uint8_t *									NextTarget() { return m_vBasicRenderTarget[(m_stBufferIdx+1)%m_vBasicRenderTarget.size()].data(); }

		/**
		 * Swaps to the next render target.
		 */
		virtual void										Swap() { m_stBufferIdx = (m_stBufferIdx + 1) % m_vBasicRenderTarget.size(); }

		/**
		 * Tells the filter that rendering to the source buffer has completed and that it should filter the results.  The final buffer, along with
		 *	its width, height, bit-depth, and stride, are returned.
		 *
		 * \param _pui8Input The buffer to be filtered, which will be a pointer to one of the buffers returned by OutputBuffer() previously.  Its format will be that returned in InputFormat().
		 * \param _ui32Width On input, this is the width of the buffer in pixels.  On return, it is filled with the final width, in pixels, of the result.
		 * \param _ui32Height On input, this is the height of the buffer in pixels.  On return, it is filled with the final height, in pixels, of the result.
		 * \param _ui16BitDepth On input, this is the bit depth of the buffer.  On return, it is filled with the final bit depth of the result.
		 * \param _ui32Stride On input, this is the stride of the buffer.  On return, it is filled with the final stride, in bytes, of the result.
		 * \param _ui64PpuFrame The PPU frame associated with the input data.
		 * \param _ui64RenderStartCycle The cycle at which rendering of the first pixel began.
		 * \return Returns a pointer to the filtered output buffer.
		 */
		virtual uint8_t *									ApplyFilter( uint8_t * _pui8Input, uint32_t &/*_ui32Width*/, uint32_t &/*_ui32Height*/, uint16_t &/*_ui16BitDepth*/, uint32_t &/*_ui32Stride*/, uint64_t /*_ui64PpuFrame*/,
			uint64_t /*_ui64RenderStartCycle*/ ) { return _pui8Input; }

		/**
		 * Gets the render-target stride.
		 *
		 * \return Returns the render-target stride.
		 */
		inline size_t										OutputStride() const { return m_stStride; }

		/**
		 * Gets the output buffer's width in pixels.
		 *
		 * \return Returns the output buffer's width in pixels.
		 */
		inline uint32_t										OutputWidth() const { return m_ui32OutputWidth; }

		/**
		 * Gets the output buffer's height in pixels.
		 *
		 * \return Returns the output buffer's height in pixels.
		 */
		inline uint32_t										OutputHeight() const { return m_ui32OutputHeight; }

		/**
		 * Gets the bits-per-pixel of the final output.  Will be 16, 24, or 32.
		 *
		 * \return Returns the bits-per-pixel of the final output.
		 */
		virtual uint32_t									OutputBits() const { return 24; }

		/**
		 * Gets a pointer to the output buffer.
		 *
		 * \return Returns a pointer to the output buffer.
		 */
		virtual uint8_t *									OutputBuffer() { return nullptr; }

		/**
		 * If this is a GPU filter, some of the pipeline is different, and extra steps to manage the filter are needed.
		 * 
		 * \return Returns false.
		 **/
		virtual bool										IsGpuFilter() const { return false; }

		/**
		 * Which GPU API is being used?
		 * 
		 * \return Returns a LSN_GRAPHICS_API value indicating which GPU API is being used, if any.
		 **/
		virtual LSN_GRAPHICS_API							GpuApi() const { return LSN_GA_NONE; }


		/**
		 * Called when the filter is about to become active.
		 */
		virtual void										Activate() {
			//lsn::DebugA( "\r\n* * * * * Activate() * * * * *\r\n\r\n" );
		}

		/**
		 * Called when the filter is about to become inactive.
		 */
		virtual void										DeActivate() {
			//lsn::DebugA( "\r\n* * * * * DeActivate() * * * * *\r\n\r\n" );
		}

		/**
		 * Gets a BITMAP stride given its row width in bytes.
		 *
		 * \param _ui32RowWidth The row width in RGB(A) pixels.
		 * \param _ui32BitDepth The total bits for a single RGB(A) pixel.
		 * \return Returns the byte width rounded up to the nearest DWORD.
		 */
		static inline uint32_t								RowStride( uint32_t _ui32RowWidth, uint32_t _ui32BitDepth ) {
			return ((((_ui32RowWidth * _ui32BitDepth) + 31) & ~31) >> 3);
		}

		/**
		 * Fills a PPU render target with black (palette entry 0x0F, or RGB 0 with opaque alpha).
		 *
		 * \param _pui8Dst The render target to fill.
		 * \param _ui32W The width of the render target in pixels.
		 * \param _ui32H The height of the render target in pixels.
		 * \param _ui32Stride The stride of the render target in bytes.
		 * \param _pofFormat The format of the render target.
		 */
		static void											FillPpuBlack( uint8_t * _pui8Dst, uint32_t _ui32W, uint32_t _ui32H, uint32_t _ui32Stride, CDisplayClient::LSN_PPU_OUT_FORMAT _pofFormat );


	protected :
		// == Members.
		/** The render target for very basic software rendering.  N-buffered. */
		std::vector<std::vector<uint8_t>>					m_vBasicRenderTarget;
		/** The current buffer index. */
		size_t												m_stBufferIdx;
		/** The render-target stride. */
		size_t												m_stStride;
		/** The render-target width in pixels. */
		uint32_t											m_ui32OutputWidth;
		/** The render-target height in pixels. */
		uint32_t											m_ui32OutputHeight;
	};

}	// namespace lsn
