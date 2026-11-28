# library_boundary(<target> DIR <folder> ALLOW <prefix>...): the library in <folder> may include, by "quoted path",
# only what starts with one of the prefixes (each a path from apps/game: "library/figure/"). Checked before
# <target> compiles, so reaching past the boundary (into src/, or a library it isn't given) fails the build, naming
# the file and line. Angle-bracket includes are the standard library's and vendored libraries' own, and aren't checked.
function(library_boundary target)
	cmake_parse_arguments(B "" "DIR" "ALLOW" ${ARGN})
	file(GLOB_RECURSE files CONFIGURE_DEPENDS "${B_DIR}/*.h" "${B_DIR}/*.cpp")
	list(FILTER files EXCLUDE REGEX "/(tests|tools)/") # a library's tests and tools may reach further
	set(stamp "${CMAKE_CURRENT_BINARY_DIR}/${target}_boundary.stamp")
	string(REPLACE ";" "|" allow "${B_ALLOW}")
	string(REPLACE ";" "|" listed "${files}")
	add_custom_command(
		OUTPUT "${stamp}"
		COMMAND ${CMAKE_COMMAND} "-DFILES=${listed}" "-DALLOW=${allow}" "-DNAME=${target}" "-DSTAMP=${stamp}"
			-P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/CheckBoundary.cmake"
		DEPENDS ${files} "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/CheckBoundary.cmake"
		COMMENT "Checking ${target}'s boundary"
		VERBATIM)
	add_custom_target(${target}_boundary DEPENDS "${stamp}")
	add_dependencies(${target} ${target}_boundary)
endfunction()
