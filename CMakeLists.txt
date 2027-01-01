# BeesNES for Linux and macOS (software rendering and filters, OpenAL audio, keyboard and USB controller input).  Windows builds still use the .sln.
#
# Linux needs the X11 and OpenAL development packages (e.g. libx11-dev and libopenal-dev).  The Vulkan filters are built when the Vulkan
# headers are found (e.g. libvulkan-dev); using them needs a Vulkan driver and glslc (e.g. the glslc or shaderc package) at run time.
#
#	cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
#	cmake --build build -j
#
# macOS: open BeesNES.xcodeproj in Xcode instead (it builds the same sources).  These commands also work and make build/BeesNES.app.
cmake_minimum_required( VERSION 3.20 )

if ( APPLE )
	# std::format (libc++) needs macOS 13.3.
	set( CMAKE_OSX_DEPLOYMENT_TARGET "13.3" CACHE STRING "Minimum macOS version." )
endif ()

project( BeesNES LANGUAGES C CXX )
if ( APPLE )
	enable_language( OBJCXX )
endif ()

if ( NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES )
	set( CMAKE_BUILD_TYPE Release CACHE STRING "Build type." FORCE )
endif ()

set( CMAKE_CXX_STANDARD 20 )
set( CMAKE_CXX_STANDARD_REQUIRED ON )
set( CMAKE_CXX_EXTENSIONS OFF )
set( CMAKE_OBJCXX_STANDARD 20 )
set( CMAKE_OBJCXX_STANDARD_REQUIRED ON )

