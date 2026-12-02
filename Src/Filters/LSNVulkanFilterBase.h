#ifdef LSN_VULKAN1

/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The base class for Vulkan 1.0 filters.
 */

#pragma once

#include "../LSNLSpiroNes.h"

#include "../GPU/Vulkan/LSNVulkan.h"
#include "../GPU/Vulkan/LSNVulkanDevice.h"
#include "../GPU/Vulkan/LSNVulkanBuffer.h"
#include "../GPU/Vulkan/LSNVulkanCommandBuffer.h"
#include "../GPU/Vulkan/LSNVulkanCommandPool.h"
#include "../GPU/Vulkan/LSNVulkanFence.h"
#include "../GPU/Vulkan/LSNVulkanSemaphore.h"
#include "../GPU/Vulkan/LSNVulkanImage.h"
#include "../GPU/Vulkan/LSNVulkanDeviceMemory.h"
#include "../GPU/Vulkan/LSNVulkanDescriptorPool.h"
#include "../GPU/Vulkan/LSNVulkanDescriptorSetLayout.h"

#include "../GPU/Vulkan/LSNVulkanPhosphor.h"
#include "../GPU/Vulkan/LSNVulkanResampler.h"
#include "../GPU/Vulkan/LSNVulkanTextureGamma.h"
#include "../GPU/Vulkan/LSNVulkanTexturePixelScaler.h"
#include "../GPU/Vulkan/LSNVulkanTextureRenderer.h"
#include "../Utilities/LSNUtilities.h"

#include "LSNGpuFilterBase.h"
#include "LSNNesPalette.h"
#include "LSNResamplerBase.h"

#ifdef LSN_WINDOWS
#include <Widget/LSWWidget.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>


namespace lsn {

	/**
	 * Class CVulkanFilterBase
	 * \brief The base class for Vulkan 1.0 filters.
	 *
	 * Description: Manages a shared Vulkan device and swap-chain context for all Vulkan-based
	 *	filters. Derived classes build their pipelines using this common device.
	 */
	class CVulkanFilterBase : public CGpuFilterBase {
	public :
		CVulkanFilterBase();
		virtual ~CVulkanFilterBase();


		// == Functions.
		/**
		 * Sets the basic parameters for the filter.
		 *
		 * \param _stBuffers The number of render targets to create.
		 * \param _ui16Width The console screen width.  Typically 256.
		 * \param _ui16Height The console screen height.  Typically 240.
		 * \return Returns the input format requested of the PPU.
		 */
		virtual CDisplayClient::LSN_PPU_OUT_FORMAT				Init( size_t _stBuffers, uint16_t _ui16Width, uint16_t _ui16Height ) override;
		
		/**
		 * Gets the GPU API targeted by this filter.
		 *
		 * \return Returns LSN_GA_VULKAN.
		 */
		virtual LSN_GRAPHICS_API								GpuApi() const override { return LSN_GA_VULKAN; }
		
		/**
		 * Called when the filter is about to become active.
		 */
		virtual void											Activate() override;
		
		/**
		 * Called when the filter is no longer active.
		 */
		virtual void											DeActivate() override;

		/**
		 * Reads the pending capture (if any) into the capture target now, waiting for the GPU to finish the frame that recorded it.  Captures
		 *	are normally read when the next frame is rendered; this gets the last one when capturing stops.
		 */
		virtual void											FlushCapture() override;

#ifdef LSN_WINDOWS
		/**
		 * Sets the window parent for the Vulkan rendering child target.
		 *
		 * \param _pwParent A pointer to the parent widget.
		 * \return Returns true if the parent was successfully set.
		 */
		static bool												SetRenderWindowParent( lsw::CWidget * _pwParent ) {
			if ( s_vgsState.vkDevice.GetDevice() ) {
				CVulkan::m_pfDeviceWaitIdle( s_vgsState.vkDevice.GetDevice() );
			}
			if ( s_vgsState.i32RefCnt != 0 ) { return false; }
			s_vgsState.pwParent = _pwParent;
			return true;
		}
#else
		/**
		 * Sets the target (the CAMetalLayer on macOS) into which the Vulkan filters render.  It cannot change while the device is in use.
		 *
		 * \param _pvTarget The target, or nullptr.
		 * \param _ui32W The width of the target, in pixels.
		 * \param _ui32H The height of the target, in pixels.
		 * \return Returns true if the target was set.
		 */
		static bool												SetRenderTarget( void * _pvTarget, uint32_t _ui32W, uint32_t _ui32H ) {
			if ( s_vgsState.vkDevice.GetDevice() ) {
				CVulkan::m_pfDeviceWaitIdle( s_vgsState.vkDevice.GetDevice() );
			}
			if ( s_vgsState.i32RefCnt != 0 && _pvTarget != s_vgsState.pvTarget ) { return false; }
			s_vgsState.pvTarget = _pvTarget;
			SetRenderTargetSize( _ui32W, _ui32H );
			return true;
		}

