#ifdef LSN_VULKAN1

/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The base class for Vulkan 1.0 filters.
 */

#include "LSNVulkanFilterBase.h"
#include "../Utilities/LSNUtilities.h"

#ifdef LSN_WINDOWS
#include <Base/LSWBase.h>
#include <Base/LSWWndClassEx.h>
#endif

#include <algorithm>
#include <cstring>

namespace lsn {

	// == Members.
#ifdef LSN_WINDOWS
	/** Global: window class name for the Vulkan child target. */
	const wchar_t * CVulkanFilterBase::LSN_VULKAN_TARGET_CLASS = L"LSN_VULKAN_TARGET";
#endif

	/** The global Vulkan state containing the shared device. */
	CVulkanFilterBase::LSN_VULKAN_GLOBAL_STATE CVulkanFilterBase::s_vgsState;

	CVulkanFilterBase::CVulkanFilterBase() {
	}
	CVulkanFilterBase::~CVulkanFilterBase() {
	}

	// == Functions.
	/**
	 * Sets the basic parameters for the filter.
	 *
	 * \param _stBuffers The number of render targets to create.
	 * \param _ui16Width The console screen width.  Typically 256.
	 * \param _ui16Height The console screen height.  Typically 240.
	 * \return Returns the input format requested of the PPU.
	 */
	CDisplayClient::LSN_PPU_OUT_FORMAT CVulkanFilterBase::Init( size_t _stBuffers, uint16_t _ui16Width, uint16_t _ui16Height ) {
		m_vBasicRenderTarget.resize( _stBuffers );

		const uint16_t wBitDepth = uint16_t( OutputBits() );
		const uint32_t dwStride = uint32_t( RowStride( _ui16Width, wBitDepth ) );
		for ( auto I = m_vBasicRenderTarget.size(); I--; ) {
			m_vBasicRenderTarget[I].resize( dwStride * _ui16Height );	
		}
		m_stStride = size_t( _ui16Width * sizeof( uint16_t ) );
		return InputFormat();
	}

	/**
	 * Called when the filter is about to become active.
	 */
	void CVulkanFilterBase::Activate() {
		CGpuFilterBase::Activate();
	}

	/**
	 * Called when the filter is no longer active.
	 */
	void CVulkanFilterBase::DeActivate() {
		if ( m_pvkDevice && m_pvkDevice->GetDevice() ) {
			CVulkan::m_pfDeviceWaitIdle( m_pvkDevice->GetDevice() );
		}

		// Tear down all modular components.
		m_tgGamma.Reset();
		m_pPhosphor.Reset();
		m_tpsScaler.Reset();
		m_rsResampler.Reset();
		m_trRenderer.Reset();

		// Tear down base render passes.
		m_rpGammaPass.Reset();
		m_rpScalerPass.Reset();
		m_rpBackBufferPass.Reset();
		m_rpBackBufferClearPass.Reset();

		ReleaseBaseSizeDependents();

		// Clear descriptor layouts and pools.
		m_dsGammaSet.Reset();
		m_dsScalerSet.Reset();
		m_dsRendererSet.Reset();

		m_dslCommonLayout.Reset();
		if ( m_pdpDescriptorPool.get() ) { m_pdpDescriptorPool->Reset(); }
		m_pdpDescriptorPool.reset();

		// Clear samplers.
		m_sPointSampler.Reset();
		m_sLinearSampler.Reset();

		ReleaseSwapchainResources();
		ReleaseCaptureResources();

		// Purge the base command components and synchronization primitives
		// so they are forced to rebuild if the device is destroyed.
		m_cbCommandBuffer.Reset();
		m_cpCommandPool.Reset();

		m_fRenderFence.Reset();
		m_sImageAvailable.Reset();
		m_sRenderFinished.Reset();

		if ( m_pvkDevice ) {
			s_vgsState.DestroyVulkan();
			m_pvkDevice = nullptr;
		}

		CGpuFilterBase::DeActivate();
	}

	/**
	 * Presents the active swapchain frame to the target surface.
	 */
	void CVulkanFilterBase::Present() {
		if LSN_UNLIKELY( !s_vgsState.bValidState || !m_pvkDevice || !m_sRenderFinished.Get() || !m_bCanPresent ) { return; }
		m_bCanPresent = false; // Consume standard readiness.
		
		VkQueue qQueue = m_pvkDevice->GetCommandQueue();
		if ( !qQueue ) { return; }

		VkSwapchainKHR scSwapchains[] = { m_pvkDevice->GetSwapChain() };
		VkPresentInfoKHR piPresent = { VK_STRUCTURE_TYPE_PRESENT_INFO_KHR };
		piPresent.waitSemaphoreCount = 1;
		VkSemaphore sSemaphores[] = { m_sRenderFinished.Get() };
		piPresent.pWaitSemaphores = sSemaphores;
		piPresent.swapchainCount = 1;
		piPresent.pSwapchains = scSwapchains;
		piPresent.pImageIndices = &m_ui32ImageIndex;

		VkResult rRes = CVulkan::m_pfQueuePresentKHR( qQueue, &piPresent );
		if ( rRes == VK_ERROR_OUT_OF_DATE_KHR || rRes == VK_SUBOPTIMAL_KHR ) {
			m_pvkDevice->ResizeSwapChain();
		}
	}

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
	bool CVulkanFilterBase::PrevFrameRetired( uint64_t _ui64TimeoutNs ) {
		if LSN_UNLIKELY( !m_pvkDevice || !m_pvkDevice->GetDevice() ) { return false; }
		VkFence fFence = m_fRenderFence.Get();
		if LSN_UNLIKELY( fFence == VK_NULL_HANDLE ) { return false; }
		// While capturing (recording a movie), every frame must be rendered, so wait longer (but never forever:  a dropped frame is
		//	reported when the recording stops, while a frozen UI thread loses the whole recording).
		return CVulkan::m_pfWaitForFences( m_pvkDevice->GetDevice(), 1, &fFence, VK_TRUE, m_pcbCapture ? LSN_MAX_CAPTURE_GPU_WAIT : _ui64TimeoutNs ) == VK_SUCCESS;
	}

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
	VkResult CVulkanFilterBase::AcquireNextImage( uint64_t _ui64TimeoutNs ) {
		if LSN_UNLIKELY( !m_pvkDevice || !m_pvkDevice->GetDevice() || m_pvkDevice->GetSwapChain() == VK_NULL_HANDLE ) { return VK_ERROR_INITIALIZATION_FAILED; }
		// A timeout of 0 never blocks; it returns VK_NOT_READY while the presentation engine holds every image.  While capturing (recording
		//	a movie), every frame must be rendered, so wait for an image instead (but never forever).
		m_pvkDevice->SetDisplayOutput( GetDisplaySettings() );
		m_pvkDevice->SetVSync( VSync() );
		if ( m_pvkDevice->OutputFormatDirty() ) { m_pvkDevice->ResizeSwapChain(); }
		VkResult rRes = CVulkan::m_pfAcquireNextImageKHR( m_pvkDevice->GetDevice(), m_pvkDevice->GetSwapChain(), m_pcbCapture ? LSN_MAX_CAPTURE_GPU_WAIT : _ui64TimeoutNs,
			m_sImageAvailable.Get(), VK_NULL_HANDLE, &m_ui32ImageIndex );
		if ( rRes == VK_ERROR_OUT_OF_DATE_KHR ) {
			m_pvkDevice->ResizeSwapChain();
		}
		return rRes;
	}

