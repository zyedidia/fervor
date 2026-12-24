cmake_minimum_required(VERSION 3.25)

set(CMAKE_OSX_DEPLOYMENT_TARGET 12.0 CACHE STRING "Minimum version of macOS")
# Without an SDK, the compiler of Apple prefers headers in /usr/local/include to
# those of the dependencies.
if(CMAKE_HOST_APPLE AND NOT CMAKE_SYSTEM_NAME AND NOT CMAKE_TOOLCHAIN_FILE AND NOT DEFINED ENV{SDKROOT})
	set(CMAKE_OSX_SYSROOT macosx CACHE STRING "The macOS SDK")
endif()

project(fervor VERSION 0.1.0 LANGUAGES C CXX)

# The default above has no effect in a game that includes the engine after its own
# project command.
if(CMAKE_SYSTEM_NAME STREQUAL "Darwin" AND NOT CMAKE_OSX_SYSROOT)
	execute_process(COMMAND xcrun --sdk macosx --show-sdk-path
		OUTPUT_VARIABLE CMAKE_OSX_SYSROOT OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
endif()

if(APPLE)
	enable_language(OBJC OBJCXX)
	include(CheckSourceCompiles)
	check_source_compiles(OBJCXX "#include <Metal/Metal.h>
		int main() { return (int) MTLLanguageVersion3_1; }" FERVOR_HAS_METAL_3_1)
	if(NOT FERVOR_HAS_METAL_3_1)
		unset(FERVOR_HAS_METAL_3_1 CACHE)
		message(FATAL_ERROR "The macOS 14 SDK or iOS 17 SDK is required. Update Xcode or its command line tools.")
	endif()
endif()

include(GNUInstallDirs)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE Release)
endif()

if(EMSCRIPTEN)
	set(FERVOR_SHARED_DEFAULT OFF)
else()
	set(FERVOR_SHARED_DEFAULT ON)
endif()
option(FERVOR_SHARED "Build the engine as a shared library" ${FERVOR_SHARED_DEFAULT})
option(FERVOR_WEB_THREADS "Use pthreads on the web, which requires a cross-origin isolated page" OFF)
set(FERVOR_STEAMWORKS_DIR "" CACHE PATH "The sdk directory of the Steamworks SDK, whose library is added to the engine")
option(FERVOR_BUILD_EXAMPLES "Build the example games" ${PROJECT_IS_TOP_LEVEL})
option(FERVOR_BUILD_TESTS "Build the test suite" ${PROJECT_IS_TOP_LEVEL})

if(EMSCRIPTEN)
	if(FERVOR_SHARED)
		message(FATAL_ERROR "The web build only supports a static library.")
	endif()
	add_compile_options(-fwasm-exceptions)
	if(FERVOR_WEB_THREADS)
		add_compile_options(-pthread)
	endif()
endif()

include(cmake/Dependencies.cmake)
include(cmake/Libraries.cmake)
include(cmake/Steam.cmake)
include(cmake/FervorGame.cmake)

#
# LOVE's engine code
#

file(GLOB_RECURSE LOVE_SOURCES CONFIGURE_DEPENDS src/common/*.cpp src/modules/*.cpp)
if(APPLE)
	file(GLOB LOVE_APPLE_SOURCES CONFIGURE_DEPENDS src/common/apple.mm src/modules/graphics/metal/*.mm)
	if(IOS)
		list(APPEND LOVE_APPLE_SOURCES src/common/ios.mm)
	else()
		list(APPEND LOVE_APPLE_SOURCES src/common/macos.mm)
	endif()
	# The Objective-C code relies on automatic reference counting.
	set_source_files_properties(${LOVE_APPLE_SOURCES} PROPERTIES COMPILE_OPTIONS -fobjc-arc)
	list(APPEND LOVE_SOURCES ${LOVE_APPLE_SOURCES})
endif()
if(APPLE OR EMSCRIPTEN)
	list(FILTER LOVE_SOURCES EXCLUDE REGEX "/graphics/vulkan/")
endif()

#
# Fervor's public API
#

file(GLOB FERVOR_HEADERS CONFIGURE_DEPENDS include/fervor/*.h)
file(GLOB_RECURSE FERVOR_SOURCES CONFIGURE_DEPENDS src/fervor/*.cpp src/fervor/*.h)

if(FERVOR_SHARED)
	add_library(fervor SHARED)
else()
	add_library(fervor STATIC)
	target_compile_definitions(fervor PUBLIC FERVOR_STATIC)
endif()
add_library(fervor::fervor ALIAS fervor)

target_sources(fervor PRIVATE ${LOVE_SOURCES} ${FERVOR_SOURCES}
	PUBLIC FILE_SET HEADERS BASE_DIRS include FILES ${FERVOR_HEADERS})
target_compile_features(fervor PUBLIC cxx_std_17)
# Parts of Jolt are compiled here too, and have to give the same results.
if(NOT MSVC)
	file(GLOB PHYSICS3D_SOURCES CONFIGURE_DEPENDS src/fervor/physics3d/*.cpp)
	set_source_files_properties(${PHYSICS3D_SOURCES} PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
endif()
target_compile_definitions(fervor PRIVATE
	FERVOR_BUILD
	FERVOR_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
	FERVOR_VERSION_MINOR=${PROJECT_VERSION_MINOR}
	FERVOR_VERSION_PATCH=${PROJECT_VERSION_PATCH}
)
target_include_directories(fervor PRIVATE include src src/modules src/libraries src/libraries/box2d)
target_link_libraries(fervor PRIVATE $<BUILD_INTERFACE:fervor_libraries> $<BUILD_INTERFACE:fervor_deps>)
set_target_properties(fervor PROPERTIES
	VERSION ${PROJECT_VERSION}
	SOVERSION ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
	INSTALL_RPATH "$<IF:$<BOOL:${APPLE}>,@loader_path,$ORIGIN>"
)

if(WIN32)
	set_target_properties(fervor PROPERTIES DEBUG_POSTFIX d)
	target_link_libraries(fervor PRIVATE ws2_32 winmm dwmapi shell32)
	if(MSVC)
		target_compile_options(fervor PRIVATE /MP /utf-8)
	endif()
elseif(APPLE)
	target_link_libraries(fervor PRIVATE objc
		"-framework CoreFoundation" "-framework Metal" "-framework QuartzCore"
		$<IF:$<BOOL:${IOS}>,-framework\ UIKit,-framework\ AppKit>)
endif()
set_property(GLOBAL PROPERTY FERVOR_WEB_THREADS ${FERVOR_WEB_THREADS})
if(FERVOR_STEAMWORKS_DIR)
	fervor_copy_steam(fervor)
endif()
if(EMSCRIPTEN)
	fervor_web_options(fervor)
endif()
set_property(GLOBAL PROPERTY FERVOR_DLLS "$<TARGET_FILE:fervor>" "$<$<TARGET_EXISTS:OpenAL>:$<TARGET_FILE:OpenAL>>" ${FERVOR_STEAM_LIBRARY})

if(FERVOR_BUILD_EXAMPLES)
	add_subdirectory(examples)
endif()
if(FERVOR_BUILD_TESTS)
	enable_testing()
	add_subdirectory(testing)
endif()

include(cmake/Install.cmake)