		/**
		 * Sets the size of the render target.
		 *
		 * \param _ui32W The width, in pixels.
		 * \param _ui32H The height, in pixels.
		 */
		static void												SetRenderTargetSize( uint32_t _ui32W, uint32_t _ui32H ) {
			s_vgsState.rScreenRect = lsw::LSW_RECT( 0, 0, LONG( _ui32W ), LONG( _ui32H ) );
			s_vgsState.vkDevice.SetTargetSize( _ui32W, _ui32H );
		}

		/**
		 * Determines whether the shared Vulkan device exists.
		 *
		 * \return Returns true if the device exists.
		 */
		static bool												HasDevice() { return s_vgsState.vkDevice.GetDevice() != VK_NULL_HANDLE; }

		/**
		 * Determines whether a render target has been set.
		 *
		 * \return Returns true if a target is set.
		 */
		static bool												HasTarget() { return s_vgsState.pvTarget != nullptr; }
#endif

		/**
		 * Check cooperative level and recover from device loss when possible.
		 *
		 * \return Returns true if the device is usable for this frame.
		 */
		static bool												HandleDeviceLoss() {
#ifdef LSN_WINDOWS
			if ( !s_vgsState.i32RefCnt || !s_vgsState.hWndTarget || !s_vgsState.vkDevice.GetDevice() ) { return false; }
#else
			if ( !s_vgsState.i32RefCnt || !s_vgsState.pvTarget || !s_vgsState.vkDevice.GetDevice() ) { return false; }
#endif
			return true;
		}

		/**
		 * Gets a reference to the shared Vulkan device.
		 *
		 * \return Returns a reference to the global CVulkanDevice instance.
		 */
		static CVulkanDevice &									Device() { return s_vgsState.vkDevice; }

		/**
		 * Presents the active swapchain frame to the target surface.
		 */
		void													Present();


		// == Common Pipeline Accessors ==
		/**
		 * Sets the vertical sharpness factor.
		 *
		 * \param _ui32Factor The multiplier for the vertical dimension before resampling.
		 */
		virtual void												SetVertSharpness( uint32_t _ui32Factor ) override { m_ui32VertSharpness = std::max<uint32_t>( 1, _ui32Factor ); }
		
		/**
		 * Gets the vertical sharpness factor.
		 *
		 * \return Returns the vertical sharpness factor.
		 */
		virtual uint32_t											GetVertSharpness() const override { return m_ui32VertSharpness; }
		
		/**
		 * Sets the horizontal sharpness factor.
		 *
		 * \param _ui32Factor The multiplier for the horizontal dimension before resampling.
		 */
		virtual void												SetHorSharpness( uint32_t _ui32Factor ) override { m_ui32HorSharness = std::max<uint32_t>( 1, _ui32Factor ); }
		
		/**
		 * Gets the horizontal sharpness factor.
		 *
		 * \return Returns the horizontal sharpness factor.
		 */
		virtual uint32_t											GetHorSharpness() const override { return m_ui32HorSharness; }