set( LSN_CORE_SOURCES
	Libraries/ExpressionEvaluator/Src/EEExpEval.cpp
	Libraries/ExpressionEvaluator/Src/Array/EEArrayBase.cpp
	Libraries/ExpressionEvaluator/Src/EEExpEvalContainer.cpp
	Libraries/ExpressionEvaluator/Src/EEFloatX.cpp
	Libraries/ExpressionEvaluator/Src/Gen/EEExpEvalLexBase.cpp
	Libraries/ExpressionEvaluator/Src/Gen/EEExpEvalParser.cpp
	Libraries/ExpressionEvaluator/Src/Object/EEString.cpp
	Libraries/ExpressionEvaluator/Src/Object/EEStringBaseApi.cpp
	Libraries/ExpressionEvaluator/Src/Object/EEVector.cpp
	Libraries/ExpressionEvaluator/Src/PreProc/EEPreProc.cpp
	Libraries/ExpressionEvaluator/Src/PreProc/EEPreProcContainer.cpp
	Libraries/ExpressionEvaluator/Src/PreProc/EEPreProcLexer.cpp
	Libraries/ExpressionEvaluator/Src/PreProcGen/EEPreProcLexBase.cpp
	Libraries/ExpressionEvaluator/Src/PreProcGen/EEPreProcParser.cpp
	Libraries/ExpressionEvaluator/Src/Html/EEHtml.cpp
	Libraries/ExpressionEvaluator/Src/Unicode/EEUnicode.cpp
	Libraries/LSXML/Src/Gen/LSXmlLexBase.cpp
	Libraries/LSXML/Src/Gen/LSXmlParser.cpp
	Libraries/LSXML/Src/LSXml.cpp
	Libraries/LSXML/Src/LSXmlContainer.cpp
	Libraries/LSon/Src/Gen/LSONJsonLexBase.cpp
	Libraries/LSon/Src/Gen/LSONJsonParser.cpp
	Libraries/LSon/Src/LSONJson.cpp
	Libraries/LSon/Src/LSONJsonContainer.cpp
	Src/Apu/LSNApuUnit.cpp
	Src/Apu/LSNDmc.cpp
	Src/Apu/LSNNoise.cpp
	Src/Apu/LSNSignalInterference.cpp
	Src/Apu/LSNPulse.cpp
	Src/Apu/LSNSequencer.cpp
	Src/Apu/LSNTriangle.cpp
	Src/Audio/LSNAudio.cpp
	Src/Audio/LSNAudioBase.cpp
	Src/Audio/LSNAudioOpenAl.cpp
	Src/Audio/LSNAudioOptions.cpp
	Src/Audio/LSNBiQuadFilterChain.cpp
	Src/Audio/LSNButterworthFilterImpl.cpp
	Src/Audio/OpenAL/LSNOpenAl.cpp
	Src/Audio/OpenAL/LSNOpenAlBuffer.cpp
	Src/Audio/OpenAL/LSNOpenAlContext.cpp
	Src/Audio/OpenAL/LSNOpenAlDevice.cpp
	Src/Audio/OpenAL/LSNOpenAlGetError.cpp
	Src/Audio/OpenAL/LSNOpenAlSource.cpp
	Src/BeesNES/LSNBeesNes.cpp
	Src/Bus/LSNBus.cpp
	Src/Cheats/LSNCheatConverter.cpp
	Src/Cheats/LSNCheatManager.cpp
	Src/ColorSpace/LSNColorSpace.cpp
	Src/Cpu/LSNCpu6502.cpp
	Src/Crc/LSNCrc.cpp
	Src/Database/LSNDatabase.cpp
	Src/Display/LSNDisplayClient.cpp
	Src/Display/LSNDisplayHost.cpp
	Src/Display/LSNScreenshot.cpp
	Src/Event/LSNEvent.cpp
	Src/File/LSNFileBase.cpp
	Src/File/LSNStdFile.cpp
	Src/File/LSNZipFile.cpp
	Src/Filters/LSNBiLinearPostProcess.cpp
	Src/Filters/LSNBleedPostProcess.cpp
	Src/Filters/LSNFilterBase.cpp
	Src/Filters/LSNGpuFilterBase.cpp
	Src/Filters/LSNLSpiroNtscFilterBase.cpp
	Src/Filters/LSNLSpiroPalFilterBase.cpp
	Src/Filters/LSNNesPalette.cpp
	Src/Filters/LSNNtscBlarggFilter.cpp
	Src/Filters/LSNNtscCrtFullFilter.cpp
	Src/Filters/LSNNtscLSpiroFilter.cpp
	Src/Filters/LSNPalCrtFullFilter.cpp
	Src/Filters/LSNPalLSpiroFilter.cpp
	Src/Filters/LSNResamplerBase.cpp
	Src/Filters/LSNRgb24Filter.cpp
	Src/Filters/LSNSrgbPostProcess.cpp
	Src/Filters/LSNVulkanFilterBase.cpp
	Src/Filters/LSNVulkanNtscBlarggFilter.cpp
	Src/Filters/LSNVulkanNtscCrtFullFilter.cpp
	Src/Filters/LSNVulkanNtscLSpiroFilter.cpp
	Src/Filters/LSNVulkanPalCrtFullFilter.cpp
	Src/Filters/LSNVulkanPalLSpiroFilter.cpp
	Src/Filters/LSNVulkanPaletteFilter.cpp
	Src/Filters/NTSC-CRT-Full/crt_core.cpp
	Src/Filters/NTSC-CRT-Full/crt_nes.cpp
	Src/Filters/PAL-CRT-Full/pal_core.cpp
	Src/Filters/PAL-CRT-Full/pal_nes.cpp
	Src/Filters/nes_ntsc/nes_ntsc.c
	Src/GPU/LSNGpuBase.cpp
	Src/GPU/Vulkan/LSNVulkan.cpp
	Src/GPU/Vulkan/LSNVulkanBuffer.cpp
	Src/GPU/Vulkan/LSNVulkanCommandBuffer.cpp
	Src/GPU/Vulkan/LSNVulkanCommandPool.cpp
	Src/GPU/Vulkan/LSNVulkanDescriptorPool.cpp
	Src/GPU/Vulkan/LSNVulkanDescriptorSet.cpp
	Src/GPU/Vulkan/LSNVulkanDescriptorSetLayout.cpp
	Src/GPU/Vulkan/LSNVulkanDevice.cpp
	Src/GPU/Vulkan/LSNVulkanDeviceMemory.cpp
	Src/GPU/Vulkan/LSNVulkanFence.cpp
	Src/GPU/Vulkan/LSNVulkanImage.cpp
	Src/GPU/Vulkan/LSNVulkanPhosphor.cpp
	Src/GPU/Vulkan/LSNVulkanPipeline.cpp
	Src/GPU/Vulkan/LSNVulkanPipelineLayout.cpp
	Src/GPU/Vulkan/LSNVulkanQueryPool.cpp
	Src/GPU/Vulkan/LSNVulkanQueue.cpp
	Src/GPU/Vulkan/LSNVulkanResampler.cpp
	Src/GPU/Vulkan/LSNVulkanSemaphore.cpp
	Src/GPU/Vulkan/LSNVulkanTextureGamma.cpp
	Src/GPU/Vulkan/LSNVulkanTexturePixelScaler.cpp
	Src/GPU/Vulkan/LSNVulkanTextureRenderer.cpp
	Src/GPU/Vulkan/LSNVulkanTextureUploader.cpp
	Src/Input/LSNControllerListener.cpp
	Src/Input/LSNStateController.cpp
	Src/Input/LSNUsbControllerBase.cpp
	Src/LibPng/png.c
	Src/LibPng/pngerror.c
	Src/LibPng/pngget.c
	Src/LibPng/pngmem.c
	Src/LibPng/pngpread.c
	Src/LibPng/pngread.c
	Src/LibPng/pngrio.c
	Src/LibPng/pngrtran.c
	Src/LibPng/pngrutil.c
	Src/LibPng/pngset.c
	Src/LibPng/pngtrans.c
	Src/LibPng/pngwio.c
	Src/LibPng/pngwrite.c
	Src/LibPng/pngwtran.c
	Src/LibPng/pngwutil.c
	Src/MiniZ/miniz.c
	Src/Movie/LSNInputMovie.cpp
	Src/OS/LSNFeatureSet.cpp
	Src/Options/LSNVideoOptionsFields.cpp
	Src/Options/LSNVideoSettingsIo.cpp
	Src/Peripherals/LSNStdController.cpp
	Src/Ppu/LSNPpuSignalExport.cpp
	Src/Ppu/LSNPpuSignalTables.cpp
	Src/Portable/LSNPortableAudioModels.cpp
	Src/Portable/LSNPortableEmulator.cpp
	Src/Portable/LSNPortableInputModels.cpp
	Src/Portable/LSNPortableCheatsModel.cpp
	Src/Portable/LSNPortablePatchModel.cpp
	Src/Portable/LSNPortableStrings.cpp
	Src/Portable/LSNPortableVideoModel.cpp
	Src/Portable/LSNPortableVideoRecordingModel.cpp
	Src/Portable/LSNPortableWavEditorModel.cpp
	Src/Roms/LSNRom.cpp
	Src/Roms/LSNRomInfo.cpp
	Src/System/LSNSystem.cpp
	Src/System/LSNSystemBase.cpp
	Src/Time/LSNClock.cpp
	Src/Utilities/LSNCpuTemperatureReader.cpp
	Src/Utilities/LSNExpression.cpp
	Src/Utilities/LSNHotkeyManager.cpp
	Src/Utilities/LSNTextureAddressing.cpp
	Src/Utilities/LSNThreadPool.cpp
	Src/Utilities/LSNUtilities.cpp
	Src/Video/LSNFfmpegProcess.cpp
	Src/Video/LSNVideoExporter.cpp
	Src/Video/LSNVideoFormat.cpp
	Src/Wav/LSNWavEditor.cpp
	Src/Wav/LSNWavFile.cpp
)