	/**
	 * Submits the frame's command buffer, signaling m_fRenderFence (which the caller has reset).  If the submission fails, the fence is
	 *	signaled by an empty submission so that the next PrevFrameRetired() does not wait for a frame that will never finish.
	 *
	 * \param _siSubmit The submission.
	 * \return Returns true if the frame was submitted (and so can be presented).
	 */
	bool CVulkanFilterBase::SubmitFrame( const VkSubmitInfo &_siSubmit ) {
		if LSN_UNLIKELY( !m_pvkDevice ) { return false; }
		VkQueue qQueue = m_pvkDevice->GetCommandQueue();
		if LSN_UNLIKELY( !qQueue ) { return false; }
		if LSN_LIKELY( CVulkan::m_pfQueueSubmit( qQueue, 1, &_siSubmit, m_fRenderFence.Get() ) == VK_SUCCESS ) { return true; }
		CVulkan::m_pfQueueSubmit( qQueue, 0, nullptr, m_fRenderFence.Get() );
		return false;
	}

	/**
	 * Registers the custom Win32 child window class used for the rendering surface.
	 *
	 * \return Returns true if the class registered successfully.
	 */
	bool LSN_FASTCALL CVulkanFilterBase::RegisterVulkanTargetClass() {
#ifdef LSN_WINDOWS
		lsw::CWndClassEx wceEx(
			[]( HWND _hWnd, UINT _uMsg, WPARAM _wParam, LPARAM _lParam )->LRESULT {
				switch ( _uMsg ) {
					case WM_ERASEBKGND : { return 1; }
					case WM_PAINT : {
						PAINTSTRUCT ps;
						::BeginPaint( _hWnd, &ps );
						::EndPaint( _hWnd, &ps );
						return 0;
					}
					case WM_PRINTCLIENT : { return 0; }
				}
				return ::DefWindowProcW( _hWnd, _uMsg, _wParam, _lParam );
			}, LSN_VULKAN_TARGET_CLASS, CS_DBLCLKS | CS_OWNDC, lsw::CBase::GetThisHandle(), NULL, ::LoadCursorW( NULL, IDC_ARROW ), NULL );
		return lsw::CBase::RegisterClassExW( wceEx.Obj() ) != 0;
#else
		// Platforms such as macOS/iOS use CAMetalLayer backed by NSView/UIView without manual window class registration.
		return true;
#endif
	}

	/**
	 * Triggers a layout update and swapchain resize.
	 *
	 * \return Returns true on success.
	 */
	bool CVulkanFilterBase::OnSizeVulkan() {
		s_vgsState.LayoutTargetChild();
		if ( s_vgsState.bValidState ) {
			if ( !s_vgsState.vkDevice.ResizeSwapChain() ) { return false; }
		}
		return true;
	}

