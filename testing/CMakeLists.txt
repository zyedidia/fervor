file(GLOB TEST_SOURCES CONFIGURE_DEPENDS *.cpp)
fervor_add_game(fervor_tests SOURCES ${TEST_SOURCES} ASSETS assets CONSOLE)

# Every module is a separate test so that they can run in parallel.
set(TEST_GROUPS core math data filesystem image font sound audio audio3d video system
	timer thread event input window physics physics3d graphics network steam)
foreach(GROUP ${TEST_GROUPS})
	add_test(NAME ${GROUP} COMMAND fervor_tests ${GROUP})
	set_tests_properties(${GROUP} PROPERTIES TIMEOUT 300)
endforeach()
# The clipboard is shared between processes.
set_tests_properties(system PROPERTIES RUN_SERIAL ON)

# Running several games in a row requires a blocking main loop.
if(NOT EMSCRIPTEN)
	add_executable(fervor_run_test run/run.cpp)
	target_link_libraries(fervor_run_test PRIVATE fervor::fervor)
	if(WIN32)
		fervor_copy_dlls(fervor_run_test)
	endif()
	add_test(NAME run COMMAND fervor_run_test)
	set_tests_properties(run PROPERTIES TIMEOUT 300)
endif()

# The library of Steam would be found before the one that replaces it here. It can
# remain next to the engine after FERVOR_STEAMWORKS_DIR is cleared.
file(GLOB STEAM_LIBRARIES "${PROJECT_BINARY_DIR}/*steam_api*" "${PROJECT_BINARY_DIR}/*/*steam_api*")
if(NOT EMSCRIPTEN AND FERVOR_SHARED AND NOT FERVOR_STEAMWORKS_DIR AND NOT STEAM_LIBRARIES)
	add_library(fervor_steam_stub SHARED steam/stub.cpp)
	target_compile_definitions(fervor_steam_stub PRIVATE STUB_BUILD)
	add_executable(fervor_steam_test steam/main.cpp)
	target_link_libraries(fervor_steam_test PRIVATE fervor::fervor fervor_steam_stub)
	foreach(TARGET fervor_steam_stub fervor_steam_test)
		target_include_directories(${TARGET} PRIVATE ../src)
		set_target_properties(${TARGET} PROPERTIES
			RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/steam/$<CONFIG>"
			LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/steam/$<CONFIG>"
		)
	endforeach()
	set_target_properties(fervor_steam_stub PROPERTIES
		OUTPUT_NAME $<IF:$<BOOL:${WIN32}>,steam_api64,steam_api>
		DEBUG_POSTFIX ""
	)
	if(WIN32)
		fervor_copy_dlls(fervor_steam_test)
	endif()
	add_test(NAME steam_stub COMMAND fervor_steam_test)
	set_tests_properties(steam_stub PROPERTIES TIMEOUT 60)
endif()