add_library( BeesNESCore STATIC ${LSN_CORE_SOURCES} )
target_include_directories( BeesNESCore PUBLIC
	Src
	Libraries/ExpressionEvaluator/Src
	Libraries/LSon/Src
	Libraries/LSXML/Src
)
# x86 SIMD level.  The filters have SSE 4.1, AVX, AVX2, and AVX-512 paths (as on Windows); GCC and Clang only compile the paths the
#	target allows, and the whole program may then use those instructions, so the level is the minimum CPU.  arm64 always uses NEON.
#	macOS 13 (the minimum) only runs on Intel Macs with AVX2.
set( BEESNES_X86_SIMD "AVX2" CACHE STRING "x86 SIMD level: SSE4, AVX2, or AVX512." )
set_property( CACHE BEESNES_X86_SIMD PROPERTY STRINGS SSE4 AVX2 AVX512 )
if ( BEESNES_X86_SIMD STREQUAL "SSE4" )
	set( LSN_X86_FLAGS -msse4.2 -mpopcnt )
elseif ( BEESNES_X86_SIMD STREQUAL "AVX512" )
	set( LSN_X86_FLAGS -mavx2 -mfma -mbmi -mbmi2 -mf16c -mavx512f -mavx512bw -mavx512dq -mavx512vl -mavx512cd )
