/**
 * Copyright L. Spiro 2024
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The root of Vulkan 1.0 functionality.
 */


#pragma once

#ifdef LSN_VULKAN1

#include "../../LSNLSpiroNes.h"
#include "LSNVulkanPlatform.h"
#include "../LSNGpuBase.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

namespace lsn {

	/**
	 * Class CVulkan
	 * \brief The root of Vulkan 1.0 functionality.
	 *
	 * Description: The root of Vulkan 1.0 functionality.
	 */
	class CVulkan {
	public :

#include "LSNVulkanWrappers.inl"
		


		// == Functions.
		/**
		 * Cleans up any resources used by Vulkan 1.0.
		 **/
		static void												ShutDown();

		/**
		 * Determines whether Vulkan 1.0 is available.
		 *
		 * \return Returns TRUE if Vulkan 1.0 functionality is available.
		 **/
		static inline BOOL										Supported();

		/**
		 * Enumerates display devices via Vulkan 1.0.
		 * 
		 * \param _vDevices Display devices are added to _vDevices.
		 * \return Returns true if no allocations issues were encountered while adding display devices to _vDevices.
		 **/
		static bool												EnumerateDisplayDevices( std::vector<VkPhysicalDeviceProperties> &_vDevices );

		/**
		 * Creates a VkApplicationInfo structure.
		 * 
		 * \param _pcApplicationName The name of the applictaion.  If nullptr, a default value is used.
		 * \return Returns a VkApplicationInfo structure.
		 **/
		static VkApplicationInfo								CreateApplicationInfo( const char * _pcApplicationName = nullptr );

		/**
		 * Loads the vulkan-1.dll DLL.  If the DLL is not already loaded and loads successfully, the Vulkan function pointers are set.
		 *
		 * \param _hDll The HMODULE into which to load the DLL.
		 * \return Returns true if the DLL was loaded or is already loaded.
		 **/
		static bool												LoadVulkan( lsw::LSW_HMODULE &_hDll );

		/**
		 * Checks for a set of given extensions.
		 * 
		 * \param _vExtensions The list of extensions for which to check.
		 * \return Returns true if all extensions are found.
		 **/
		static bool												CheckInstanceExtensionSupport( const std::vector<const char *> &_vExtensions );

		/**
		 * Checks for a set of given extensions on a given device.
		 * 
		 * \param _pdDevice The device for which to check extensions.
		 * \param _vExtensions The list of extensions for which to check.
		 * \return Returns true if all extensions are found.
		 **/
		static bool												CheckDeviceExtensionSupport( VkPhysicalDevice _pdDevice, const std::vector<const char *> &_vExtensions );

		/**
		 * Gets the format for the swap-chain images (always with the sRGB color space).  If _bSrgb is true, an 8-bit sRGB format (B8G8R8A8
		 *	preferred, then R8G8B8A8) so that the hardware applies the sRGB curve.  Otherwise a format the shader encodes itself:  16-bit floating
		 *	point (macOS only, if _bFloat is true), then 10-bit UNORM, then 8-bit UNORM, then an 8-bit sRGB format as a last resort.
		 *
		 * \param _pdDevice The device.
		 * \param _sSurface The window/back surface.
		 * \param _bSrgb True for an sRGB format, false for a format without a hardware curve.
		 * \param _bFloat True to prefer a 16-bit floating-point format when _bSrgb is false (used only on macOS).
		 * \return Returns the format, or VK_FORMAT_UNDEFINED if the surface offers none of the formats.
		 */
		static VkFormat											GetBackSurfaceFormat( VkPhysicalDevice _pdDevice, VkSurfaceKHR _sSurface, bool _bSrgb = true, bool _bFloat = false );

		/**
		 * Determines whether a swap-chain format is one of the 8-bit sRGB formats (the hardware applies the sRGB curve when writing to it).
		 *
		 * \param _fFormat The format.
		 * \return Returns true if the format is VK_FORMAT_B8G8R8A8_SRGB or VK_FORMAT_R8G8B8A8_SRGB.
		 */
		static bool												IsSrgbFormat( VkFormat _fFormat ) { return _fFormat == VK_FORMAT_B8G8R8A8_SRGB || _fFormat == VK_FORMAT_R8G8B8A8_SRGB; }

		/**
		 * Gets the present mode.  With V-Sync, this is VK_PRESENT_MODE_FIFO_KHR (always supported); without, it is mailbox or immediate
		 *	if either is supported.
		 *
		 * \param _pdDevice The device.
		 * \param _sSurface The window/back surface.
		 * \param _bVSync If true, presenting waits for the vertical blank.
		 * \return Returns the present mode.
		 */
		static VkPresentModeKHR									GetPresentMode( VkPhysicalDevice _pdDevice, VkSurfaceKHR _sSurface, bool _bVSync );

