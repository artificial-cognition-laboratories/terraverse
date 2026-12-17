# library_boundary(<target> DIR <folder> ALLOW <prefix>...): the library in <folder> may include, by "quoted path",
# only what starts with one of the prefixes (each a path from apps/game: "library/universe/entities/figure/"). Checked before
# <target> compiles, so reaching past the boundary (into src/, or a library it isn't given) fails the build, naming
# the file and line. Every library may include library/platform/error/ (the game's structured errors), so it's allowed
# without being listed. Angle-bracket includes are the standard library's and vendored libraries' own, and aren't checked.
# NAME <name>: one of several checks on a target, each a folder of it (a library's layers: terragen's planet/ never
# reaching its land/).
function(library_boundary target)
	cmake_parse_arguments(B "" "DIR;NAME" "ALLOW" ${ARGN})
	if(NOT B_NAME)
		set(B_NAME ${target})
	endif()
	file(GLOB_RECURSE files CONFIGURE_DEPENDS "${B_DIR}/*.h" "${B_DIR}/*.cpp")
	list(FILTER files EXCLUDE REGEX "/(tests|tools)/") # a library's tests and tools may reach further
	set(stamp "${CMAKE_CURRENT_BINARY_DIR}/${B_NAME}_boundary.stamp")
	string(REPLACE ";" "|" allow "${B_ALLOW};library/platform/error/")
	string(REPLACE ";" "|" listed "${files}")
	add_custom_command(
		OUTPUT "${stamp}"
		COMMAND ${CMAKE_COMMAND} "-DFILES=${listed}" "-DALLOW=${allow}" "-DNAME=${B_NAME}" "-DSTAMP=${stamp}"
			-P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/CheckBoundary.cmake"
		DEPENDS ${files} "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/CheckBoundary.cmake"
		COMMENT "Checking ${B_NAME}'s boundary"
		VERBATIM)
	add_custom_target(${B_NAME}_boundary DEPENDS "${stamp}")
	add_dependencies(${target} ${B_NAME}_boundary)
endfunction()