else ()
	set( LSN_X86_FLAGS -mavx2 -mfma -mbmi -mbmi2 -mf16c )
endif ()
if ( APPLE )
	# Only the x86_64 slice (universal builds included).
	foreach( LSN_FLAG ${LSN_X86_FLAGS} )
		target_compile_options( BeesNESCore PUBLIC "SHELL:-Xarch_x86_64 ${LSN_FLAG}" )
	endforeach ()
elseif ( CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64|i[3-6]86)$" )
	target_compile_options( BeesNESCore PUBLIC ${LSN_X86_FLAGS} )
endif ()

option( BEESNES_NULL_AUDIO "Build without audio (no OpenAL needed)." OFF )
if ( BEESNES_NULL_AUDIO )
	target_compile_definitions( BeesNESCore PUBLIC LSN_NULL_AUDIO )
elseif ( APPLE )
	# OpenAL.framework (deprecated by Apple but still shipped).
	target_compile_definitions( BeesNESCore PUBLIC AL_SILENCE_DEPRECATION )
	target_link_libraries( BeesNESCore PUBLIC "-framework OpenAL" )
else ()
	find_package( OpenAL REQUIRED )
	# The sources include "al.h", so the AL folder itself is the include path.
	target_include_directories( BeesNESCore PUBLIC ${OPENAL_INCLUDE_DIR} )
	target_link_libraries( BeesNESCore PUBLIC ${OPENAL_LIBRARY} )
endif ()
if ( APPLE )
	file( GLOB LSN_VULKAN_SDK_INCLUDES "$ENV{HOME}/VulkanSDK/*/macOS/include" )
	find_path( LSN_VULKAN_INCLUDE_DIR vulkan/vulkan.h HINTS "$ENV{VULKAN_SDK}/include" ${LSN_VULKAN_SDK_INCLUDES} PATHS /opt/homebrew/include /usr/local/include )
	if ( LSN_VULKAN_INCLUDE_DIR )
		target_include_directories( BeesNESCore SYSTEM PUBLIC ${LSN_VULKAN_INCLUDE_DIR} )
	endif ()
	target_compile_options( BeesNESCore PUBLIC "SHELL:-include ${CMAKE_SOURCE_DIR}/Src/OS/LSNApplePrefix.h" )
else ()
	# The Vulkan (GPU) filters need only the Vulkan headers to build; the loader (libvulkan.so.1) is opened at run time.
	option( BEESNES_VULKAN "Build the Vulkan (GPU) filters when the Vulkan headers are found." ON )
	if ( BEESNES_VULKAN )
		find_path( LSN_VULKAN_INCLUDE_DIR vulkan/vulkan.h HINTS "$ENV{VULKAN_SDK}/include" PATHS /usr/include /usr/local/include )
		if ( LSN_VULKAN_INCLUDE_DIR AND EXISTS "${LSN_VULKAN_INCLUDE_DIR}/vulkan/vulkan_xlib.h" )
			target_include_directories( BeesNESCore SYSTEM PUBLIC ${LSN_VULKAN_INCLUDE_DIR} )
			target_compile_definitions( BeesNESCore PUBLIC LSN_VULKAN1 )
			target_link_libraries( BeesNESCore PUBLIC ${CMAKE_DL_LIBS} )
			message( STATUS "BeesNES: Vulkan filters enabled (${LSN_VULKAN_INCLUDE_DIR})." )
		else ()
			message( STATUS "BeesNES: Vulkan headers not found; building without the Vulkan filters." )
		endif ()
	endif ()