		/**
		 * Gets the effective vertical sharpness factor limited by the target window height.
		 *
		 * \param _uiOutH The height of the output window.
		 * \return Returns the clamped vertical sharpness factor.
		 */
		inline uint32_t											GetActualVertSharpness( uint32_t _uiOutH ) const {
			if ( !m_bDynamicScaling ) { return GetVertSharpness(); }
			return m_ui32RsrcH ? std::min<uint32_t>( static_cast<uint32_t>(std::ceil( _uiOutH / double( m_ui32RsrcH ) )), GetVertSharpness() ) : 1;
		}
		
		/**
		 * Gets the effective horizontal sharpness factor limited by the target window width.
		 *
		 * \param _uiOutW The width of the output window.
		 * \return Returns the clamped horizontal sharpness factor.
		 */
		inline uint32_t											GetActualHorSharpness( uint32_t _uiOutW ) const {
			if ( !m_bDynamicScaling ) { return GetHorSharpness(); }
			return m_ui32RsrcW ? std::min<uint32_t>( static_cast<uint32_t>(std::ceil( _uiOutW / double( m_ui32RsrcW ) )), GetHorSharpness() ) : 1;
		}

		/**
		 * Sets whether to use a 16-bit floating point format for the initial render target.
		 *
		 * \param _bUse16Bit If true, uses a 16-bit float format instead of 32-bit.
		 */
		inline void												Use16Target( bool _bUse16Bit ) { m_bUse16BitInitialTarget = _bUse16Bit; }
		
		/**
		 * Enables or disables the high-quality 2-pass resampler.
		 *
		 * \param _bUse If true, enables the high-quality resampler.
		 */
		virtual void												SetUseHighQualityResampler( bool _bUse ) override { m_bUseHighQualityResampler = _bUse; }
		
		/**
		 * Gets whether the high-quality resampler is enabled.
		 *
		 * \return Returns true if the high-quality resampler is enabled.
		 */
		virtual bool												GetUseHighQualityResampler() const override { return m_bUseHighQualityResampler; }

		/**
		 * Determines the optimal convolution filter based on the target resolution scaling.
		 *
		 * \param _ui32Width The target width.
		 * \param _ui32Height The target height.
		 * \return Returns the suggested filter function.
		 */
		virtual inline CResamplerBase::LSN_FILTER_FUNCS			GetPreferredConvolutionFilter( uint32_t _ui32Width, uint32_t _ui32Height ) {
			float fResolutionFactor = std::min( static_cast<float>(_ui32Width) / static_cast<float>(m_ui32RsrcW ? m_ui32RsrcW : 256), static_cast<float>(_ui32Height) / static_cast<float>(m_ui32RsrcH ? m_ui32RsrcH : 240) );
			return ConvolutionFilterForScale( fResolutionFactor );
		}

	protected :
		// == Types.
#pragma pack( push, 1 )
		/** A standard 2D vertex with position and UV coordinates. */
		struct LSN_XYZRHWTEX1 {
			float fX;											/**< The X position. */
			float fY;											/**< The Y position. */
			float fZ;											/**< The Z position. */
			float fW;											/**< The W coordinate. */
			float fU;											/**< The U texture coordinate. */
			float fV;											/**< The V texture coordinate. */
		};
#pragma pack( pop )

		/** Global state structure for managing the shared Vulkan device and target window. */
		struct LSN_VULKAN_GLOBAL_STATE {
#ifdef LSN_WINDOWS
			lsw::CWidget *										pwParent = nullptr;			/**< The parent widget container. */
			HWND												hWndTarget = NULL;			/**< The child window handle used for Vulkan rendering on Windows. */
#else
			void *												pvTarget = nullptr;			/**< The opaque target handle for non-Windows platforms (e.g., CAMetalLayer). */
#endif
			CVulkanDevice										vkDevice;					/**< The shared Vulkan logical device. */
			int32_t												i32RefCnt = 0;				/**< The reference count tracking active filters using the device. */
			lsw::LSW_RECT										rScreenRect;				/**< The client area bounds. */
			bool												bValidState = false;		/**< True if the device and swapchain are successfully initialized. */

			/**
			 * Initializes the shared Vulkan device and swapchain.
			 *
			 * \return Returns true on success.
			 */
			bool												CreateVulkan();
			
			/**
			 * Creates the child window/view target for rendering.
			 *
			 * \return Returns true on success.
			 */
			bool												CreateTargetChild();
			