	/**
	 * Ensures that the intermediate images and framebuffers are sized correctly to match the incoming data.
	 *
	 * \param _pvkDevice The active Vulkan device.
	 * \param _ui32NativeW The unscaled native output width.
	 * \param _ui32NativeH The unscaled native output height.
	 * \return Returns true on success.
	 */
	bool CVulkanFilterBase::EnsureBaseSizeAndResources( CVulkanDevice * _pvkDevice, uint32_t _ui32NativeW, uint32_t _ui32NativeH ) {
		if LSN_UNLIKELY( !_ui32NativeW || !_ui32NativeH || _ui32NativeW > 32768 || _ui32NativeH > 32768 ) { return false; }
		if LSN_UNLIKELY( !_pvkDevice || !_pvkDevice->GetDevice() ) { return false; }
		VkDevice dDevice = _pvkDevice->GetDevice();

		if LSN_UNLIKELY( _pvkDevice->GetSwapChain() == VK_NULL_HANDLE ) { return false; }
		uint32_t ui32ImageCount = 0;
		if LSN_UNLIKELY( CVulkan::m_pfGetSwapchainImagesKHR( dDevice, _pvkDevice->GetSwapChain(), &ui32ImageCount, nullptr ) != VK_SUCCESS || !ui32ImageCount ) { return false; }
		
		std::vector<VkImage> vTempImages;
		try {
			vTempImages.resize( ui32ImageCount );
		}
		catch ( ... ) { return false; }
		if LSN_UNLIKELY( CVulkan::m_pfGetSwapchainImagesKHR( dDevice, _pvkDevice->GetSwapChain(), &ui32ImageCount, vTempImages.data() ) < VK_SUCCESS ) { return false; }
		vTempImages.resize( ui32ImageCount );

		// The generation changes whenever the swap chain is re-created (image handles can be reused, so they cannot tell).
		const bool bRebuildSwapchain = m_ui64SwapGeneration != _pvkDevice->SwapChainGeneration() || m_vSwapImages.size() != ui32ImageCount;

		if LSN_UNLIKELY( bRebuildSwapchain ) {
			ReleaseSwapchainResources();
			// The views of the old swap chain's images are gone, so the old swap chain can go too.
			_pvkDevice->DestroyRetiredSwapChains();
			m_ui64SwapGeneration = _pvkDevice->SwapChainGeneration();

			try {
				m_vSwapImages = std::move( vTempImages );
				m_vSwapViews.resize( ui32ImageCount );
				m_vSwapFramebuffers.resize( ui32ImageCount );
				m_vSwapCleared.assign( ui32ImageCount, 0 );
			}
			catch ( ... ) {
				ReleaseSwapchainResources();
				return false;
			}

			if ( m_fBackBufferFormat != _pvkDevice->GetSwapFormat() ) {
				m_rpBackBufferPass.Reset();
				m_rpBackBufferClearPass.Reset();
			}
			if ( !m_rpBackBufferPass.Valid() ) { CreateRenderPass( _pvkDevice->GetSwapFormat(), m_rpBackBufferPass, true, false ); }
			if ( !m_rpBackBufferClearPass.Valid() ) { CreateRenderPass( _pvkDevice->GetSwapFormat(), m_rpBackBufferClearPass, true, true ); }
			m_fBackBufferFormat = _pvkDevice->GetSwapFormat();

			// The framebuffers must match the swap-chain images, which can differ from the client area (the swap chain is clamped
			//	to the surface limits, and it is re-created a little after the window changes size).
			const VkExtent2D eSwapExtent = _pvkDevice->GetSwapExtent();
			uint32_t ui32W = eSwapExtent.width;
			uint32_t ui32H = eSwapExtent.height;

			for ( uint32_t I = 0; I < ui32ImageCount; ++I ) {
				VkImageViewCreateInfo ivciViewInfo = { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
				ivciViewInfo.image = m_vSwapImages[I];
				ivciViewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
				ivciViewInfo.format = _pvkDevice->GetSwapFormat();
				ivciViewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
				ivciViewInfo.subresourceRange.levelCount = 1;
				ivciViewInfo.subresourceRange.layerCount = 1;
				m_vSwapViews[I].Create( dDevice, &ivciViewInfo );

				VkFramebufferCreateInfo fbciInfo = { VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO };
				fbciInfo.renderPass = m_rpBackBufferPass.rpRenderPass;
				fbciInfo.attachmentCount = 1;
				fbciInfo.pAttachments = &m_vSwapViews[I].ivImageView;
				fbciInfo.width = ui32W;
				fbciInfo.height = ui32H;
				fbciInfo.layers = 1;
				m_vSwapFramebuffers[I].Create( dDevice, &fbciInfo );
			}
		}

		if LSN_UNLIKELY( !m_cpCommandPool.Get() ) {
			m_cpCommandPool.CreateCommandPool( dDevice, 0, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT );
			m_cbCommandBuffer.CreateCommandBuffer( dDevice, m_cpCommandPool.Get(), VK_COMMAND_BUFFER_LEVEL_PRIMARY );
			m_fRenderFence.CreateFence( dDevice, true ); // Signaled initially
			m_sImageAvailable.CreateSemaphore( dDevice );
			m_sRenderFinished.CreateSemaphore( dDevice );
		}

		if LSN_UNLIKELY( m_ui32RsrcW == _ui32NativeW && m_ui32RsrcH == _ui32NativeH && m_piGamma.get() && m_fbGamma.Valid() ) {
			return true;
		}

		ReleaseBaseSizeDependents();

		VkFormat fmtRt = m_bUse16BitInitialTarget ? VK_FORMAT_R16G16B16A16_SFLOAT : VK_FORMAT_R32G32B32A32_SFLOAT;

		if LSN_UNLIKELY( !m_rpGammaPass.Valid() ) { CreateRenderPass( fmtRt, m_rpGammaPass ); }
		if LSN_UNLIKELY( !m_rpScalerPass.Valid() ) { CreateRenderPass( fmtRt, m_rpScalerPass ); }


		m_piGamma = std::make_unique<CVulkanImage>();
		VkImageCreateInfo iciInfo = { VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
		iciInfo.imageType = VK_IMAGE_TYPE_2D;
		iciInfo.extent = { _ui32NativeW, _ui32NativeH, 1 };
		iciInfo.mipLevels = 1;
		iciInfo.arrayLayers = 1;
		iciInfo.format = fmtRt;
		iciInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
		iciInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		iciInfo.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
		iciInfo.samples = VK_SAMPLE_COUNT_1_BIT;
		m_piGamma->CreateImage( dDevice, &iciInfo );

		VkMemoryRequirements mrReq;
		CVulkan::m_pfGetImageMemoryRequirements( dDevice, m_piGamma->Get(), &mrReq );

		VkMemoryAllocateInfo maiAlloc = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO };
		maiAlloc.allocationSize = mrReq.size;
		maiAlloc.memoryTypeIndex = CVulkan::FindMemoryType( _pvkDevice->GetPhysicalDevice(), mrReq.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT );

		m_pdmGammaMemory = std::make_unique<CVulkanDeviceMemory>();
		m_pdmGammaMemory->AllocateMemory( dDevice, &maiAlloc );
		if LSN_UNLIKELY( !m_pdmGammaMemory->Get() ) { return false; }
		CVulkan::m_pfBindImageMemory( dDevice, m_piGamma->Get(), m_pdmGammaMemory->Get(), 0 );

		VkImageViewCreateInfo ivciView = { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
		ivciView.image = m_piGamma->Get();
		ivciView.viewType = VK_IMAGE_VIEW_TYPE_2D;
		ivciView.format = fmtRt;
		ivciView.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
		m_ivGammaView.Create( dDevice, &ivciView );

		VkFramebufferCreateInfo fbciFrame = { VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO };
		fbciFrame.renderPass = m_rpGammaPass.rpRenderPass;
		fbciFrame.attachmentCount = 1;
		fbciFrame.pAttachments = &m_ivGammaView.ivImageView;
		fbciFrame.width = _ui32NativeW;
		fbciFrame.height = _ui32NativeH;
		fbciFrame.layers = 1;
		m_fbGamma.Create( dDevice, &fbciFrame );


		if LSN_UNLIKELY( !m_dslCommonLayout.Get() ) {
			VkDescriptorSetLayoutBinding dslbBinding = {};
			dslbBinding.binding = 0;
			dslbBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
			dslbBinding.descriptorCount = 1;
			dslbBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

			VkDescriptorSetLayoutCreateInfo dslciLayout = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO };
			dslciLayout.bindingCount = 1;
			dslciLayout.pBindings = &dslbBinding;
			m_dslCommonLayout.CreateDescriptorSetLayout( dDevice, &dslciLayout );
		}

		if LSN_UNLIKELY( !m_pdpDescriptorPool ) {
			VkDescriptorPoolSize dpsSize = { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 10 };
			VkDescriptorPoolCreateInfo dpciPool = { VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO };
			dpciPool.poolSizeCount = 1;
			dpciPool.pPoolSizes = &dpsSize;
			dpciPool.maxSets = 10;
			
			m_pdpDescriptorPool = std::make_unique<CVulkanDescriptorPool>();
			m_pdpDescriptorPool->CreateDescriptorPool( dDevice, &dpciPool );

			VkDescriptorSetLayout layouts[] = { m_dslCommonLayout.Get(), m_dslCommonLayout.Get(), m_dslCommonLayout.Get() };
			VkDescriptorSetAllocateInfo dsaiAlloc = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO };
			dsaiAlloc.descriptorPool = m_pdpDescriptorPool->Get();
			dsaiAlloc.descriptorSetCount = 3;
			dsaiAlloc.pSetLayouts = layouts;
			
			VkDescriptorSet allocated[3];
			CVulkan::m_pfAllocateDescriptorSets( dDevice, &dsaiAlloc, allocated );
			m_dsGammaSet.dsDescriptorSet = allocated[0];
			m_dsScalerSet.dsDescriptorSet = allocated[1];
			m_dsRendererSet.dsDescriptorSet = allocated[2];
		}

		if LSN_UNLIKELY( !CreateSamplers( dDevice ) ) { return false; }

		m_ui32RsrcW = _ui32NativeW;
		m_ui32RsrcH = _ui32NativeH;
		return true;
	}

	/**
	 * Releases base intermediate resources depending on the native source size.
	 */
	void CVulkanFilterBase::ReleaseBaseSizeDependents() {
		m_fbGamma.Reset();
		m_ivGammaView.Reset();
		if LSN_LIKELY( m_pdmGammaMemory.get() ) { m_pdmGammaMemory->Reset(); }
		if LSN_LIKELY( m_piGamma.get() ) { m_piGamma->Reset(); }

		m_fbResampled.Reset();
		m_ivResampledView.Reset();
		if LSN_LIKELY( m_pdmResampledMemory.get() ) { m_pdmResampledMemory->Reset(); }
		if LSN_LIKELY( m_piResampled.get() ) { m_piResampled->Reset(); }

		m_fbScaler.Reset();
		m_ui32RsrcW = m_ui32RsrcH = 0;
		m_ui32ScalerTargetW = m_ui32ScalerTargetH = 0;
		m_ui32ResampledTargetW = m_ui32ResampledTargetH = 0;
	}

