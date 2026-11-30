# BeesNES for Linux and macOS (software rendering and OpenAL audio; no input yet).  Windows builds still use the .sln.
#
# Linux needs the X11 and OpenAL development packages (e.g. libx11-dev and libopenal-dev).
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
	Src/Bus/LSNBus.cpp
	Src/Cpu/LSNCpu6502.cpp
	Src/Crc/LSNCrc.cpp
	Src/Database/LSNDatabase.cpp
	Src/Display/LSNDisplayClient.cpp
	Src/Display/LSNDisplayHost.cpp
	Src/File/LSNFileBase.cpp
	Src/File/LSNStdFile.cpp
	Src/File/LSNZipFile.cpp
	Src/MiniZ/miniz.c
	Src/OS/LSNFeatureSet.cpp
	Src/Portable/LSNPortableDendySystem.cpp
	Src/Portable/LSNPortableEmulator.cpp
	Src/Portable/LSNPortableNtscJSystem.cpp
	Src/Portable/LSNPortableNtscSystem.cpp
	Src/Portable/LSNPortablePalMSystem.cpp
	Src/Portable/LSNPortablePalNSystem.cpp
	Src/Portable/LSNPortablePalSystem.cpp
	Src/Portable/LSNPortableSettings.cpp
	Src/Roms/LSNRom.cpp
	Src/Roms/LSNRomInfo.cpp
	Src/System/LSNSystem.cpp
	Src/System/LSNSystemBase.cpp
	Src/Time/LSNClock.cpp
	Src/Utilities/LSNUtilities.cpp
	Src/Wav/LSNWavFile.cpp
)

add_library( BeesNESCore STATIC ${LSN_CORE_SOURCES} )
target_include_directories( BeesNESCore PUBLIC
	Src
	Libraries/ExpressionEvaluator/Src
	Libraries/LSon/Src
	Libraries/LSXML/Src
)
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
if ( CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU" )
	target_compile_options( BeesNESCore PUBLIC $<$<COMPILE_LANGUAGE:CXX,OBJCXX>:-Wno-deprecated-declarations> )
endif ()
find_package( Threads REQUIRED )
target_link_libraries( BeesNESCore PUBLIC Threads::Threads )

if ( APPLE )
	add_executable( BeesNES MACOSX_BUNDLE Src/MacOs/LSNMacMain.mm )
	set_source_files_properties( Src/MacOs/LSNMacMain.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc" )
	set_target_properties( BeesNES PROPERTIES
		MACOSX_BUNDLE_GUI_IDENTIFIER "com.lspiro.beesnes"
		MACOSX_BUNDLE_BUNDLE_NAME "BeesNES"
		MACOSX_BUNDLE_SHORT_VERSION_STRING "0.1"
	)
	target_link_libraries( BeesNES PRIVATE BeesNESCore "-framework Cocoa" "-framework CoreFoundation" )
	# Palettes and the ROM database go into the bundle's Resources folder.
	add_custom_command( TARGET BeesNES POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_CONTENT_DIR:BeesNES>/Resources/Palettes"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/Palettes/2C02G_wiki.pal" "$<TARGET_BUNDLE_CONTENT_DIR:BeesNES>/Resources/Palettes/"
		COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_CONTENT_DIR:BeesNES>/Resources/Database"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/Database/nes20db.zip" "$<TARGET_BUNDLE_CONTENT_DIR:BeesNES>/Resources/Database/"
	)
else ()
	find_package( X11 REQUIRED )
	add_executable( BeesNES Src/Linux/LSNLinuxMain.cpp )
	target_compile_definitions( BeesNES PRIVATE LSN_SOURCE_DIR="${CMAKE_SOURCE_DIR}" )
	target_link_libraries( BeesNES PRIVATE BeesNESCore X11::X11 )
	# Palettes and the ROM database go next to the executable.
	add_custom_command( TARGET BeesNES POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:BeesNES>/Palettes"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/Palettes/2C02G_wiki.pal" "$<TARGET_FILE_DIR:BeesNES>/Palettes/"
		COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:BeesNES>/Database"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/Database/nes20db.zip" "$<TARGET_FILE_DIR:BeesNES>/Database/"
	)
endif ()