			/**
			 * Destroys the shared Vulkan device if the reference count reaches zero.
			 */
			void												DestroyVulkan();
			
			/**
			 * Updates the bounds of the child target window/view to match the parent.
			 *
			 * \return Returns true on success.
			 */
			bool												LayoutTargetChild();

			~LSN_VULKAN_GLOBAL_STATE() {
				if ( i32RefCnt ) {
					lsn::DebugA( "\r\n* * * * * LSN_VULKAN_GLOBAL_STATE::~LSN_VULKAN_GLOBAL_STATE():i32RefCnt NOT 0 * * * * *\r\n\r\n" );
				}
#ifdef LSN_WINDOWS
				if ( hWndTarget ) {
					lsn::DebugA( "\r\n* * * * * LSN_VULKAN_GLOBAL_STATE::~LSN_VULKAN_GLOBAL_STATE():hWndTarget NOT DESTROYED * * * * *\r\n\r\n" );
					::DestroyWindow( hWndTarget );
					hWndTarget = NULL;
				}
#else
				if ( pvTarget ) {
					lsn::DebugA( "\r\n* * * * * LSN_VULKAN_GLOBAL_STATE::~LSN_VULKAN_GLOBAL_STATE():pvTarget NOT DESTROYED * * * * *\r\n\r\n" );
					pvTarget = nullptr;
				}
#endif
			}
		};


		// == Members.
#ifdef LSN_WINDOWS
		static const wchar_t *									LSN_VULKAN_TARGET_CLASS;			/**< Global: window class name for the Vulkan child target (Windows only). */
#endif
		static LSN_VULKAN_GLOBAL_STATE							s_vgsState;							/**< The global Vulkan state containing the shared device. */
		static constexpr uint64_t								LSN_MAX_UI_GPU_WAIT = 2ULL * 1000ULL * 1000ULL;	/**< The longest (in nanoseconds; 2 ms) the UI thread waits for the GPU to retire the previous frame before dropping the new one. */
		static constexpr uint64_t								LSN_MAX_FRAME_GPU_WAIT = 100ULL * 1000ULL * 1000ULL;	/**< The longest (in nanoseconds; 100 ms) the heavier filters wait for the previous frame or a swap-chain image before dropping the new frame. */
		static constexpr uint64_t								LSN_MAX_CAPTURE_GPU_WAIT = 1000ULL * 1000ULL * 1000ULL;	/**< The longest (in nanoseconds; 1 s) any filter waits for the GPU while capturing (recording a movie).  Every frame must be rendered then, but a GPU or presentation engine that stops responding must not freeze the UI thread forever. */

		CVulkanDevice *											m_pvkDevice = nullptr;				/**< Pointer to the shared Vulkan device. */

		// == Frame Sync and Command Records ==
		CVulkanCommandPool										m_cpCommandPool;					/**< Command pool for managing the active frame. */
		CVulkanCommandBuffer									m_cbCommandBuffer;					/**< Command buffer for recording passes. */
		CVulkanFence											m_fRenderFence;						/**< GPU to CPU synchronization fence. */
		CVulkanSemaphore										m_sImageAvailable;					/**< Semaphore signaled when the swapchain image is ready. */
		CVulkanSemaphore										m_sRenderFinished;					/**< Semaphore signaled when drawing commands complete. */
		uint32_t												m_ui32ImageIndex = 0;				/**< The active swapchain image index for the current frame. */
		bool													m_bCanPresent = false;				/**< Signals to the external presenter if queueing succeeded. */

		// == Common Pipeline Components ==
		CVulkanTextureGamma										m_tgGamma;							/**< The gamma correction hardware pass. */
		CVulkanPhosphor											m_pPhosphor;						/**< The phosphor decay simulation pass. */
		CVulkanTexturePixelScaler								m_tpsScaler;						/**< The nearest-neighbor integer scaler pass. */
		CVulkanResampler										m_rsResampler;						/**< The high-quality 2-pass resampler. */
		CVulkanTextureRenderer									m_trRenderer;						/**< The final backbuffer copy pass. */

