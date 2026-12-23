# Third-party dependencies come from a pinned revision of LOVE's megasource so
# that every platform uses the same versions. FERVOR_MEGASOURCE_DIR can point to
# an existing checkout.
set(FERVOR_MEGASOURCE_DIR "" CACHE PATH "Existing megasource checkout")
if(FERVOR_MEGASOURCE_DIR)
	set(FETCHCONTENT_SOURCE_DIR_MEGASOURCE "${FERVOR_MEGASOURCE_DIR}")
endif()

include(FetchContent)
# The top-level megasource project also builds Lua, so SOURCE_SUBDIR names a
# directory without a CMakeLists.txt to only fetch the sources.
FetchContent_Declare(megasource
	URL https://github.com/love2d/megasource/archive/14937cda16712142223af85301d261153a35719b.tar.gz
	URL_HASH SHA256=0cfb88f5811a952111581172c471542ef77a1aee00358fb6405207dda849363b
	SOURCE_SUBDIR src
)
FetchContent_MakeAvailable(megasource)

set(CMAKE_POLICY_VERSION_MINIMUM 3.10)
set(SKIP_INSTALL_ALL TRUE)

function(fervor_add_dependency NAME DIR)
	add_subdirectory("${megasource_SOURCE_DIR}/libs/${DIR}" "${CMAKE_BINARY_DIR}/deps/${NAME}" EXCLUDE_FROM_ALL SYSTEM)
endfunction()

set(BUILD_SHARED_LIBS OFF)
# zlib writes a macro definition into the cache under this name.
set(ZLIB_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
fervor_add_dependency(zlib zlib-1.3.1)
# The shared and static targets have the same file name on some platforms.
set_target_properties(zlib PROPERTIES OUTPUT_NAME zlib-shared)
fervor_add_dependency(ogg libogg-1.3.2)
# These libraries are normally configured with autotools on Unix.
set(INCLUDE_INTTYPES_H 1)
set(INCLUDE_STDINT_H 1)
set(INCLUDE_SYS_TYPES_H 1)
foreach(BITS 16 32 64)
	set(SIZE${BITS} int${BITS}_t)
	set(USIZE${BITS} uint${BITS}_t)
endforeach()
configure_file("${megasource_SOURCE_DIR}/libs/libogg-1.3.2/include/ogg/config_types.h.in"
	"${CMAKE_BINARY_DIR}/deps/include/ogg/config_types.h" @ONLY)
target_include_directories(ogg-static PUBLIC "${CMAKE_BINARY_DIR}/deps/include")
set(OGG_LIBRARY ogg-static)
fervor_add_dependency(vorbis libvorbis-1.3.5)
fervor_add_dependency(theora libtheora-1.1.1)
fervor_add_dependency(modplug libmodplug-0.8.8.4)
set_target_properties(modplug-static PROPERTIES CXX_STANDARD 14)
if(NOT MSVC)
	target_compile_options(modplug-static PRIVATE -include stdint.h -w)
endif()
if(NOT WIN32 AND NOT APPLE)
	target_compile_definitions(modplug-static PRIVATE HAVE_SETENV HAVE_SINF)
endif()

set(FT_DISABLE_ZLIB ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BZIP2 ON CACHE BOOL "" FORCE)
set(FT_DISABLE_PNG ON CACHE BOOL "" FORCE)
set(FT_DISABLE_HARFBUZZ ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BROTLI ON CACHE BOOL "" FORCE)
fervor_add_dependency(freetype freetype)
set(HB_BUILD_SUBSET OFF CACHE BOOL "" FORCE)
fervor_add_dependency(harfbuzz harfbuzz)

set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL_DEPS_SHARED ON CACHE BOOL "" FORCE)
if(EMSCRIPTEN)
	set(SDL_PTHREADS ${FERVOR_WEB_THREADS} CACHE BOOL "" FORCE)
endif()
fervor_add_dependency(SDL3 SDL3)

# Jolt's own project sets compiler flags and CPU features for its programs, so the
# sources are compiled here instead. FERVOR_JOLT_DIR can point to an existing
# checkout.
set(FERVOR_JOLT_DIR "" CACHE PATH "Existing checkout of Jolt Physics")
if(FERVOR_JOLT_DIR)
	set(FETCHCONTENT_SOURCE_DIR_JOLT "${FERVOR_JOLT_DIR}")
endif()
# This is version 5.7.0.
FetchContent_Declare(jolt
	URL https://github.com/jrouwe/JoltPhysics/archive/cf16769bb0ede9c45d57d06068ff0689e9702f5c.tar.gz
	URL_HASH SHA256=4a6b3fed152fd0fa3d9a855f0e8ed06e74ecd5fa1021ae2e1fc3249c30d769bd
	SOURCE_SUBDIR Jolt
)
FetchContent_MakeAvailable(jolt)
file(GLOB_RECURSE JOLT_SOURCES "${jolt_SOURCE_DIR}/Jolt/*.cpp")
list(FILTER JOLT_SOURCES EXCLUDE REGEX "/Jolt/(Compute|Shaders)/")
add_library(fervor_jolt STATIC ${JOLT_SOURCES})
target_include_directories(fervor_jolt SYSTEM PUBLIC "${jolt_SOURCE_DIR}")
target_compile_definitions(fervor_jolt PUBLIC
	JPH_OBJECT_LAYER_BITS=64
	JPH_CROSS_PLATFORM_DETERMINISTIC
	$<$<CONFIG:Debug>:JPH_ENABLE_ASSERTS>
)
if(MSVC)
	target_compile_options(fervor_jolt PRIVATE /W0 /MP)
else()
	# Combining operations would change the results on some processors.
	target_compile_options(fervor_jolt PRIVATE -w -ffp-contract=off)
endif()

add_library(fervor_deps INTERFACE)
target_link_libraries(fervor_deps INTERFACE
	SDL3-static
	freetype
	harfbuzz
	modplug-static
	theora-static
	vorbisfile-static
	vorbis-static
	ogg-static
	zlibstatic
	fervor_jolt
)

if(EMSCRIPTEN)
	# Emscripten provides its own OpenAL implementation.
	target_link_options(fervor_deps INTERFACE -lopenal)
	target_include_directories(fervor_deps INTERFACE "${EMSCRIPTEN_SYSROOT}/include/AL")
else()
	# OpenAL Soft is LGPL, so it is always a shared library that ships next to
	# the engine.
	set(LIBTYPE SHARED CACHE STRING "" FORCE)
	foreach(OPT UTILS EXAMPLES INSTALL INSTALL_CONFIG INSTALL_HRTF_DATA INSTALL_AMBDEC_PRESETS INSTALL_EXAMPLES INSTALL_UTILS)
		set(ALSOFT_${OPT} OFF CACHE BOOL "" FORCE)
	endforeach()
	set(ALSOFT_NO_CONFIG_UTIL ON CACHE BOOL "" FORCE)
	fervor_add_dependency(openal openal-soft)
	target_link_libraries(fervor_deps INTERFACE OpenAL)
endif()
unset(BUILD_SHARED_LIBS)
