# Libraries vendored by LOVE in src/libraries.
set(LIB "${CMAKE_CURRENT_SOURCE_DIR}/src/libraries")

file(GLOB_RECURSE FERVOR_LIBRARY_SOURCES CONFIGURE_DEPENDS
	${LIB}/box2d/*.cpp
	${LIB}/ddsparse/*.cpp
	${LIB}/glad/*.cpp
	${LIB}/glslang/*.cpp
	${LIB}/lodepng/*.cpp
	${LIB}/lz4/*.c
	${LIB}/noise1234/*.cpp
	${LIB}/physfs/*.c
	${LIB}/physfs/*.cpp
	${LIB}/spirv_cross/*.cpp
	${LIB}/Wuff/*.c
	${LIB}/xxHash/*.c
)
list(FILTER FERVOR_LIBRARY_SOURCES EXCLUDE REGEX "/OSDependent/")
if(WIN32)
	list(APPEND FERVOR_LIBRARY_SOURCES ${LIB}/glslang/glslang/OSDependent/Windows/ossource.cpp)
else()
	list(APPEND FERVOR_LIBRARY_SOURCES ${LIB}/glslang/glslang/OSDependent/Unix/ossource.cpp)
endif()
if(APPLE)
	list(APPEND FERVOR_LIBRARY_SOURCES ${LIB}/physfs/physfs_platform_apple.m)
endif()

if(NOT EMSCRIPTEN)
	file(GLOB ENET_SOURCES CONFIGURE_DEPENDS ${LIB}/enet/libenet/*.c)
	list(APPEND FERVOR_LIBRARY_SOURCES ${ENET_SOURCES})
	if(NOT WIN32)
		set_source_files_properties(${ENET_SOURCES} PROPERTIES COMPILE_DEFINITIONS
			"HAS_FCNTL;HAS_GETADDRINFO;HAS_GETNAMEINFO;HAS_INET_NTOP;HAS_INET_PTON;HAS_MSGHDR_FLAGS;HAS_POLL;HAS_SOCKLEN_T")
	endif()
endif()

add_library(fervor_libraries STATIC ${FERVOR_LIBRARY_SOURCES})
target_include_directories(fervor_libraries PUBLIC include src src/libraries src/libraries/enet/libenet/include)
target_compile_definitions(fervor_libraries PRIVATE FERVOR_BUILD $<$<NOT:$<BOOL:${FERVOR_SHARED}>>:FERVOR_STATIC>)
if(MSVC)
	target_compile_options(fervor_libraries PRIVATE /W0 /MP)
else()
	target_compile_options(fervor_libraries PRIVATE -w)
endif()
if(APPLE)
	target_link_libraries(fervor_libraries PUBLIC "-framework IOKit" "-framework Foundation")
endif()
