# The policies of the project that includes this file could be older.
cmake_policy(PUSH)
cmake_policy(VERSION 3.25)

# Adds the options that both the engine and games need on the web.
function(fervor_web_options TARGET)
	target_compile_options(${TARGET} PUBLIC -fwasm-exceptions)
	target_link_options(${TARGET} PUBLIC
		-fwasm-exceptions
		-sMIN_WEBGL_VERSION=2
		-sMAX_WEBGL_VERSION=2
		-sGL_ENABLE_GET_PROC_ADDRESS
		-sALLOW_MEMORY_GROWTH
		-sSTACK_SIZE=1MB
		-lidbfs.js
		-lopenal
		-lwebsocket.js
	)
	get_property(FERVOR_WEB_THREADS GLOBAL PROPERTY FERVOR_WEB_THREADS)
	if(FERVOR_WEB_THREADS)
		target_compile_options(${TARGET} PUBLIC -pthread)
		target_link_options(${TARGET} PUBLIC -pthread -sPTHREAD_POOL_SIZE=4)
	endif()
endfunction()

# Adds an executable for a game.
#
#   fervor_add_game(<name> SOURCES <files>... [ASSETS <directory>] [CONSOLE])
#
# The assets are copied next to the executable, or packaged into the web page.
# Games do not have a console window on Windows unless CONSOLE is given.
function(fervor_add_game NAME)
	cmake_parse_arguments(ARG "CONSOLE" "ASSETS" "SOURCES" ${ARGN})
	add_executable(${NAME} ${ARG_SOURCES})
	target_link_libraries(${NAME} PRIVATE fervor::fervor)
	set_target_properties(${NAME} PROPERTIES
		RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/${NAME}"
		INSTALL_RPATH "$<IF:$<BOOL:${APPLE}>,@loader_path,$ORIGIN>"
	)
	if(ARG_ASSETS)
		get_filename_component(ARG_ASSETS "${ARG_ASSETS}" ABSOLUTE)
	endif()

	if(EMSCRIPTEN)
		set_target_properties(${NAME} PROPERTIES
			OUTPUT_NAME index
			SUFFIX .html
			LINK_DEPENDS "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/web/shell.html;${CMAKE_CURRENT_FUNCTION_LIST_DIR}/web/pre.js"
		)
		target_link_options(${NAME} PRIVATE
			--shell-file "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/web/shell.html"
			--pre-js "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/web/pre.js"
		)
		if(ARG_ASSETS)
			target_link_options(${NAME} PRIVATE "SHELL:--preload-file ${ARG_ASSETS}@/assets")
			file(GLOB_RECURSE ASSET_FILES CONFIGURE_DEPENDS "${ARG_ASSETS}/*")
			set_property(TARGET ${NAME} APPEND PROPERTY LINK_DEPENDS ${ASSET_FILES})
		endif()
		return()
	endif()

	if(ARG_ASSETS)
		add_custom_target(${NAME}_assets
			COMMAND ${CMAKE_COMMAND} -E copy_directory "${ARG_ASSETS}" "$<TARGET_FILE_DIR:${NAME}>/assets"
			VERBATIM
		)
		add_dependencies(${NAME} ${NAME}_assets)
	endif()
	if(WIN32)
		if(NOT ARG_CONSOLE)
			set_target_properties(${NAME} PROPERTIES WIN32_EXECUTABLE ON)
			if(MSVC)
				target_link_options(${NAME} PRIVATE /ENTRY:mainCRTStartup)
			endif()
		endif()
		fervor_copy_dlls(${NAME})
	endif()
endfunction()

# Copies the DLLs of the engine next to an executable.
function(fervor_copy_dlls NAME)
	get_property(FERVOR_DLLS GLOBAL PROPERTY FERVOR_DLLS)
	add_custom_command(TARGET ${NAME} POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E copy_if_different ${FERVOR_DLLS} "$<TARGET_FILE_DIR:${NAME}>"
		COMMAND_EXPAND_LISTS VERBATIM
	)
endfunction()

cmake_policy(POP)