endif ()
if ( CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU" )
	target_compile_options( BeesNESCore PUBLIC $<$<COMPILE_LANGUAGE:CXX,OBJCXX>:-Wno-deprecated-declarations> )
endif ()
target_compile_definitions( BeesNESCore PUBLIC LSN_EN_US )
if ( CMAKE_CXX_COMPILER_ID STREQUAL "GNU" )
	target_compile_options( BeesNESCore PUBLIC $<$<COMPILE_LANGUAGE:CXX>:-fno-extended-identifiers> )
endif ()
find_package( Threads REQUIRED )
target_link_libraries( BeesNESCore PUBLIC Threads::Threads )

if ( APPLE )
	add_executable( BeesNES MACOSX_BUNDLE Src/MacOs/LSNMacMain.mm Src/MacOs/LSNMacAboutWindow.mm Src/MacOs/LSNMacAudioWindow.mm Src/MacOs/LSNMacCheatsWindow.mm Src/MacOs/LSNMacInputMovieWindow.mm Src/MacOs/LSNMacInputWindows.mm Src/MacOs/LSNMacPatchWindow.mm Src/MacOs/LSNMacVideoRecordingWindow.mm Src/MacOs/LSNMacVideoWindow.mm Src/MacOs/LSNMacWavEditorWindow.mm Src/MacOs/LSNMacControllers.cpp )
	set_source_files_properties( Src/MacOs/LSNMacMain.mm Src/MacOs/LSNMacAboutWindow.mm Src/MacOs/LSNMacAudioWindow.mm Src/MacOs/LSNMacCheatsWindow.mm Src/MacOs/LSNMacInputMovieWindow.mm Src/MacOs/LSNMacInputWindows.mm Src/MacOs/LSNMacPatchWindow.mm Src/MacOs/LSNMacVideoRecordingWindow.mm Src/MacOs/LSNMacVideoWindow.mm Src/MacOs/LSNMacWavEditorWindow.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc" )
	set_target_properties( BeesNES PROPERTIES
		MACOSX_BUNDLE_GUI_IDENTIFIER "com.lspiro.beesnes"
		MACOSX_BUNDLE_BUNDLE_NAME "BeesNES"
		MACOSX_BUNDLE_SHORT_VERSION_STRING "0.1"
	)
	target_link_libraries( BeesNES PRIVATE BeesNESCore "-framework Cocoa" "-framework CoreFoundation" "-framework QuartzCore" "-framework IOKit" )
	# Palettes and the ROM database go into the bundle's Resources folder.
	add_custom_command( TARGET BeesNES POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_CONTENT_DIR:BeesNES>/Resources/Palettes"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/Palettes/2C02G_wiki.fpal" "${CMAKE_SOURCE_DIR}/Palettes/2C07_wiki.fpal" "$<TARGET_BUNDLE_CONTENT_DIR:BeesNES>/Resources/Palettes/"
		COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_CONTENT_DIR:BeesNES>/Resources/Database"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/Database/nes20db.zip" "$<TARGET_BUNDLE_CONTENT_DIR:BeesNES>/Resources/Database/"
		COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_CONTENT_DIR:BeesNES>/Resources/Cheats"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/Cheats/Cheats.zip" "$<TARGET_BUNDLE_CONTENT_DIR:BeesNES>/Resources/Cheats/"
	)
else ()
	find_package( X11 REQUIRED )
	add_executable( BeesNES Src/Linux/LSNLinuxMain.cpp Src/Linux/LSNLinuxGui.cpp Src/Linux/LSNLinuxDialogs.cpp Src/Linux/LSNLinuxControllers.cpp Src/Linux/LSNLinuxCheatsDialogs.cpp Src/Linux/LSNLinuxWavEditorDialogs.cpp )
	target_compile_definitions( BeesNES PRIVATE LSN_SOURCE_DIR="${CMAKE_SOURCE_DIR}" )
	target_link_libraries( BeesNES PRIVATE BeesNESCore X11::X11 )
	# Palettes and the ROM database go next to the executable.
	add_custom_command( TARGET BeesNES POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:BeesNES>/Palettes"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/Palettes/2C02G_wiki.fpal" "${CMAKE_SOURCE_DIR}/Palettes/2C07_wiki.fpal" "$<TARGET_FILE_DIR:BeesNES>/Palettes/"
		COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:BeesNES>/Database"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/Database/nes20db.zip" "$<TARGET_FILE_DIR:BeesNES>/Database/"
		COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:BeesNES>/Cheats"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/Cheats/Cheats.zip" "$<TARGET_FILE_DIR:BeesNES>/Cheats/"
	)
endif ()
