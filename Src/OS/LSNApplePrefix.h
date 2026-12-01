#pragma once

#if defined( __APPLE__ ) && !defined( LSN_VULKAN1 ) && !defined( LSN_NO_VULKAN ) && defined( __has_include )
#if __has_include( <vulkan/vulkan.h> ) && __has_include( <vulkan/vulkan_metal.h> )
#define LSN_VULKAN1
#endif
#endif
