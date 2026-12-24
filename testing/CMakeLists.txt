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