		// == Framebuffers and Memory Targets ==
		std::unique_ptr<CVulkanImage>							m_piGamma;							/**< The target image for the gamma pass. */
		std::unique_ptr<CVulkanDeviceMemory>					m_pdmGammaMemory;					/**< The memory backing the gamma image. */
		CVulkan::LSN_IMAGE_VIEW									m_ivGammaView;						/**< The image view for the gamma pass target. */
		CVulkan::LSN_FRAMEBUFFER								m_fbGamma;							/**< The framebuffer for the gamma pass. */

		std::unique_ptr<CVulkanImage>							m_piResampled;						/**< The target image for the resampler pass. */
		std::unique_ptr<CVulkanDeviceMemory>					m_pdmResampledMemory;				/**< The memory backing the resampler image. */
		CVulkan::LSN_IMAGE_VIEW									m_ivResampledView;					/**< The image view for the resampler target. */
		CVulkan::LSN_FRAMEBUFFER								m_fbResampled;						/**< The framebuffer for the resampler pass. */
		
		CVulkan::LSN_FRAMEBUFFER								m_fbScaler;							/**< The framebuffer constructed around the scaler's internal image. */

		std::vector<VkImage>									m_vSwapImages;						/**< The array of swapchain images. */
		std::vector<CVulkan::LSN_IMAGE_VIEW>					m_vSwapViews;						/**< The array of swapchain image views. */
		std::vector<CVulkan::LSN_FRAMEBUFFER>					m_vSwapFramebuffers;				/**< The array of swapchain framebuffers. */
		uint64_t												m_ui64SwapGeneration = 0;			/**< The generation of the swap chain from which m_vSwapViews and m_vSwapFramebuffers were made. */
		VkFormat												m_fBackBufferFormat = VK_FORMAT_UNDEFINED;	/**< The format for which m_rpBackBufferPass and m_rpBackBufferClearPass were created. */
		std::vector<uint8_t>									m_vSwapCleared;						/**< One per swap-chain image:  non-zero once the image has been cleared since it was created or since the output rectangle changed. */
		lsw::LSW_RECT											m_rLastOutput = lsw::LSW_RECT( 0, 0, 0, 0 );	/**< The output rectangle of the last frame, used to detect when the parts outside it must be cleared again. */

		// == Render Passes & Descriptors ==
		CVulkan::LSN_RENDER_PASS								m_rpGammaPass;						/**< The render pass format utilized by the gamma step. */
		CVulkan::LSN_RENDER_PASS								m_rpScalerPass;						/**< The render pass format utilized by the integer scaler and resampler steps. */
		CVulkan::LSN_RENDER_PASS								m_rpBackBufferPass;					/**< The render pass that outputs to the swap-chain back buffer, keeping its contents outside the output rectangle. */
		CVulkan::LSN_RENDER_PASS								m_rpBackBufferClearPass;			/**< The render pass that outputs to the swap-chain back buffer after clearing it (used once per image after a change). */

		CVulkan::LSN_SAMPLER									m_sPointSampler;					/**< A shared nearest-neighbor sampler. */
		CVulkan::LSN_SAMPLER									m_sLinearSampler;					/**< A shared bilinear sampler. */

		CVulkanDescriptorSetLayout								m_dslCommonLayout;					/**< The shared descriptor set layout for single-texture passes. */
		std::unique_ptr<CVulkanDescriptorPool>					m_pdpDescriptorPool;				/**< The pool allocating descriptor sets for the pipeline linkage. */
		
		CVulkan::LSN_DESCRIPTOR_SET								m_dsGammaSet;						/**< The descriptor set linking input to the gamma pass. */
		CVulkan::LSN_DESCRIPTOR_SET								m_dsScalerSet;						/**< The descriptor set linking input to the scaler pass. */
		CVulkan::LSN_DESCRIPTOR_SET								m_dsRendererSet;					/**< The descriptor set linking input to the final renderer pass. */

		uint32_t												m_ui32ScalerTargetW = 0;			/**< The absolute width in pixels of the intermediate scaling render target from the previous allocation. */
		uint32_t												m_ui32ScalerTargetH = 0;			/**< The absolute height in pixels of the intermediate scaling render target from the previous allocation. */

