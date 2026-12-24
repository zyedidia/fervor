# The engine loads the Steamworks library at runtime. If FERVOR_STEAMWORKS_DIR is
# set, the library is copied next to the engine and installed with it.
set(FERVOR_STEAM_LIBRARY "")
if(NOT FERVOR_STEAMWORKS_DIR)
	return()
endif()

if(EMSCRIPTEN)
	message(FATAL_ERROR "Steam is not available on the web.")
elseif(WIN32)
	set(STEAM_PATH win64/steam_api64.dll)
elseif(APPLE)
	set(STEAM_PATH osx/libsteam_api.dylib)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
	set(STEAM_PATH linuxarm64/libsteam_api.so)
else()
	set(STEAM_PATH linux64/libsteam_api.so)
endif()

set(FERVOR_STEAM_LIBRARY "${FERVOR_STEAMWORKS_DIR}/redistributable_bin/${STEAM_PATH}")
if(NOT EXISTS "${FERVOR_STEAM_LIBRARY}")
	message(FATAL_ERROR "FERVOR_STEAMWORKS_DIR does not contain a Steamworks SDK for this platform.")
endif()

function(fervor_copy_steam TARGET)
	add_custom_command(TARGET ${TARGET} POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "${FERVOR_STEAM_LIBRARY}" "$<TARGET_FILE_DIR:${TARGET}>"
		VERBATIM
	)
endfunction()
