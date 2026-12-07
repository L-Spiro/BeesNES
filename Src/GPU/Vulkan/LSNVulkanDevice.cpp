/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The Vulkan 1 GPU object.
 */


#ifdef LSN_VULKAN1

#include "LSNVulkanDevice.h"

#include <algorithm>
#include <cstring>
#include <new>
#include <string>

#ifdef LSN_APPLE
#include <CoreGraphics/CoreGraphics.h>
#include <dispatch/dispatch.h>
#include <objc/message.h>
#include <objc/runtime.h>
#endif

namespace lsn {

	// == Members.
	/** The next swap-chain generation (shared so that a new device never repeats one). */
	uint64_t CVulkanDevice::s_ui64NextGeneration = 1;

	CVulkanDevice::CVulkanDevice() {}
	CVulkanDevice::~CVulkanDevice() {
		Reset();
	}

	// == Functions.
	/**
	 * Creates a Vulkan 1 device.
	 *
	 * \param _hWnd The window to which to attach.
	 * \param _sAdapter The adapter to use.
	 * \return Returns true if the device was created.
	 **/
	bool CVulkanDevice::Create( HWND _hWnd, const std::string &_sAdapter ) {
		Reset();

		lsw::LSW_HMODULE hLib;
		if ( !CVulkan::LoadVulkan( hLib ) ) { return false; }

#ifdef LSN_WINDOWS
		const std::vector<const char*> vInstanceExtensions = {
			VK_KHR_SURFACE_EXTENSION_NAME,
			VK_KHR_WIN32_SURFACE_EXTENSION_NAME
			//VK_KHR_SWAPCHAIN_EXTENSION_NAME,
		};
#elif defined( LSN_APPLE )
		const std::vector<const char*> vInstanceExtensions = {
			VK_KHR_SURFACE_EXTENSION_NAME,
			VK_EXT_METAL_SURFACE_EXTENSION_NAME
		};
#else
		const std::vector<const char*> vInstanceExtensions = {
			VK_KHR_SURFACE_EXTENSION_NAME,
			VK_KHR_XLIB_SURFACE_EXTENSION_NAME
		};
#endif
		if ( !CVulkan::CheckInstanceExtensionSupport( vInstanceExtensions ) ) {
			return false;
		}

		// Initialize Vulkan.
		VkApplicationInfo aiAppInfo = CVulkan::CreateApplicationInfo();

		VkInstanceCreateInfo iciCreateInfo = {
			.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
			.pApplicationInfo = &aiAppInfo,
			.enabledExtensionCount = static_cast<uint32_t>(vInstanceExtensions.size()),
			.ppEnabledExtensionNames = vInstanceExtensions.data()
		};
		std::vector<const char *> vAllInstanceExtensions = vInstanceExtensions;
		CVulkan::AddPortabilityInstanceExtensions( iciCreateInfo, vAllInstanceExtensions );

		CVulkan::LSN_INSTANCE iInstance( &iciCreateInfo );
		if ( !iInstance.Valid() ) { return false; }

		VkPhysicalDevice pdPhysicalDevice = VK_NULL_HANDLE;
		try {
			const std::vector<const char *> vDeviceExtensions = {
				VK_KHR_SWAPCHAIN_EXTENSION_NAME
			};

			// Create surface.
#ifdef LSN_WINDOWS
			VkWin32SurfaceCreateInfoKHR sciSurfaceCreateInfo = { VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR };
			sciSurfaceCreateInfo.hwnd = _hWnd;
			sciSurfaceCreateInfo.hinstance = ::GetModuleHandleW( NULL );
			CVulkan::LSN_SURFACE sSurface( iInstance.iInstance, &sciSurfaceCreateInfo );
#elif defined( LSN_APPLE )
			VkMetalSurfaceCreateInfoEXT sciSurfaceCreateInfo = { VK_STRUCTURE_TYPE_METAL_SURFACE_CREATE_INFO_EXT };
			sciSurfaceCreateInfo.pLayer = _hWnd; // Opaque pointer evaluated as CAMetalLayer
			CVulkan::LSN_SURFACE sSurface( iInstance.iInstance, &sciSurfaceCreateInfo );
#else
			const lsw::LSW_XLIB_TARGET * pxtTarget = static_cast<const lsw::LSW_XLIB_TARGET *>(_hWnd);
			if ( !pxtTarget || !pxtTarget->pdDisplay || !pxtTarget->wWindow ) { return false; }
			VkXlibSurfaceCreateInfoKHR sciSurfaceCreateInfo = { VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR };
			sciSurfaceCreateInfo.dpy = pxtTarget->pdDisplay;
			sciSurfaceCreateInfo.window = pxtTarget->wWindow;
			CVulkan::LSN_SURFACE sSurface( iInstance.iInstance, &sciSurfaceCreateInfo );
#endif
			if ( !sSurface.Valid() ) { return false; }

			// Enumerate physical devices.
			uint32_t ui32DeviceCount = 0;
			CVulkan::m_pfEnumeratePhysicalDevices( iInstance.iInstance, &ui32DeviceCount, nullptr );
			if ( !ui32DeviceCount ) { return false; }

			std::vector<VkPhysicalDevice> dDevices( ui32DeviceCount );
			CVulkan::m_pfEnumeratePhysicalDevices( iInstance.iInstance, &ui32DeviceCount, dDevices.data() );

			// Pick the device:  the named adapter if there is one, otherwise the best kind (discrete, then integrated, then virtual, then
			//	anything else, then CPU/software devices).  The first listed device used to be taken, which can be a software or translation-
			//	layer device (llvmpipe, the Vulkan-on-Direct3D 12 compatibility pack) that is far too slow or cannot present.  Each candidate
			//	must support the swap-chain extension and have a queue family that can both draw and present to this surface (family 0 was
			//	assumed before), and must offer an 8-bit sRGB surface format.
			auto aKindScore = []( VkPhysicalDeviceType _pdtType ) -> int32_t {
				switch ( _pdtType ) {
					case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU : { return 4; }
					case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU : { return 3; }
					case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU : { return 2; }
					case VK_PHYSICAL_DEVICE_TYPE_CPU : { return 0; }
					default : { return 1; }
				}
			};
			// Layered implementations (the Vulkan-on-Direct3D 12 compatibility pack, "Microsoft Direct3D12 (...)") report the type of
			//	the GPU under them, so they tie with the native driver for that GPU; they are slower and less stable, so they lose ties.
			auto aIsLayered = []( const char * _pcName ) {
				return std::strstr( _pcName, "Direct3D12" ) != nullptr || std::strstr( _pcName, "Microsoft Basic Render" ) != nullptr;
			};
			int32_t i32BestScore = -1;
			uint32_t ui32BestFamily = 0;
			for ( const auto & dThisDevice : dDevices ) {
				VkPhysicalDeviceProperties deviceProperties;
				CVulkan::m_pfGetPhysicalDeviceProperties( dThisDevice, &deviceProperties );

				const bool bNamed = !_sAdapter.empty() && _sAdapter == std::string( deviceProperties.deviceName );
				if ( !_sAdapter.empty() && !bNamed ) { continue; }
				if ( !CVulkan::CheckDeviceExtensionSupport( dThisDevice, vDeviceExtensions ) ) { continue; }
				if ( CVulkan::GetBackSurfaceFormat( dThisDevice, sSurface.sSurface ) == VK_FORMAT_UNDEFINED ) { continue; }

				// A queue family that can draw and present.
				uint32_t ui32Families = 0;
				CVulkan::m_pfGetPhysicalDeviceQueueFamilyProperties( dThisDevice, &ui32Families, nullptr );
				std::vector<VkQueueFamilyProperties> vFamilies( ui32Families );
				if ( ui32Families ) { CVulkan::m_pfGetPhysicalDeviceQueueFamilyProperties( dThisDevice, &ui32Families, vFamilies.data() ); }
				uint32_t ui32Family = UINT32_MAX;
				for ( uint32_t I = 0; I < ui32Families; ++I ) {
					if ( !vFamilies[I].queueCount || !(vFamilies[I].queueFlags & VK_QUEUE_GRAPHICS_BIT) ) { continue; }
					VkBool32 bPresent = VK_FALSE;
					if ( CVulkan::m_pfGetPhysicalDeviceSurfaceSupportKHR( dThisDevice, I, sSurface.sSurface, &bPresent ) == VK_SUCCESS && bPresent ) {
						ui32Family = I;
						break;
					}
				}
				if ( ui32Family == UINT32_MAX ) { continue; }

				const int32_t i32Score = aKindScore( deviceProperties.deviceType ) * 2 + (aIsLayered( deviceProperties.deviceName ) ? 0 : 1);
				if ( i32Score > i32BestScore ) {
					i32BestScore = i32Score;
					pdPhysicalDevice = dThisDevice;
					ui32BestFamily = ui32Family;
				}
				if ( bNamed ) { break; }
			}

			if ( pdPhysicalDevice == VK_NULL_HANDLE ) { return false; }
			
			// Create logical device and queues.
			float fQueuePriority[] = { 1.0f };
			m_ui32QueueFamilyIndex = ui32BestFamily;
			
			VkDeviceQueueCreateInfo dqciQueueCreateInfo = {};
			dqciQueueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
			dqciQueueCreateInfo.queueFamilyIndex = m_ui32QueueFamilyIndex;
			dqciQueueCreateInfo.queueCount = std::size( fQueuePriority );
			dqciQueueCreateInfo.pQueuePriorities = fQueuePriority;

			VkDeviceCreateInfo dciDeviceCreateInfo = {};
			dciDeviceCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
			dciDeviceCreateInfo.queueCreateInfoCount = 1;
			dciDeviceCreateInfo.pQueueCreateInfos = &dqciQueueCreateInfo;
			std::vector<const char *> vEnabledDeviceExtensions = vDeviceExtensions;
#ifndef LSN_WINDOWS
			if ( CVulkan::CheckDeviceExtensionSupport( pdPhysicalDevice, { "VK_KHR_portability_subset" } ) ) {
				vEnabledDeviceExtensions.push_back( "VK_KHR_portability_subset" );
			}
#endif
			dciDeviceCreateInfo.enabledExtensionCount = static_cast<uint32_t>(vEnabledDeviceExtensions.size());
			dciDeviceCreateInfo.ppEnabledExtensionNames = vEnabledDeviceExtensions.data();

			CVulkan::LSN_DEVICE dDevice( pdPhysicalDevice, &dciDeviceCreateInfo );
			if ( !dDevice.Valid() ) { return false; }
			
			VkQueue qGraphicsQueue;
			CVulkan::m_pfGetDeviceQueue( dDevice.dDevice, m_ui32QueueFamilyIndex, 0, &qGraphicsQueue );

			// Query capabilities.
			VkSurfaceCapabilitiesKHR scCapabilities;
			if ( CVulkan::m_pfGetPhysicalDeviceSurfaceCapabilitiesKHR( pdPhysicalDevice, sSurface.sSurface, &scCapabilities ) != VK_SUCCESS ) {
				return false;
			}

			// Format & Present Mode.
			VkFormat fSwapFormat = CVulkan::GetBackSurfaceFormat( pdPhysicalDevice, sSurface.sSurface, WantsSrgbFormat(), true );
			if ( fSwapFormat == VK_FORMAT_UNDEFINED ) { return false; }
			VkPresentModeKHR pmPresentMode = CVulkan::GetPresentMode( pdPhysicalDevice, sSurface.sSurface, m_bVSync );

			// Number of back-buffer images.
			uint32_t ui32SwapImages = scCapabilities.minImageCount + 1;
			if ( scCapabilities.maxImageCount > 0 && ui32SwapImages > scCapabilities.maxImageCount ) {
				ui32SwapImages = scCapabilities.maxImageCount;
			}

			// Surface transform.
			VkSurfaceTransformFlagBitsKHR stfbTrans;
			if ( scCapabilities.supportedTransforms & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR ) {
				stfbTrans = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
			}
			else {
				stfbTrans = scCapabilities.currentTransform;
			}

			// Resolution/Extent.
			VkExtent2D eExtent;
			if ( scCapabilities.currentExtent.width != 0xFFFFFFFF && scCapabilities.currentExtent.width && scCapabilities.currentExtent.height ) {
				eExtent = scCapabilities.currentExtent;
			}
			else {
#ifdef LSN_WINDOWS
				RECT rClient;
				::GetClientRect( _hWnd, &rClient );
				eExtent.width = std::clamp<uint32_t>( rClient.right - rClient.left, scCapabilities.minImageExtent.width, scCapabilities.maxImageExtent.width );
				eExtent.height = std::clamp<uint32_t>( rClient.bottom - rClient.top, scCapabilities.minImageExtent.height, scCapabilities.maxImageExtent.height );
#else
				eExtent.width = std::clamp<uint32_t>( std::max<uint32_t>( m_ui32TargetW, 1 ), scCapabilities.minImageExtent.width, scCapabilities.maxImageExtent.width );
				eExtent.height = std::clamp<uint32_t>( std::max<uint32_t>( m_ui32TargetH, 1 ), scCapabilities.minImageExtent.height, scCapabilities.maxImageExtent.height );
#endif
			}

			// Create the Swapchain.
			VkSwapchainCreateInfoKHR sciSwapChainCreateInfo = {};
			sciSwapChainCreateInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
			sciSwapChainCreateInfo.pNext = NULL;
			sciSwapChainCreateInfo.surface = sSurface.sSurface;
			sciSwapChainCreateInfo.minImageCount = ui32SwapImages;
			sciSwapChainCreateInfo.imageFormat = fSwapFormat;
			sciSwapChainCreateInfo.imageExtent = eExtent;
			sciSwapChainCreateInfo.preTransform = stfbTrans;
			sciSwapChainCreateInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
			sciSwapChainCreateInfo.imageArrayLayers = 1;
			sciSwapChainCreateInfo.presentMode = pmPresentMode;
			sciSwapChainCreateInfo.oldSwapchain = VK_NULL_HANDLE;
			sciSwapChainCreateInfo.clipped = VK_TRUE;
			sciSwapChainCreateInfo.imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
			sciSwapChainCreateInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
			// Allow the images to be copied to the CPU (video capture) where supported.
			const bool bCanCopy = (scCapabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0;
			if ( bCanCopy ) { sciSwapChainCreateInfo.imageUsage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT; }
			sciSwapChainCreateInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
			sciSwapChainCreateInfo.queueFamilyIndexCount = 1;
			sciSwapChainCreateInfo.pQueueFamilyIndices = &m_ui32QueueFamilyIndex;

			CVulkan::LSN_SWAPCHAIN sSwapChain( dDevice.dDevice, &sciSwapChainCreateInfo );
			if ( !sSwapChain.Valid() ) { return false; }

			// Create synchronization objects.
			VkFenceCreateInfo fciFenceCreateInfo = { VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
			fciFenceCreateInfo.flags = 0; // Unsignaled state

			CVulkan::LSN_FENCE fFence( dDevice.dDevice, &fciFenceCreateInfo );
			if ( !fFence.Valid() ) { return false; }

			m_hWnd = _hWnd;
			m_pdPhysicalDevice = pdPhysicalDevice;
			m_fSwapFormat = fSwapFormat;
			m_pmPresentMode = pmPresentMode;
			m_ui32SwapImages = ui32SwapImages;
			m_eSwapExtent = eExtent;
			m_bSwapCanCopy = bCanCopy;
			m_ui64SwapGeneration = s_ui64NextGeneration++;
			
			m_fFence = std::move( fFence );
			m_qGraphicsQueue = qGraphicsQueue;
			m_sSwapchain = std::move( sSwapChain );
			m_dDevice = std::move( dDevice );
			m_sBackbuffer = std::move( sSurface );
			m_iInstance = std::move( iInstance );
			m_hLib = std::move( hLib );
			m_fWantedFormat = fSwapFormat;
			m_bFormatDirty = false;
			ApplyLayerColorSpace();
			return true;
		}
		catch ( ... ) { return false; }

		return false;
	}

	/**
	 * Flushes the command queue, blocking the CPU until the GPU has finished all pending operations.
	 *
	 * \return Returns true if the flush was successful.
	 **/
	bool CVulkanDevice::FlushCommandQueue() {
		if ( !m_qGraphicsQueue || !m_fFence.Valid() ) { return false; }

		if ( CVulkan::m_pfResetFences( m_dDevice.dDevice, 1, &m_fFence.fFence ) != VK_SUCCESS ) { return false; }

		if ( CVulkan::m_pfQueueSubmit( m_qGraphicsQueue, 0, nullptr, m_fFence.fFence ) != VK_SUCCESS ) { return false; }

		if ( CVulkan::m_pfWaitForFences( m_dDevice.dDevice, 1, &m_fFence.fFence, VK_TRUE, UINT64_MAX ) != VK_SUCCESS ) { return false; }

		return true;
	}

	/**
	 * Resizes the swap chain backbuffers to match the current target window dimensions.
	 * Note: It is the caller's responsibility to release any active Render Target Views referencing the swap chain before calling this.
	 *
	 * \return Returns true if the swap chain was successfully resized.
	 **/
	bool CVulkanDevice::ResizeSwapChain() {
		if ( !m_sSwapchain.Valid() ) { return false; }

		// A minimized window has no area, and a swap chain cannot be 0 pixels in size.  Keep the current one until the window has an
		//	area again (checked before flushing the queue, since this is retried every frame while minimized).
#ifdef LSN_WINDOWS
		RECT rClient;
		::GetClientRect( m_hWnd, &rClient );
		if ( rClient.right <= rClient.left || rClient.bottom <= rClient.top ) { return false; }
#else
		if ( !m_ui32TargetW || !m_ui32TargetH ) { return false; }
#endif

		if ( !FlushCommandQueue() ) { return false; }

		const VkFormat fFormat = (m_bFormatDirty && m_fWantedFormat != VK_FORMAT_UNDEFINED) ? m_fWantedFormat : m_fSwapFormat;
		const VkPresentModeKHR pmPresentMode = m_bPresentModeDirty ? CVulkan::GetPresentMode( m_pdPhysicalDevice, m_sBackbuffer.sSurface, m_bVSync ) : m_pmPresentMode;

		VkSurfaceCapabilitiesKHR scCapabilities;
		if ( CVulkan::m_pfGetPhysicalDeviceSurfaceCapabilitiesKHR( m_pdPhysicalDevice, m_sBackbuffer.sSurface, &scCapabilities ) != VK_SUCCESS ) {
			return false;
		}

#ifdef LSN_WINDOWS
		uint32_t ui32Width = static_cast<uint32_t>(rClient.right - rClient.left);
		uint32_t ui32Height = static_cast<uint32_t>(rClient.bottom - rClient.top);
#else
		uint32_t ui32Width = m_ui32TargetW;
		uint32_t ui32Height = m_ui32TargetH;
		if ( scCapabilities.currentExtent.width != 0xFFFFFFFF && scCapabilities.currentExtent.width && scCapabilities.currentExtent.height ) {
			ui32Width = scCapabilities.currentExtent.width;
			ui32Height = scCapabilities.currentExtent.height;
		}
#endif

		VkSwapchainCreateInfoKHR sciSwapChainCreateInfo = {};
		sciSwapChainCreateInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
		sciSwapChainCreateInfo.pNext = NULL;
		sciSwapChainCreateInfo.surface = m_sBackbuffer.sSurface;
		// Keep the image count Create() chose (minImageCount + 1), clamped to the current capabilities.  This used to drop to 2, and with
		//	only minImageCount images the presentation engine may hold all of them (one on screen, one queued), so every
		//	vkAcquireNextImageKHR() waits for the next composition.  That wait happens on the UI thread.
		uint32_t ui32Images = m_ui32SwapImages ? m_ui32SwapImages : (scCapabilities.minImageCount + 1);
		ui32Images = std::max<uint32_t>( ui32Images, scCapabilities.minImageCount );
		if ( scCapabilities.maxImageCount > 0 && ui32Images > scCapabilities.maxImageCount ) {
			ui32Images = scCapabilities.maxImageCount;
		}
		sciSwapChainCreateInfo.minImageCount = ui32Images;
		sciSwapChainCreateInfo.imageFormat = fFormat;
		sciSwapChainCreateInfo.imageExtent.width = std::clamp( ui32Width, scCapabilities.minImageExtent.width, scCapabilities.maxImageExtent.width );
		sciSwapChainCreateInfo.imageExtent.height = std::clamp( ui32Height, scCapabilities.minImageExtent.height, scCapabilities.maxImageExtent.height );
		if ( !sciSwapChainCreateInfo.imageExtent.width || !sciSwapChainCreateInfo.imageExtent.height ) { return false; }
		sciSwapChainCreateInfo.preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
		sciSwapChainCreateInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
		sciSwapChainCreateInfo.imageArrayLayers = 1;
		sciSwapChainCreateInfo.presentMode = pmPresentMode;
		sciSwapChainCreateInfo.clipped = VK_TRUE;
		sciSwapChainCreateInfo.imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
		sciSwapChainCreateInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
		// Allow the images to be copied to the CPU (video capture) where supported.
		const bool bCanCopy = (scCapabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0;
		if ( bCanCopy ) { sciSwapChainCreateInfo.imageUsage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT; }
		sciSwapChainCreateInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
		sciSwapChainCreateInfo.queueFamilyIndexCount = 1;
		sciSwapChainCreateInfo.pQueueFamilyIndices = &m_ui32QueueFamilyIndex;
		
		// The new swapchain takes the old one as a reference so Vulkan can optimally reallocate.
		sciSwapChainCreateInfo.oldSwapchain = m_sSwapchain.sSwapchain;

		CVulkan::LSN_SWAPCHAIN sNewSwapchain( m_dDevice.dDevice, &sciSwapChainCreateInfo );
		if ( !sNewSwapchain.Valid() ) { return false; }

		// The old swap chain is kept until the filter has destroyed the image views and framebuffers made from its images (destroying
		//	the images first is invalid, and some drivers crash on it).  See DestroyRetiredSwapChains().
		try {
			m_vRetiredSwapchains.push_back( std::move( m_sSwapchain ) );
		}
		catch ( ... ) {}
		m_sSwapchain = std::move( sNewSwapchain );
		m_eSwapExtent = sciSwapChainCreateInfo.imageExtent;
		m_bSwapCanCopy = bCanCopy;
		m_ui64SwapGeneration = s_ui64NextGeneration++;
		m_fSwapFormat = fFormat;
		m_bFormatDirty = false;
		m_pmPresentMode = pmPresentMode;
		m_bPresentModeDirty = false;
		ApplyLayerColorSpace();

		return true;
	}

	/**
	 * Sets whether presenting waits for the vertical blank (V-Sync).  If that needs another present mode, OutputFormatDirty() returns
	 *	true until ResizeSwapChain() re-creates the swap chain.
	 *
	 * \param _bVSync If true, presenting waits for the vertical blank.
	 **/
	void CVulkanDevice::SetVSync( bool _bVSync ) {
		if ( _bVSync == m_bVSync ) { return; }
		m_bVSync = _bVSync;
		if ( !m_sSwapchain.Valid() ) { return; }
		m_bPresentModeDirty = CVulkan::GetPresentMode( m_pdPhysicalDevice, m_sBackbuffer.sSurface, m_bVSync ) != m_pmPresentMode;
	}

	/**
	 * Sets the host display (monitor) settings that the swap chain must match.  If they need a different swap-chain format, OutputFormatDirty()
	 *	returns true until ResizeSwapChain() re-creates the swap chain; otherwise (on macOS) the color space of the layer is updated at once.
	 *
	 * \param _dsSettings The host display settings.
	 **/
	void CVulkanDevice::SetDisplayOutput( const CColorSpace::LSN_DISPLAY_SETTINGS &_dsSettings ) {
		if ( _dsSettings.cspColorSpace == m_dsOutput.cspColorSpace && _dsSettings.gGamma == m_dsOutput.gGamma && _dsSettings.orOutputRange == m_dsOutput.orOutputRange ) { return; }
		m_dsOutput = _dsSettings;
		if ( !m_sSwapchain.Valid() ) { return; }
		const VkFormat fWanted = CVulkan::GetBackSurfaceFormat( m_pdPhysicalDevice, m_sBackbuffer.sSurface, WantsSrgbFormat(), true );
		if ( fWanted != VK_FORMAT_UNDEFINED && fWanted != m_fSwapFormat ) {
			m_fWantedFormat = fWanted;
			m_bFormatDirty = true;
		}
		else {
			m_fWantedFormat = m_fSwapFormat;
			m_bFormatDirty = false;
			ApplyLayerColorSpace();
		}
	}

	/**
	 * Determines whether the host display settings can use a hardware sRGB swap-chain format (the sRGB curve and the full output range).
	 *
	 * \return Returns true if an sRGB swap-chain format should be used.
	 **/
	bool CVulkanDevice::WantsSrgbFormat() const {
		return CColorSpace::IsHardwareSrgbGamma( m_dsOutput.gGamma ) && m_dsOutput.orOutputRange == CColorSpace::LSN_OR_FULL;
	}

	/**
	 * Sets the color space of the CAMetalLayer (macOS only) to the one the swap-chain contents are encoded in, so that the system converts
	 *	them to the real display.  A named system color space is used where one matches exactly, then a calibrated RGB color space for pure
	 *	power curves, then an ICC profile.  It is set at once and again on the main thread, which also logs the result.
	 **/
	void CVulkanDevice::ApplyLayerColorSpace() {
#ifdef LSN_APPLE
		if ( !m_hWnd ) { return; }
		const bool bIec = CVulkan::IsSrgbFormat( m_fSwapFormat ) && WantsSrgbFormat();
		const CColorSpace::LSN_COLOR_SPACE cspSpace = m_dsOutput.cspColorSpace;
		const CNesPalette::LSN_GAMMA gGamma = (m_dsOutput.gGamma == CNesPalette::LSN_G_AUTO) ? CNesPalette::LSN_G_sRGB : m_dsOutput.gGamma;
		const bool bSrgbPrimaries = cspSpace == CColorSpace::LSN_CSP_SRGB || cspSpace == CColorSpace::LSN_CSP_BT709;
		CFStringRef sName = nullptr;
		if ( bSrgbPrimaries ) {
			if ( bIec ) { sName = kCGColorSpaceSRGB; }
			else if ( gGamma == CNesPalette::LSN_G_NONE ) { sName = kCGColorSpaceLinearSRGB; }
			else if ( gGamma == CNesPalette::LSN_G_SMPTE170M ) { sName = kCGColorSpaceITUR_709; }
		}
		else if ( cspSpace == CColorSpace::LSN_CSP_DISPLAY_P3 ) {
			if ( bIec ) { sName = kCGColorSpaceDisplayP3; }
			else if ( gGamma == CNesPalette::LSN_G_NONE ) { sName = kCGColorSpaceLinearDisplayP3; }
		}
		else if ( cspSpace == CColorSpace::LSN_CSP_BT2020 ) {
			if ( gGamma == CNesPalette::LSN_G_SMPTE170M ) { sName = kCGColorSpaceITUR_2020; }
			else if ( gGamma == CNesPalette::LSN_G_NONE ) { sName = kCGColorSpaceLinearITUR_2020; }
		}
		else if ( cspSpace == CColorSpace::LSN_CSP_ADOBE_RGB && gGamma == CNesPalette::LSN_G_ADOBERGB ) { sName = kCGColorSpaceAdobeRGB1998; }
		else if ( cspSpace == CColorSpace::LSN_CSP_APPLE_GENERIC_RGB ) {
			if ( gGamma == CNesPalette::LSN_G_POW_1_8 ) { sName = kCGColorSpaceGenericRGB; }
			else if ( gGamma == CNesPalette::LSN_G_NONE ) { sName = kCGColorSpaceGenericRGBLinear; }
		}
		else if ( cspSpace == CColorSpace::LSN_CSP_DCI_P3 && gGamma == CNesPalette::LSN_G_DCIP3 ) { sName = kCGColorSpaceDCIP3; }
		else if ( cspSpace == CColorSpace::LSN_CSP_PROPHOTO_RGB && gGamma == CNesPalette::LSN_G_ROMM ) { sName = kCGColorSpaceROMMRGB; }
		else if ( cspSpace == CColorSpace::LSN_CSP_ACES_AP1 && gGamma == CNesPalette::LSN_G_NONE ) { sName = kCGColorSpaceACESCGLinear; }

		auto aUsable = []( CGColorSpaceRef _csSpace ) -> CGColorSpaceRef {
			if ( _csSpace && !::CGColorSpaceSupportsOutput( _csSpace ) ) {
				::CGColorSpaceRelease( _csSpace );
				return nullptr;
			}
			return _csSpace;
		};
		double dWhite[3], dMatrix[3][3];
		const bool bMatrix = CColorSpace::RgbToXyz( cspSpace, dWhite, dMatrix );
		auto aCalibrated = [&]( double _dGamma ) -> CGColorSpaceRef {
			if ( !bMatrix ) { return nullptr; }
			const CGFloat fWhite[3] = { CGFloat( dWhite[0] ), CGFloat( dWhite[1] ), CGFloat( dWhite[2] ) };
			const CGFloat fBlack[3] = { 0.0, 0.0, 0.0 };
			const CGFloat fGamma[3] = { CGFloat( _dGamma ), CGFloat( _dGamma ), CGFloat( _dGamma ) };
			const CGFloat fMatrix[9] = {
				CGFloat( dMatrix[0][0] ), CGFloat( dMatrix[1][0] ), CGFloat( dMatrix[2][0] ),
				CGFloat( dMatrix[0][1] ), CGFloat( dMatrix[1][1] ), CGFloat( dMatrix[2][1] ),
				CGFloat( dMatrix[0][2] ), CGFloat( dMatrix[1][2] ), CGFloat( dMatrix[2][2] ),
			};
			return ::CGColorSpaceCreateCalibratedRGB( fWhite, fBlack, fGamma, fMatrix );
		};

		std::string sHow = "named";
		CGColorSpaceRef csSpace = sName ? aUsable( ::CGColorSpaceCreateWithName( sName ) ) : nullptr;
		double dGamma = 2.2;
		const bool bPower = !bIec && CColorSpace::PowerCurve( gGamma, dGamma );
		if ( !csSpace && bPower ) {
			sHow = "calibrated, gamma " + std::to_string( dGamma );
			csSpace = aUsable( aCalibrated( dGamma ) );
		}
		if ( !csSpace ) {
			sHow = "ICC";
			std::vector<uint8_t> vIcc = CColorSpace::IccProfile( cspSpace, gGamma, bIec );
			if ( vIcc.size() ) {
				CFDataRef dData = ::CFDataCreate( kCFAllocatorDefault, vIcc.data(), CFIndex( vIcc.size() ) );
				if ( dData ) {
					csSpace = aUsable( ::CGColorSpaceCreateWithICCData( dData ) );
					::CFRelease( dData );
				}
			}
		}
		if ( !csSpace ) {
			sHow = "calibrated fallback, gamma " + std::to_string( bIec ? 2.2 : dGamma );
			csSpace = aUsable( aCalibrated( bIec ? 2.2 : dGamma ) );
		}
		if ( !csSpace ) {
			lsn::DebugLine( "BeesNES: no usable layer color space could be created." );
			return;
		}
		SetLayerColorSpace( m_hWnd, csSpace );
		LSN_LAYER_SPACE * plsSet = new( std::nothrow ) LSN_LAYER_SPACE();
		if ( plsSet ) {
			plsSet->pvLayer = m_hWnd;
			::CFRetain( m_hWnd );
			plsSet->csSpace = csSpace;
			plsSet->sDesc = "BeesNES: host color space " + std::to_string( int( cspSpace ) ) + ", gamma " + std::to_string( int( gGamma ) ) +
				", swap format " + std::to_string( int( m_fSwapFormat ) ) + ", layer color space " + sHow;
			if ( sName ) {
				char szName[128];
				if ( ::CFStringGetCString( sName, szName, sizeof( szName ), kCFStringEncodingUTF8 ) ) { plsSet->sDesc += std::string( " (" ) + szName + ")"; }
			}
			::dispatch_async_f( dispatch_get_main_queue(), plsSet, &CVulkanDevice::SetLayerColorSpaceMain );
		}
		else { ::CGColorSpaceRelease( csSpace ); }
#endif
	}

#ifdef LSN_APPLE
	/**
	 * Sets the color space of a CAMetalLayer in an explicit transaction without animation.
	 *
	 * \param _pvLayer The CAMetalLayer.
	 * \param _csSpace The color space.
	 **/
	void CVulkanDevice::SetLayerColorSpace( void * _pvLayer, CGColorSpaceRef _csSpace ) {
		Class cTrans = ::objc_getClass( "CATransaction" );
		if ( cTrans ) {
			reinterpret_cast<void (*)( Class, SEL )>( ::objc_msgSend )( cTrans, ::sel_registerName( "begin" ) );
			reinterpret_cast<void (*)( Class, SEL, BOOL )>( ::objc_msgSend )( cTrans, ::sel_registerName( "setDisableActions:" ), YES );
		}
		reinterpret_cast<void (*)( id, SEL, CGColorSpaceRef )>( ::objc_msgSend )( static_cast<id>( _pvLayer ), ::sel_registerName( "setColorspace:" ), _csSpace );
		if ( cTrans ) {
			reinterpret_cast<void (*)( Class, SEL )>( ::objc_msgSend )( cTrans, ::sel_registerName( "commit" ) );
		}
	}

	/**
	 * Sets the color space of a CAMetalLayer on the main thread (called through dispatch_async_f()), logs the color space read back from the
	 *	layer, and releases the context with the references it holds.
	 *
	 * \param _pvContext The LSN_LAYER_SPACE created by ApplyLayerColorSpace().
	 **/
	void CVulkanDevice::SetLayerColorSpaceMain( void * _pvContext ) {
		LSN_LAYER_SPACE * plsSet = static_cast<LSN_LAYER_SPACE *>(_pvContext);
		SetLayerColorSpace( plsSet->pvLayer, plsSet->csSpace );
		CGColorSpaceRef csNow = reinterpret_cast<CGColorSpaceRef (*)( id, SEL )>( ::objc_msgSend )( static_cast<id>( plsSet->pvLayer ), ::sel_registerName( "colorspace" ) );
		std::string sNow = csNow ? (csNow == plsSet->csSpace ? "the requested one" : "a different one") : "nil";
		if ( csNow ) {
			CFStringRef sName = ::CGColorSpaceCopyName( csNow );
			if ( sName ) {
				char szName[128];
				if ( ::CFStringGetCString( sName, szName, sizeof( szName ), kCFStringEncodingUTF8 ) ) { sNow += std::string( " (" ) + szName + ")"; }
				::CFRelease( sName );
			}
		}
		lsn::DebugLine( plsSet->sDesc + "; read back on the main thread: " + sNow );
		::CGColorSpaceRelease( plsSet->csSpace );
		::CFRelease( plsSet->pvLayer );
		delete plsSet;
	}
#endif

	/**
	 * Destroys the swap chains replaced by ResizeSwapChain().  They are kept until the image views and framebuffers made from their images
	 *	have been destroyed (call this after releasing them).
	 **/
	void CVulkanDevice::DestroyRetiredSwapChains() {
		m_vRetiredSwapchains.clear();
	}

	/**
	 * Determines whether images of a format can be sampled with linear filtering (optional for 32-bit floating-point formats).
	 *
	 * \param _fFormat The format to check.
	 * \return Returns true if images of the format can be sampled with VK_FILTER_LINEAR.
	 **/
	bool CVulkanDevice::SupportsLinearFilter( VkFormat _fFormat ) const {
		if ( m_pdPhysicalDevice == VK_NULL_HANDLE || !CVulkan::m_pfGetPhysicalDeviceFormatProperties ) { return false; }
		VkFormatProperties fpProps = {};
		CVulkan::m_pfGetPhysicalDeviceFormatProperties( m_pdPhysicalDevice, _fFormat, &fpProps );
		return (fpProps.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT) != 0;
	}

	/**
	 * Frees all resources used by this object and leaves the object in a valid reusable state.
	 **/
	void CVulkanDevice::Reset() {
		m_fFence.Reset();
		m_vRetiredSwapchains.clear();
		m_sSwapchain.Reset();
		m_sBackbuffer.Reset();
		m_dDevice.Reset();
		m_iInstance.Reset();
		
		m_hLib.Reset();

		m_pdPhysicalDevice = VK_NULL_HANDLE;
		m_qGraphicsQueue = VK_NULL_HANDLE;
		m_hWnd = NULL;
		m_ui32SwapImages = 0;
		m_eSwapExtent = { 0, 0 };
		m_bSwapCanCopy = false;
		m_ui64SwapGeneration = 0;
	}

}	// namespace lsn

#endif	// #ifdef LSN_VULKAN1