	/**
	 * Releases resources tied directly to the backbuffer count and extent of the swapchain.
	 */
	void CVulkanFilterBase::ReleaseSwapchainResources() {
		m_vSwapFramebuffers.clear();
		m_vSwapViews.clear();
		m_vSwapImages.clear();
		m_vSwapCleared.clear();
		m_ui64SwapGeneration = 0;
	}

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
	bool CVulkanFilterBase::RenderBase( CVulkanDevice * _pvkDevice, CVulkanCommandBuffer * _pcbCommandBuffer, VkImageView _ivSrc, VkSampler _sSrcSampler, uint32_t _ui32NativeW, uint32_t _ui32NativeH, const lsw::LSW_RECT &_rOutput, uint32_t _ui32ImageIndex, bool _bFlipY ) {
		if LSN_LIKELY( RenderBasePasses( _pvkDevice, _pcbCommandBuffer, _ivSrc, _sSrcSampler, _ui32NativeW, _ui32NativeH, _rOutput, _ui32ImageIndex, _bFlipY ) ) { return true; }
		// The acquired image is presented either way, and presenting it in an undefined layout is invalid (some drivers crash).
		if ( _pcbCommandBuffer && _pcbCommandBuffer->Get() && _ui32ImageIndex < m_vSwapImages.size() ) {
			VkImageMemoryBarrier imbBarrier = { VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER };
			imbBarrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
			imbBarrier.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
			imbBarrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			imbBarrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			imbBarrier.image = m_vSwapImages[_ui32ImageIndex];
			imbBarrier.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
			CVulkan::m_pfCmdPipelineBarrier( _pcbCommandBuffer->Get(), VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr, 1, &imbBarrier );
		}
		return false;
	}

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
	bool CVulkanFilterBase::RenderBasePasses( CVulkanDevice * _pvkDevice, CVulkanCommandBuffer * _pcbCommandBuffer, VkImageView _ivSrc, VkSampler _sSrcSampler, uint32_t _ui32NativeW, uint32_t _ui32NativeH, const lsw::LSW_RECT &_rOutput, uint32_t _ui32ImageIndex, bool _bFlipY ) {
		if LSN_UNLIKELY( !_ivSrc || !_pvkDevice || !_pcbCommandBuffer ) { return false; }
		// The previous frame has retired (the callers wait for it), so its capture can be read.
		ReadCapture();
		if LSN_UNLIKELY( !EnsureBaseSizeAndResources( _pvkDevice, _ui32NativeW, _ui32NativeH ) ) { return false; }

		VkCommandBuffer cbCmd = _pcbCommandBuffer->Get();
		VkImageView ivCurrentSource = _ivSrc;
		VkSampler sCurrentSampler = _sSrcSampler ? _sSrcSampler : m_sPointSampler.sSampler;
		VkFormat fmtRt = m_bUse16BitInitialTarget ? VK_FORMAT_R16G16B16A16_SFLOAT : VK_FORMAT_R32G32B32A32_SFLOAT;
		std::vector<uint32_t> vDummy;

		CNesPalette::LSN_GAMMA effGamma = GetEffectiveGamma();
		if LSN_UNLIKELY( !m_tgGamma.EnsureResources( _pvkDevice ) || 
			 !m_tgGamma.EnsureShaders( _pvkDevice, m_rpGammaPass.rpRenderPass, GammaPass( effGamma ), fmtRt, vDummy, vDummy ) ) { return false; }

		if LSN_UNLIKELY( !m_trRenderer.EnsureResources( _pvkDevice ) || 
			 !m_trRenderer.EnsureShaders( _pvkDevice, m_rpBackBufferPass.rpRenderPass, _pvkDevice->GetSwapFormat(), vDummy, vDummy, BackBufferTransform( _pvkDevice ) ) ) { return false; }

		
		if LSN_UNLIKELY( NeedsGammaPass( effGamma ) ) {
			UpdateDescriptorSet( m_dsGammaSet.dsDescriptorSet, ivCurrentSource, sCurrentSampler );

			VkRenderPassBeginInfo rpbiInfo = { VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO };
			rpbiInfo.renderPass = m_rpGammaPass.rpRenderPass;
			rpbiInfo.framebuffer = m_fbGamma.fbFramebuffer;
			rpbiInfo.renderArea.extent = { _ui32NativeW, _ui32NativeH };
			
			CVulkan::m_pfCmdBeginRenderPass( cbCmd, &rpbiInfo, VK_SUBPASS_CONTENTS_INLINE );
			m_tgGamma.Render( _pvkDevice, _pcbCommandBuffer, m_dsGammaSet.dsDescriptorSet, _ui32NativeW, _ui32NativeH, effGamma );
			CVulkan::m_pfCmdEndRenderPass( cbCmd );

			VkMemoryBarrier mbBarrier = { VK_STRUCTURE_TYPE_MEMORY_BARRIER };
			mbBarrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
			mbBarrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
			CVulkan::m_pfCmdPipelineBarrier( cbCmd, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 1, &mbBarrier, 0, nullptr, 0, nullptr );

			ivCurrentSource = m_ivGammaView.ivImageView;
			sCurrentSampler = m_sPointSampler.sSampler;
		}

		if ( m_bEnablePhosphorDecay ) {
			if LSN_UNLIKELY( !m_pPhosphor.EnsureResources( _pvkDevice, _pcbCommandBuffer, _ui32NativeW, _ui32NativeH, fmtRt ) ||
				 !m_pPhosphor.EnsureShaders( _pvkDevice, fmtRt, vDummy, vDummy ) ) { return false; }

			if LSN_LIKELY( m_pPhosphor.RenderPhosphor( _pvkDevice, _pcbCommandBuffer, ivCurrentSource, sCurrentSampler, _ui32NativeW, _ui32NativeH, m_fPhosphorDecayRateRed, m_fPhosphorDecayRateGreen, m_fPhosphorDecayRateBlue, m_fInitPhosphorDecay ) ) {
				
				VkMemoryBarrier mbBarrier = { VK_STRUCTURE_TYPE_MEMORY_BARRIER };
				mbBarrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
				mbBarrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
				CVulkan::m_pfCmdPipelineBarrier( cbCmd, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 1, &mbBarrier, 0, nullptr, 0, nullptr );

				ivCurrentSource = m_pPhosphor.GetCurrentPhosphorView();
			}
		}

		uint32_t uiActualW = GetActualHorSharpness( _rOutput.Width() ) * _ui32NativeW;
		uint32_t uiActualH = GetActualVertSharpness( _rOutput.Height() ) * _ui32NativeH;

		if LSN_LIKELY( m_tpsScaler.EnsureResources( _pvkDevice, uiActualW, uiActualH, fmtRt ) ) {
			if LSN_UNLIKELY( !m_tpsScaler.EnsureShaders( _pvkDevice, m_rpScalerPass.rpRenderPass, fmtRt, vDummy, vDummy ) ) { return false; }

			if LSN_UNLIKELY( !m_fbScaler.Valid() || m_ui32ScalerTargetW != uiActualW || m_ui32ScalerTargetH != uiActualH ) {
				m_fbScaler.Reset();
				VkFramebufferCreateInfo fbciFrame = { VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO };
				fbciFrame.renderPass = m_rpScalerPass.rpRenderPass;
				fbciFrame.attachmentCount = 1;
				VkImageView ivScalerTarget = m_tpsScaler.GetTargetView(); 
				fbciFrame.pAttachments = &ivScalerTarget;
				fbciFrame.width = uiActualW;
				fbciFrame.height = uiActualH;
				fbciFrame.layers = 1;
				m_fbScaler.Create( _pvkDevice->GetDevice(), &fbciFrame );

				m_ui32ScalerTargetW = uiActualW;
				m_ui32ScalerTargetH = uiActualH;
			}

			UpdateDescriptorSet( m_dsScalerSet.dsDescriptorSet, ivCurrentSource, sCurrentSampler );

			VkRenderPassBeginInfo rpbiInfo = { VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO };
			rpbiInfo.renderPass = m_rpScalerPass.rpRenderPass;
			rpbiInfo.framebuffer = m_fbScaler.fbFramebuffer;
			rpbiInfo.renderArea.extent = { uiActualW, uiActualH };
			
			CVulkan::m_pfCmdBeginRenderPass( cbCmd, &rpbiInfo, VK_SUBPASS_CONTENTS_INLINE );
			m_tpsScaler.Render( _pvkDevice, _pcbCommandBuffer, m_dsScalerSet.dsDescriptorSet, _ui32NativeW, _ui32NativeH, _rOutput, _bFlipY );
			CVulkan::m_pfCmdEndRenderPass( cbCmd );

			VkMemoryBarrier mbBarrier = { VK_STRUCTURE_TYPE_MEMORY_BARRIER };
			mbBarrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
			mbBarrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
			CVulkan::m_pfCmdPipelineBarrier( cbCmd, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 1, &mbBarrier, 0, nullptr, 0, nullptr );

			ivCurrentSource = m_tpsScaler.GetTargetView();
		}

		uint32_t ui32DstW = static_cast<uint32_t>(_rOutput.Width());
		uint32_t ui32DstH = static_cast<uint32_t>(_rOutput.Height());
		auto ffFilterFunc = GetPreferredConvolutionFilter( ui32DstW, ui32DstH );

		if ( m_bUseHighQualityResampler && ffFilterFunc != CResamplerBase::LSN_FF_TOTAL ) {
			m_rsResampler.SetFilter( ffFilterFunc );
			
			if LSN_UNLIKELY( !m_piResampled.get() || m_ui32ResampledTargetW != ui32DstW || m_ui32ResampledTargetH != ui32DstH ) {
				m_fbResampled.Reset();
				m_ivResampledView.Reset();
				if LSN_LIKELY( m_pdmResampledMemory.get() ) { m_pdmResampledMemory->Reset(); }
				if LSN_LIKELY( m_piResampled.get() ) { m_piResampled->Reset(); }

				m_piResampled = std::make_unique<CVulkanImage>();
				VkImageCreateInfo iciInfo = { VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
				iciInfo.imageType = VK_IMAGE_TYPE_2D;
				iciInfo.extent = { ui32DstW, ui32DstH, 1 };
				iciInfo.mipLevels = 1;
				iciInfo.arrayLayers = 1;
				iciInfo.format = fmtRt;
				iciInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
				iciInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
				iciInfo.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
				iciInfo.samples = VK_SAMPLE_COUNT_1_BIT;
				m_piResampled->CreateImage( _pvkDevice->GetDevice(), &iciInfo );

				VkMemoryRequirements mrReq;
				CVulkan::m_pfGetImageMemoryRequirements( _pvkDevice->GetDevice(), m_piResampled->Get(), &mrReq );

				VkMemoryAllocateInfo maiAlloc = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO };
				maiAlloc.allocationSize = mrReq.size;
				maiAlloc.memoryTypeIndex = CVulkan::FindMemoryType( _pvkDevice->GetPhysicalDevice(), mrReq.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT );

				m_pdmResampledMemory = std::make_unique<CVulkanDeviceMemory>();
				m_pdmResampledMemory->AllocateMemory( _pvkDevice->GetDevice(), &maiAlloc );
				CVulkan::m_pfBindImageMemory( _pvkDevice->GetDevice(), m_piResampled->Get(), m_pdmResampledMemory->Get(), 0 );

				VkImageViewCreateInfo ivciView = { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
				ivciView.image = m_piResampled->Get();
				ivciView.viewType = VK_IMAGE_VIEW_TYPE_2D;
				ivciView.format = fmtRt;
				ivciView.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
				m_ivResampledView.Create( _pvkDevice->GetDevice(), &ivciView );

				VkFramebufferCreateInfo fbciFrame = { VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO };
				fbciFrame.renderPass = m_rpScalerPass.rpRenderPass;		// Shares identical layout signatures.
				fbciFrame.attachmentCount = 1;
				fbciFrame.pAttachments = &m_ivResampledView.ivImageView;
				fbciFrame.width = ui32DstW;
				fbciFrame.height = ui32DstH;
				fbciFrame.layers = 1;
				m_fbResampled.Create( _pvkDevice->GetDevice(), &fbciFrame );

				m_ui32ResampledTargetW = ui32DstW;
				m_ui32ResampledTargetH = ui32DstH;
			}

			if LSN_UNLIKELY( !m_rsResampler.EnsureResources( _pvkDevice, _pcbCommandBuffer, uiActualW, uiActualH, ui32DstW, ui32DstH, fmtRt, fmtRt ) ||
				 !m_rsResampler.EnsureShaders( _pvkDevice, vDummy, vDummy ) ) { return false; }

			if LSN_LIKELY( m_rsResampler.Render( _pvkDevice, _pcbCommandBuffer, ivCurrentSource, m_sPointSampler.sSampler, m_fbResampled.fbFramebuffer, _rOutput, false ) ) {
				
				VkMemoryBarrier mbBarrier = { VK_STRUCTURE_TYPE_MEMORY_BARRIER };
				mbBarrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
				mbBarrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
				CVulkan::m_pfCmdPipelineBarrier( cbCmd, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 1, &mbBarrier, 0, nullptr, 0, nullptr );

				ivCurrentSource = m_ivResampledView.ivImageView;
			}
		}

		// Linear filtering of 32-bit floating-point images is optional.
		const bool bLinear = fmtRt == VK_FORMAT_R16G16B16A16_SFLOAT || _pvkDevice->SupportsLinearFilter( fmtRt );
		UpdateDescriptorSet( m_dsRendererSet.dsDescriptorSet, ivCurrentSource, bLinear ? m_sLinearSampler.sSampler : m_sPointSampler.sSampler );

		VkClearValue cvClear = {};
		cvClear.color.float32[3] = 1.0f;

		uint32_t ui32WndW = static_cast<uint32_t>(s_vgsState.rScreenRect.Width());
		uint32_t ui32WndH = static_cast<uint32_t>(s_vgsState.rScreenRect.Height());

		if LSN_UNLIKELY( _ui32ImageIndex >= m_vSwapFramebuffers.size() || _ui32ImageIndex >= m_vSwapCleared.size() ) { return false; }
		if LSN_UNLIKELY( _rOutput.left != m_rLastOutput.left || _rOutput.top != m_rLastOutput.top || _rOutput.right != m_rLastOutput.right || _rOutput.bottom != m_rLastOutput.bottom ) {
			std::fill( m_vSwapCleared.begin(), m_vSwapCleared.end(), uint8_t( 0 ) );
			m_rLastOutput = _rOutput;
		}
		const bool bClear = !m_vSwapCleared[_ui32ImageIndex];

		VkRenderPassBeginInfo rpbiBackBuffer = { VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO };
		rpbiBackBuffer.renderPass = bClear ? m_rpBackBufferClearPass.rpRenderPass : m_rpBackBufferPass.rpRenderPass;
		rpbiBackBuffer.framebuffer = m_vSwapFramebuffers[_ui32ImageIndex].fbFramebuffer;
		rpbiBackBuffer.renderArea.offset = { 0, 0 };
		
		// The render area must stay within the framebuffer (the swap-chain size), which can lag behind the window size.
		const VkExtent2D eSwapExtent = _pvkDevice->GetSwapExtent();
		rpbiBackBuffer.renderArea.extent = bClear ? eSwapExtent : VkExtent2D{ std::min( ui32WndW, eSwapExtent.width ), std::min( ui32WndH, eSwapExtent.height ) };
		if ( bClear ) {
			rpbiBackBuffer.clearValueCount = 1;
			rpbiBackBuffer.pClearValues = &cvClear;
		}
		
		CVulkan::m_pfCmdBeginRenderPass( cbCmd, &rpbiBackBuffer, VK_SUBPASS_CONTENTS_INLINE );
		m_trRenderer.Render( _pvkDevice, _pcbCommandBuffer, m_dsRendererSet.dsDescriptorSet, _rOutput );
		CVulkan::m_pfCmdEndRenderPass( cbCmd );
		m_vSwapCleared[_ui32ImageIndex] = 1;

		if ( m_pcbCapture && _pvkDevice->SwapChainCanCopy() && _ui32ImageIndex < m_vSwapImages.size() ) {
			// Capture the part of the swap chain showing the console screen.  The render pass left it in VK_IMAGE_LAYOUT_PRESENT_SRC_KHR.
			RecordImageCapture( cbCmd, m_vSwapImages[_ui32ImageIndex], _pvkDevice->GetSwapFormat(), VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
				_pvkDevice->GetSwapExtent().width, _pvkDevice->GetSwapExtent().height, _rOutput );
		}

		return true;
	}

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
	bool CVulkanFilterBase::CreateRenderPass( VkFormat _fFormat, CVulkan::LSN_RENDER_PASS &_rpPass, bool _bIsBackBuffer, bool _bClear ) {
		VkAttachmentDescription adAttachment = {};
		adAttachment.format = _fFormat;
		adAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
		adAttachment.loadOp = _bIsBackBuffer ? (_bClear ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD) : VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		adAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		adAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		adAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		adAttachment.initialLayout = (_bIsBackBuffer && !_bClear) ? VK_IMAGE_LAYOUT_PRESENT_SRC_KHR : VK_IMAGE_LAYOUT_UNDEFINED;
		adAttachment.finalLayout = _bIsBackBuffer ? VK_IMAGE_LAYOUT_PRESENT_SRC_KHR : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

		VkAttachmentReference arColorRef = { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };

		VkSubpassDescription sdSubpass = {};
		sdSubpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
		sdSubpass.colorAttachmentCount = 1;
		sdSubpass.pColorAttachments = &arColorRef;

		VkRenderPassCreateInfo rpciInfo = { VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO };
		rpciInfo.attachmentCount = 1;
		rpciInfo.pAttachments = &adAttachment;
		rpciInfo.subpassCount = 1;
		rpciInfo.pSubpasses = &sdSubpass;

		return _rpPass.Create( m_pvkDevice->GetDevice(), &rpciInfo );
	}

	/**
	 * Binds an image view and a sampler dynamically to the specified descriptor set.
	 *
	 * \param _dsSet The target descriptor set to modify.
	 * \param _ivView The image view to bind to binding 0.
	 * \param _sSampler The sampler to bind to binding 0.
	 */
	void CVulkanFilterBase::UpdateDescriptorSet( VkDescriptorSet _dsSet, VkImageView _ivView, VkSampler _sSampler ) {
		VkDescriptorImageInfo diiInfo = { _sSampler, _ivView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
		VkWriteDescriptorSet wdsWrite = { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET };
		wdsWrite.dstSet = _dsSet;
		wdsWrite.dstBinding = 0;
		wdsWrite.dstArrayElement = 0;
		wdsWrite.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
		wdsWrite.descriptorCount = 1;
		wdsWrite.pImageInfo = &diiInfo;
		CVulkan::m_pfUpdateDescriptorSets( m_pvkDevice->GetDevice(), 1, &wdsWrite, 0, nullptr );
	}

	/**
	 * Creates the point sampler, m_sPointSampler.
	 * 
	 * \param _dDevice The Vulkan device.
	 * \return Returns true if creating the point sampler m_sPointSampler succeeded.
	 **/
	bool CVulkanFilterBase::CreateSamplers( VkDevice _dDevice ) {
		if ( !m_sPointSampler.Valid() ) {
			VkSamplerCreateInfo sciSampler = { VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO };
			sciSampler.magFilter = VK_FILTER_NEAREST;
			sciSampler.minFilter = VK_FILTER_NEAREST;
			sciSampler.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
			sciSampler.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			sciSampler.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			sciSampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			sciSampler.maxAnisotropy = 1.0f;
			if ( !m_sPointSampler.Create( _dDevice, &sciSampler ) ) { return false; }

			sciSampler.magFilter = VK_FILTER_LINEAR;
			sciSampler.minFilter = VK_FILTER_LINEAR;
			if ( !m_sLinearSampler.Create( _dDevice, &sciSampler ) ) {
				m_sPointSampler.Reset();
				return false;
			}
		}
		return true;
	}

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
	bool CVulkanFilterBase::RecordImageCapture( VkCommandBuffer _cbCmd, VkImage _iImage, VkFormat _fFormat, VkImageLayout _ilLayout, uint32_t _ui32ImageW, uint32_t _ui32ImageH, const lsw::LSW_RECT &_rArea ) {
		m_bCapturePending = false;
		if LSN_UNLIKELY( !_cbCmd || !_iImage ) { return false; }
		LSN_CAPTURE_FORMAT cfFormat = CaptureFormat( _fFormat );
		if LSN_UNLIKELY( cfFormat == LSN_CF_UNKNOWN ) { return false; }

		// Clip the area to the image.
		int32_t i32Left = std::clamp<int32_t>( int32_t( _rArea.left ), 0, int32_t( _ui32ImageW ) );
		int32_t i32Top = std::clamp<int32_t>( int32_t( _rArea.top ), 0, int32_t( _ui32ImageH ) );
		int32_t i32Right = std::clamp<int32_t>( int32_t( _rArea.right ), i32Left, int32_t( _ui32ImageW ) );
		int32_t i32Bottom = std::clamp<int32_t>( int32_t( _rArea.bottom ), i32Top, int32_t( _ui32ImageH ) );
		uint32_t ui32W = uint32_t( i32Right - i32Left );
		uint32_t ui32H = uint32_t( i32Bottom - i32Top );
		if LSN_UNLIKELY( !ui32W || !ui32H ) { return false; }

		if LSN_UNLIKELY( !EnsureCaptureBuffer( VkDeviceSize( ui32W ) * ui32H * LSN_CAPTURE_BUFFER::BytesPerPixel( cfFormat ) ) ) { return false; }

		VkImageMemoryBarrier imbBarrier = { VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER };
		imbBarrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
		imbBarrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
		imbBarrier.oldLayout = _ilLayout;
		imbBarrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
		imbBarrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		imbBarrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		imbBarrier.image = _iImage;
		imbBarrier.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
		CVulkan::m_pfCmdPipelineBarrier( _cbCmd, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &imbBarrier );

		VkBufferImageCopy bicCopy = {};
		bicCopy.bufferOffset = 0;
		bicCopy.bufferRowLength = 0;		// Tightly packed.
		bicCopy.bufferImageHeight = 0;
		bicCopy.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
		bicCopy.imageOffset = { i32Left, i32Top, 0 };
		bicCopy.imageExtent = { ui32W, ui32H, 1 };
		CVulkan::m_pfCmdCopyImageToBuffer( _cbCmd, _iImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, m_bCaptureBuffer.Get(), 1, &bicCopy );

		// Return the image to its layout.  The semaphore signaled at the end of the submission orders presentation after this.
		imbBarrier.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
		imbBarrier.dstAccessMask = 0;
		imbBarrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
		imbBarrier.newLayout = _ilLayout;

		// Make the copied data visible to the host once the fence signals.
		VkBufferMemoryBarrier bmbBarrier = { VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER };
		bmbBarrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
		bmbBarrier.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
		bmbBarrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		bmbBarrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		bmbBarrier.buffer = m_bCaptureBuffer.Get();
		bmbBarrier.offset = 0;
		bmbBarrier.size = VK_WHOLE_SIZE;
		CVulkan::m_pfCmdPipelineBarrier( _cbCmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT | VK_PIPELINE_STAGE_HOST_BIT, 0, 0, nullptr, 1, &bmbBarrier, 1, &imbBarrier );

		m_ui32CaptureW = ui32W;
		m_ui32CaptureH = ui32H;
		m_cfCaptureFormat = cfFormat;
		m_ui64CapturePpuFrame = m_ui64CaptureFrame;
		m_bCapturePending = true;
		return true;
	}

	/**
	 * Reads the pending capture (if any) into the capture target now, waiting for the GPU to finish the frame that recorded it.  Captures
	 *	are normally read when the next frame is rendered; this gets the last one when capturing stops.
	 */
	void CVulkanFilterBase::FlushCapture() {
		if ( m_bCapturePending && m_pvkDevice && m_pvkDevice->GetDevice() ) {
			// The copy is part of the last frame's work; wait for that frame to finish.
			VkFence fFence = m_fRenderFence.Get();
			if ( fFence != VK_NULL_HANDLE ) {
				CVulkan::m_pfWaitForFences( m_pvkDevice->GetDevice(), 1, &fFence, VK_TRUE, UINT64_MAX );
			}
			ReadCapture();
		}
	}

	/**
	 * Copies the pending capture (if any) into the capture target (m_pcbCapture).  Must only be called once the frame that recorded the
	 *	copy has retired.  If capturing has stopped, the capture resources are released.
	 */
	void CVulkanFilterBase::ReadCapture() {
		if ( m_bCapturePending && m_pcbCapture && m_pvCaptureMapped && m_pvkDevice ) {
			uint32_t ui32Pitch = m_ui32CaptureW * LSN_CAPTURE_BUFFER::BytesPerPixel( m_cfCaptureFormat );
			if ( !m_bCaptureCoherent ) {
				VkMappedMemoryRange mmrRange = { VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE };
				mmrRange.memory = m_dmCaptureMemory.Get();
				mmrRange.offset = 0;
				mmrRange.size = VK_WHOLE_SIZE;
				CVulkan::m_pfInvalidateMappedMemoryRanges( m_pvkDevice->GetDevice(), 1, &mmrRange );
			}
			m_pcbCapture->Copy( static_cast<const uint8_t *>(m_pvCaptureMapped), m_ui32CaptureW, m_ui32CaptureH, ui32Pitch, m_cfCaptureFormat, false, m_ui64CapturePpuFrame );
		}
		m_bCapturePending = false;
		if ( !m_pcbCapture && m_bCaptureBuffer.Get() ) {
			ReleaseCaptureResources();
		}
	}

	/**
	 * Ensures the capture buffer can hold at least the given number of bytes.
	 *
	 * \param _dsSize The number of bytes the capture buffer must hold.
	 * \return Returns true if the capture buffer is large enough.
	 */
	bool CVulkanFilterBase::EnsureCaptureBuffer( VkDeviceSize _dsSize ) {
		if LSN_LIKELY( m_bCaptureBuffer.Get() && m_pvCaptureMapped && m_dsCaptureSize >= _dsSize ) { return true; }
		if LSN_UNLIKELY( !m_pvkDevice || !m_pvkDevice->GetDevice() ) { return false; }
		ReleaseCaptureResources();
		VkDevice dDevice = m_pvkDevice->GetDevice();

		VkBufferCreateInfo bciInfo = { VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO };
		bciInfo.size = _dsSize;
		bciInfo.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
		bciInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
		if ( !m_bCaptureBuffer.CreateBuffer( dDevice, &bciInfo ) ) { return false; }

		VkMemoryRequirements mrReq;
		CVulkan::m_pfGetBufferMemoryRequirements( dDevice, m_bCaptureBuffer.Get(), &mrReq );

		// Prefer cached memory (fast CPU reads); fall back to coherent memory.
		VkPhysicalDeviceMemoryProperties pdmpProps;
		CVulkan::m_pfGetPhysicalDeviceMemoryProperties( m_pvkDevice->GetPhysicalDevice(), &pdmpProps );
		const VkMemoryPropertyFlags mpfWanted[] = {
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
		};
		uint32_t ui32Type = UINT32_MAX;
		for ( size_t J = 0; J < std::size( mpfWanted ) && ui32Type == UINT32_MAX; ++J ) {
			for ( uint32_t I = 0; I < pdmpProps.memoryTypeCount; ++I ) {
				if ( (mrReq.memoryTypeBits & (1U << I)) && (pdmpProps.memoryTypes[I].propertyFlags & mpfWanted[J]) == mpfWanted[J] ) {
					ui32Type = I;
					break;
				}
			}
		}
		if ( ui32Type == UINT32_MAX ) { ReleaseCaptureResources(); return false; }

		VkMemoryAllocateInfo maiAlloc = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO };
		maiAlloc.allocationSize = mrReq.size;
		maiAlloc.memoryTypeIndex = ui32Type;
		if ( !m_dmCaptureMemory.AllocateMemory( dDevice, &maiAlloc ) ) { ReleaseCaptureResources(); return false; }
		if ( CVulkan::m_pfBindBufferMemory( dDevice, m_bCaptureBuffer.Get(), m_dmCaptureMemory.Get(), 0 ) != VK_SUCCESS ||
			CVulkan::m_pfMapMemory( dDevice, m_dmCaptureMemory.Get(), 0, VK_WHOLE_SIZE, 0, &m_pvCaptureMapped ) != VK_SUCCESS ) {
			m_pvCaptureMapped = nullptr;
			ReleaseCaptureResources();
			return false;
		}
		m_bCaptureCoherent = (pdmpProps.memoryTypes[ui32Type].propertyFlags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) != 0;
		m_dsCaptureSize = _dsSize;
		return true;
	}

	/**
	 * Releases the capture buffer and its memory.  The GPU must not be using them.
	 */
	void CVulkanFilterBase::ReleaseCaptureResources() {
		if ( m_pvCaptureMapped && m_pvkDevice && m_pvkDevice->GetDevice() ) {
			CVulkan::m_pfUnmapMemory( m_pvkDevice->GetDevice(), m_dmCaptureMemory.Get() );
		}
		m_pvCaptureMapped = nullptr;
		m_bCaptureBuffer.Reset();
		m_dmCaptureMemory.Reset();
		m_dsCaptureSize = 0;
		m_bCapturePending = false;
	}

	/**
	 * Gets the capture format matching a Vulkan format.
	 *
	 * \param _fFormat The Vulkan format to convert.
	 * \return Returns the matching capture format or LSN_CF_UNKNOWN if the format is not supported for capturing.
	 */
	LSN_CAPTURE_FORMAT CVulkanFilterBase::CaptureFormat( VkFormat _fFormat ) {
		switch ( _fFormat ) {
			case VK_FORMAT_R8G8B8A8_UNORM : { return LSN_CF_RGBA8; }
			case VK_FORMAT_R8G8B8A8_SRGB : { return LSN_CF_RGBA8_SRGB; }
			case VK_FORMAT_B8G8R8A8_UNORM : { return LSN_CF_BGRA8; }
			case VK_FORMAT_B8G8R8A8_SRGB : { return LSN_CF_BGRA8_SRGB; }
			case VK_FORMAT_R8G8B8_UNORM : { return LSN_CF_RGB8; }
			case VK_FORMAT_B8G8R8_UNORM : { return LSN_CF_BGR8; }
			case VK_FORMAT_A2B10G10R10_UNORM_PACK32 : { return LSN_CF_R10G10B10A2; }
			case VK_FORMAT_R5G6B5_UNORM_PACK16 : { return LSN_CF_B5G6R5; }
			case VK_FORMAT_R16G16B16A16_UNORM : { return LSN_CF_RGBA16; }
			case VK_FORMAT_R16G16B16A16_SFLOAT : { return LSN_CF_RGBA16F; }
			case VK_FORMAT_R32G32B32A32_SFLOAT : { return LSN_CF_RGBA32F; }
			default : { return LSN_CF_UNKNOWN; }
		}
	}

	// == LSN_VULKAN_GLOBAL_STATE ==
	/**
	 * Initializes the shared Vulkan device and swapchain.
	 *
	 * \return Returns true on success.
	 */
	bool CVulkanFilterBase::LSN_VULKAN_GLOBAL_STATE::CreateVulkan() {
		if ( vkDevice.GetDevice() ) {
			++i32RefCnt;
			return true;
		}
		bValidState = false;
#ifdef LSN_WINDOWS
		if ( !pwParent || !CVulkan::Supported() ) { return false; }
		if ( !CVulkanFilterBase::RegisterVulkanTargetClass() ) { return false; }
#else
		if ( !pvTarget || !CVulkan::Supported() ) { return false; }
#endif
		if ( !CreateTargetChild() ) { return false; }
		LayoutTargetChild();

		std::string sAdapter;
#ifdef LSN_WINDOWS
		if ( vkDevice.Create( hWndTarget, sAdapter ) ) {
#else
		if ( vkDevice.Create( reinterpret_cast<HWND>(pvTarget), sAdapter ) ) {
#endif
			++i32RefCnt;
			bValidState = true;
			return true;
		}
		
		return false;
	}

	/**
	 * Creates the child window/view target for rendering.
	 *
	 * \return Returns true on success.
	 */
	bool CVulkanFilterBase::LSN_VULKAN_GLOBAL_STATE::CreateTargetChild() {
#ifdef LSN_WINDOWS
		if ( hWndTarget && ::IsWindow( hWndTarget ) ) { return true; }
		if ( !pwParent ) { return false; }
		constexpr DWORD dwStyle   = WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN;
		constexpr DWORD dwExStyle = WS_EX_NOPARENTNOTIFY;
		rScreenRect = pwParent->VirtualClientRect( nullptr );
		hWndTarget = ::CreateWindowExW(
			dwExStyle, CVulkanFilterBase::LSN_VULKAN_TARGET_CLASS, L"", dwStyle,
			rScreenRect.left, rScreenRect.top, rScreenRect.Width(), rScreenRect.Height(),
			pwParent->Wnd(), NULL, ::GetModuleHandleW( NULL ), NULL );

		::SetClassLongPtrW( hWndTarget, GCLP_HBRBACKGROUND, reinterpret_cast<LONG_PTR>(nullptr) );
		return hWndTarget != nullptr;
#else
		return pvTarget != nullptr;
#endif
	}

	/**
	 * Destroys the shared Vulkan device if the reference count reaches zero.
	 */
	void CVulkanFilterBase::LSN_VULKAN_GLOBAL_STATE::DestroyVulkan() {
		if ( i32RefCnt ) {
			if ( --i32RefCnt == 0 ) {
				bValidState = false;
				vkDevice.Reset();
				
#ifdef LSN_WINDOWS
				if ( hWndTarget ) {
					::DestroyWindow( hWndTarget );
					hWndTarget = NULL;
				}
#else
#endif
			}
		}
	}

	/**
	 * Updates the bounds of the child target window/view to match the parent.
	 *
	 * \return Returns true on success.
	 */
	bool CVulkanFilterBase::LSN_VULKAN_GLOBAL_STATE::LayoutTargetChild() {
#ifdef LSN_WINDOWS
		if ( !hWndTarget || !::IsWindow( hWndTarget ) ) { return false; }
		
		rScreenRect = pwParent->VirtualClientRect( nullptr );
		const int iW = int( std::max<LONG>( 1, rScreenRect.Width() ) );
		const int iH = int( std::max<LONG>( 1, rScreenRect.Height() ) );
		
		::SetWindowPos( hWndTarget, nullptr, rScreenRect.left, rScreenRect.top, iW, iH,
			SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS );
		return true;
#else
		return pvTarget != nullptr;
#endif
	}

}	// namespace lsn

#endif	// #ifdef LSN_VULKAN1