		uint32_t												m_ui32RsrcW = 0;					/**< The base tracked width of the source textures. */
		uint32_t												m_ui32RsrcH = 0;					/**< The base tracked height of the source textures. */
		uint32_t												m_ui32ResampledTargetW = 0;			/**< The tracked width of the resampler target. */
		uint32_t												m_ui32ResampledTargetH = 0;			/**< The tracked height of the resampler target. */
		uint32_t												m_ui32VertSharpness = 3;			/**< The vertical prescale integer factor. */
		uint32_t												m_ui32HorSharness = 1;				/**< The horizontal prescale integer factor. */
		bool													m_bUse16BitInitialTarget = true;	/**< Uses 16-bit intermediate formats if true. */
		bool													m_bUseHighQualityResampler = true;	/**< Executes the 2-pass convolution resampler if true. */

		// == Capture ==
		CVulkanBuffer											m_bCaptureBuffer;					/**< The host-visible buffer into which captured images are copied. */
		CVulkanDeviceMemory										m_dmCaptureMemory;					/**< The memory backing m_bCaptureBuffer. */
		void *													m_pvCaptureMapped = nullptr;		/**< m_dmCaptureMemory, persistently mapped. */
		VkDeviceSize											m_dsCaptureSize = 0;				/**< The size of m_bCaptureBuffer in bytes. */
		uint64_t												m_ui64CapturePpuFrame = 0;			/**< The PPU frame whose capture is pending. */
		uint32_t												m_ui32CaptureW = 0;					/**< The width of the pending capture. */
		uint32_t												m_ui32CaptureH = 0;					/**< The height of the pending capture. */
		LSN_CAPTURE_FORMAT										m_cfCaptureFormat = LSN_CF_UNKNOWN;	/**< The format of the pending capture. */
		bool													m_bCaptureCoherent = false;			/**< True if m_dmCaptureMemory is host-coherent (no invalidation needed). */
		bool													m_bCapturePending = false;			/**< True if a copy into m_bCaptureBuffer was recorded and has not been read yet. */


		// == Functions.
		/**
		 * Registers the custom Win32 child window class used for the rendering surface.
		 *
		 * \return Returns true if the class registered successfully.
		 */
		static bool LSN_FASTCALL								RegisterVulkanTargetClass();
		
		/**
		 * Triggers a layout update and swapchain resize.
		 *
		 * \return Returns true on success.
		 */
		static bool												OnSizeVulkan();

		/**
		 * Ensures that the intermediate images and framebuffers are sized correctly to match the incoming data.
		 *
		 * \param _pvkDevice The active Vulkan device.
		 * \param _ui32NativeW The unscaled native output width.
		 * \param _ui32NativeH The unscaled native output height.
		 * \return Returns true on success.
		 */
		bool													EnsureBaseSizeAndResources( CVulkanDevice * _pvkDevice, uint32_t _ui32NativeW, uint32_t _ui32NativeH );
		
		/**
		 * Releases base intermediate resources depending on the native source size.
		 */
		void													ReleaseBaseSizeDependents();
		
		/**
		 * Releases resources tied directly to the backbuffer count and extent of the swapchain.
		 */
		void													ReleaseSwapchainResources();

		/**
		 * Renders the common Vulkan pipeline components sequentially.
		 *
		 * \param _pvkDevice The active Vulkan device.
		 * \param _pcbCommandBuffer The command buffer in which to record pass commands.
		 * \param _ivSrc The incoming image view generated by the emulator core.
		 * \param _sSrcSampler The sampler used to read the initial source image.
		 * \param _ui32NativeW The base resolution width (prior to scaling).
		 * \param _ui32NativeH The base resolution height (prior to scaling).
		 * \param _rOutput The destination rectangle on the target window.
		 * \param _ui32ImageIndex The active swapchain backbuffer index being rendered to.
		 * \param _bFlipY Determines whether the integer scaler pass should flip the Y axis.
		 * \return Returns true if pipeline execution was successfully recorded.
		 */
		bool													RenderBase( CVulkanDevice * _pvkDevice, CVulkanCommandBuffer * _pcbCommandBuffer, VkImageView _ivSrc, VkSampler _sSrcSampler, uint32_t _ui32NativeW, uint32_t _ui32NativeH, const lsw::LSW_RECT &_rOutput, uint32_t _ui32ImageIndex, bool _bFlipY = false );

