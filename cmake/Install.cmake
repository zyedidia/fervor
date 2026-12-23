# Installs the engine as a CMake package that games can use with
# find_package(fervor).
if(NOT FERVOR_SHARED AND NOT EMSCRIPTEN)
	return()
endif()

include(CMakePackageConfigHelpers)

set(FERVOR_PACKAGE_DIR ${CMAKE_INSTALL_LIBDIR}/cmake/fervor)

install(TARGETS fervor EXPORT fervor
	RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
	LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
	ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
	FILE_SET HEADERS DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
install(EXPORT fervor NAMESPACE fervor:: FILE fervorTargets.cmake DESTINATION ${FERVOR_PACKAGE_DIR})

if(FERVOR_SHARED)
	install(TARGETS OpenAL
		RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
		LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} NAMELINK_SKIP
		ARCHIVE EXCLUDE_FROM_ALL DESTINATION ${CMAKE_INSTALL_LIBDIR}
	)
	if(FERVOR_STEAM_LIBRARY)
		install(FILES "${FERVOR_STEAM_LIBRARY}" DESTINATION $<IF:$<BOOL:${WIN32}>,${CMAKE_INSTALL_BINDIR},${CMAKE_INSTALL_LIBDIR}>)
	endif()
else()
	# The static library has to contain its dependencies, so it is replaced by an
	# archive with everything in it.
	set(FERVOR_BUNDLE "${CMAKE_BINARY_DIR}/bundle/libfervor.a")
	set(BUNDLED_TARGETS fervor fervor_libraries SDL3-static freetype harfbuzz modplug-static
		theora-static vorbisfile-static vorbis-static ogg-static zlibstatic fervor_jolt)
	set(BUNDLE_SCRIPT "CREATE ${FERVOR_BUNDLE}\n")
	foreach(BUNDLED ${BUNDLED_TARGETS})
		string(APPEND BUNDLE_SCRIPT "ADDLIB $<TARGET_FILE:${BUNDLED}>\n")
	endforeach()
	string(APPEND BUNDLE_SCRIPT "SAVE\nEND\n")
	file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/bundle/script.mri" CONTENT "${BUNDLE_SCRIPT}")
	add_custom_command(OUTPUT "${FERVOR_BUNDLE}"
		COMMAND "${CMAKE_AR}" -M < "${CMAKE_BINARY_DIR}/bundle/script.mri"
		DEPENDS ${BUNDLED_TARGETS}
	)
	add_custom_target(fervor_bundle ALL DEPENDS "${FERVOR_BUNDLE}")
	# install(FILES) skips files with similar modification times.
	install(CODE "file(COPY_FILE \"${FERVOR_BUNDLE}\"
		\"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/libfervor.a\")")
endif()

configure_package_config_file(cmake/fervorConfig.cmake.in "${CMAKE_BINARY_DIR}/fervorConfig.cmake"
	INSTALL_DESTINATION ${FERVOR_PACKAGE_DIR} PATH_VARS CMAKE_INSTALL_BINDIR)
write_basic_package_version_file("${CMAKE_BINARY_DIR}/fervorConfigVersion.cmake" COMPATIBILITY SameMinorVersion)
install(FILES
	"${CMAKE_BINARY_DIR}/fervorConfig.cmake"
	"${CMAKE_BINARY_DIR}/fervorConfigVersion.cmake"
	cmake/FervorGame.cmake
	DESTINATION ${FERVOR_PACKAGE_DIR}
)
install(DIRECTORY cmake/web DESTINATION ${FERVOR_PACKAGE_DIR})
install(FILES license.txt DESTINATION ${CMAKE_INSTALL_DATADIR}/fervor)