		/**
		 * Gets the default folder for built shaders.
		 * 
		 * \return Returns the default folder where built shaders can be found.
		 **/
		static std::wstring										DefaultShaderBuildFolder();

		/**
		 * \brief Compiles a GLSL shader to SPIR-V using the Vulkan SDK's glslc command line tool.
		 *
		 * \param _pcszSource Null-terminated GLSL source code.
		 * \param _pcszStage The shader stage (e.g., "vertex" or "fragment").
		 * \param _vOutByteCode Output vector to receive the compiled SPIR-V bytecode.
		 * \return Returns true if compilation succeeded and bytecode was produced.
		 */
		static bool												CompileGlslToSpirv( const char * _pcszSource, const char * _pcszStage, std::vector<uint32_t> &_vOutByteCode );

		/**
		 * Creates a Vulkan shader module from SPIR-V code.
		 *
		 * \param _pvkDevice The Vulkan device.
		 * \param _vSpirv The compiled SPIR-V code.
		 * \param _smModule The shader module wrapper to populate.
		 * \return Returns true on success.
		 */
		static bool												LoadSpirv( class CVulkanDevice * _pvkDevice, const std::vector<uint32_t> &_vSpirv, CVulkan::LSN_SHADER_MODULE &_smModule );

		/**
		 * Helper to find an appropriate memory type index for allocations.
		 * 
		 * \param _pdDevice The physical device.
		 * \param _ui32TypeFilter A bitmask specifying the acceptable memory types.
		 * \param _mpfProperties The required memory properties.
		 * \return Returns the index of the memory type, or 0 if none is found.
		 **/
		static uint32_t											FindMemoryType( VkPhysicalDevice _pdDevice, uint32_t _ui32TypeFilter, VkMemoryPropertyFlags _mpfProperties );

		/**
		 * Adds the instance extensions MoltenVK needs (portability enumeration) when they are supported and sets the extensions of the
		 *	instance-creation information.
		 *
		 * \param _iciCreateInfo The instance-creation information.
		 * \param _vExtensions The extensions to enable, to which the portability extensions are added.
		 */
		static void												AddPortabilityInstanceExtensions( VkInstanceCreateInfo &_iciCreateInfo, std::vector<const char *> &_vExtensions );

#ifndef LSN_WINDOWS
		/**
		 * Loads the Vulkan loader (or MoltenVK) from the usual places, including the Vulkan SDK.
		 *
		 * \param _hDll Receives the library.
		 * \return Returns true if a library was loaded.
		 */
		static bool												LoadVulkanLibrary( lsw::LSW_HMODULE &_hDll );

		/**
		 * Gets the folders of the installed Vulkan SDKs:  $VULKAN_SDK, then ~/VulkanSDK/* (newest first).
		 *
		 * \return Returns the SDK folders.
		 */
		static std::vector<std::filesystem::path>				SdkFolders();

		/**
		 * Gets the path of glslc, searching the Vulkan SDKs and the usual install folders.
		 *
		 * \return Returns the path, or "glslc" to use the search path.
		 */
		static std::string										GlslcPath();
#endif

#include "LSNVulkanFuncDecl.inl"


	protected :
		// == Members.
		static BOOL												m_bSupported;								/**< Is Vulkan 1.0 supported? */
		static std::vector<VkPhysicalDeviceProperties>			m_vDisplayDevices;							/**< The array of display devices. */
		static lsw::LSW_HMODULE									m_hDll;										/**< The vulkan-1.dll DLL. */


		// == Functions.
		/**
		 * Checks for Vulkan 1.0 support.
		 * 
		 * \return Returns true if Vulkan 1.0 is supported.
		 **/
		static bool												IsSupported();

		/**
		 * Populates m_vDisplayDevices.
		 **/
		static void												GatherDevices();
	};
	


	// * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
	// DEFINITIONS
	// * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
	// == Functions.
	/**
	 * Determines whether Vulkan 1.0 is available.
	 *
	 * \return Returns TRUE if Vulkan 1.0 functionality is available.
	 **/
	inline BOOL CVulkan::Supported() {
		if LSN_UNLIKELY( m_bSupported == 3 ) { m_bSupported = IsSupported(); }
		return m_bSupported;
	}

}	// namespace lsn

#endif	// #ifdef LSN_VULKAN1