		/**
		 * Records the passes of RenderBase().  RenderBase() makes the swap-chain image presentable if this fails.
		 *
		 * \param _pvkDevice The active Vulkan device.
		 * \param _pcbCommandBuffer The command buffer in which to record pass commands.
		 * \param _ivSrc The incoming image view generated by the emulator core.
		 * \param _sSrcSampler The sampler used to read the initial source image.
		 * \param _ui32NativeW The base resolution width (prior to scaling).
		 * \param _ui32NativeH The base resolution height (prior to scaling).
		 * \param _rOutput The destination rectangle on the target window.
		 * \param _ui32ImageIndex The active swapchain backbuffer index being rendered to.
		 * \param _bFlipY Determines whether the integer scaler pass should flip the Y axis.
		 * \return Returns true if pipeline execution was successfully recorded.
		 */
		bool													RenderBasePasses( CVulkanDevice * _pvkDevice, CVulkanCommandBuffer * _pcbCommandBuffer, VkImageView _ivSrc, VkSampler _sSrcSampler, uint32_t _ui32NativeW, uint32_t _ui32NativeH, const lsw::LSW_RECT &_rOutput, uint32_t _ui32ImageIndex, bool _bFlipY );
		
		/**
		 * Helper to construct a standard rendering pass format layout.
		 *
		 * \param _fFormat The image format expected for the attachment.
		 * \param _rpPass The wrapper object receiving the created render pass.
		 * \param _bIsBackBuffer True if the layout should transition to PRESENT_SRC_KHR at the end of the pass.  A back-buffer pass keeps the
		 *	contents of the image (which must already be in VK_IMAGE_LAYOUT_PRESENT_SRC_KHR) unless _bClear is true.
		 * \param _bClear For a back-buffer pass, true to clear the image (in any layout) instead of keeping its contents.
		 * \return Returns true if the pass created successfully.
		 */
		bool													CreateRenderPass( VkFormat _fFormat, CVulkan::LSN_RENDER_PASS &_rpPass, bool _bIsBackBuffer = false, bool _bClear = false );
		
		/**
		 * Binds an image view and a sampler dynamically to the specified descriptor set.
		 *
		 * \param _dsSet The target descriptor set to modify.
		 * \param _ivView The image view to bind to binding 0.
		 * \param _sSampler The sampler to bind to binding 0.
		 */
		void													UpdateDescriptorSet( VkDescriptorSet _dsSet, VkImageView _ivView, VkSampler _sSampler );

		/**
		 * Creates the point sampler, m_sPointSampler.
		 * 
		 * \param _dDevice The Vulkan device.
		 * \return Returns true if creating the point sampler m_sPointSampler succeeded.
		 **/
		bool													CreateSamplers( VkDevice _dDevice );

		/**
		 * Waits at most LSN_MAX_UI_GPU_WAIT nanoseconds for the GPU to retire the previous frame (m_fRenderFence).  ApplyFilter() runs
		 *	on the UI thread, which must not wait on the GPU for long:  while it waits, the emulator thread posts the next draw request,
		 *	and while posted messages are pending, Windows generates no WM_PAINT for any window on the thread.  Drop the frame when this
		 *	returns false.  Check it before touching anything the previous frame used (uploads, descriptor sets, size-dependent resources).
		 *
		 * While capturing (recording a movie), every frame must be rendered, so it waits up to LSN_MAX_CAPTURE_GPU_WAIT instead.
		 *
		 * \param _ui64TimeoutNs The longest to wait when not capturing, in nanoseconds.
		 * \return Returns true if the previous frame has retired and the resources it used can be modified.
		 */
		bool													PrevFrameRetired( uint64_t _ui64TimeoutNs = LSN_MAX_UI_GPU_WAIT );

		/**
		 * Acquires the next swap-chain image without waiting.  On VK_SUCCESS or VK_SUBOPTIMAL_KHR, m_ui32ImageIndex is set and
		 *	m_sImageAvailable will be signaled, so the frame must be submitted (waiting on m_sImageAvailable) and presented; Present()
		 *	re-creates a suboptimal swap chain afterward.  On VK_ERROR_OUT_OF_DATE_KHR, the swap chain is re-created.  Any other result
		 *	(VK_NOT_READY, for example) acquired nothing:  drop the frame.
		 *
		 * While capturing (recording a movie), it waits up to LSN_MAX_CAPTURE_GPU_WAIT for an image.
		 *
		 * \param _ui64TimeoutNs The longest to wait for an image when not capturing, in nanoseconds (0 never waits).
		 * \return Returns the result of vkAcquireNextImageKHR().
		 */
		VkResult												AcquireNextImage( uint64_t _ui64TimeoutNs = 0 );

		/**
		 * Submits the frame's command buffer, signaling m_fRenderFence (which the caller has reset).  If the submission fails, the fence is
		 *	signaled by an empty submission so that the next PrevFrameRetired() does not wait for a frame that will never finish.
		 *
		 * \param _siSubmit The submission.
		 * \return Returns true if the frame was submitted (and so can be presented).
		 */
		bool													SubmitFrame( const VkSubmitInfo &_siSubmit );

		/**
		 * Records commands that copy an area of an image into the capture buffer, to be read by ReadCapture() after the GPU has finished the
		 *	frame.  The image is returned to _ilLayout afterward.  The image must have been created with VK_IMAGE_USAGE_TRANSFER_SRC_BIT.
		 *
		 * \param _cbCmd The command buffer in which to record the copy.
		 * \param _iImage The image to copy.
		 * \param _fFormat The format of _iImage.
		 * \param _ilLayout The layout _iImage is in when the copy is recorded, and to which it is returned.
		 * \param _ui32ImageW The width of _iImage.
		 * \param _ui32ImageH The height of _iImage.
		 * \param _rArea The area of _iImage to copy.  It is clipped to the image.
		 * \return Returns true if the copy was recorded.
		 */
		bool													RecordImageCapture( VkCommandBuffer _cbCmd, VkImage _iImage, VkFormat _fFormat, VkImageLayout _ilLayout, uint32_t _ui32ImageW, uint32_t _ui32ImageH, const lsw::LSW_RECT &_rArea );

		/**
		 * Copies the pending capture (if any) into the capture target (m_pcbCapture).  Must only be called once the frame that recorded the
		 *	copy has retired.  If capturing has stopped, the capture resources are released.
		 */
		void													ReadCapture();

		/**
		 * Ensures the capture buffer can hold at least the given number of bytes.
		 *
		 * \param _dsSize The number of bytes the capture buffer must hold.
		 * \return Returns true if the capture buffer is large enough.
		 */
		bool													EnsureCaptureBuffer( VkDeviceSize _dsSize );

		/**
		 * Releases the capture buffer and its memory.  The GPU must not be using them.
		 */
		void													ReleaseCaptureResources();

		/**
		 * Gets the capture format matching a Vulkan format.
		 *
		 * \param _fFormat The Vulkan format to convert.
		 * \return Returns the matching capture format or LSN_CF_UNKNOWN if the format is not supported for capturing.
		 */
		static LSN_CAPTURE_FORMAT								CaptureFormat( VkFormat _fFormat );

		/**
		 * Gets the output transform for the final pass into the swap chain:  the host display transform, adjusted for whether the
		 *	swap-chain format applies the sRGB curve itself.
		 *
		 * \param _pvkDevice The device whose swap-chain format is used.
		 * \return Returns the output transform.
		 **/
		inline CColorSpace::LSN_OUTPUT_TRANSFORM				BackBufferTransform( const CVulkanDevice * _pvkDevice ) const {
			CColorSpace::LSN_OUTPUT_TRANSFORM otRet = OutputTransform();
			otRet.bSrgbTarget = CVulkan::IsSrgbFormat( _pvkDevice->GetSwapFormat() );
			return otRet;
		}
	};

}	// namespace lsn

#endif	// #ifdef LSN_VULKAN1
