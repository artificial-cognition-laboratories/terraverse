# The engine's unit tests (doctest), laid out as src/ is: engine/, server/ and client/, each by phase (build, runtime,
# platform; app, views, world, render). The folder decides the binary: engine/'s are built into terraverse-world,
# which links the engine alone, server/'s and client/'s into the game binary (--run-game-tests). Each file is a ctest,
# unit.<stem>, labelled unit and its tier (unit-engine, unit-server, unit-client). A file is found by its name
# (test_*.cpp, bench_*.cpp: a bench's timings skipped unless asked), so a new one needs no line here.
# The helpers they share sit at this folder's top.

set(unit_world_SRCS ${CMAKE_CURRENT_SOURCE_DIR}/defs.cpp)
set(unit_game_SRCS ${CMAKE_CURRENT_SOURCE_DIR}/defs.cpp ${CMAKE_CURRENT_SOURCE_DIR}/mesh_compare.cpp)

# no settings file: the platform's empty file (Windows has no /dev/null, and test_online reads it)
if(WIN32)
	set(NO_CONFIG NUL)
else()
	set(NO_CONFIG /dev/null)
endif()
foreach(tier engine server client)
	file(GLOB_RECURSE found CONFIGURE_DEPENDS
		"${CMAKE_CURRENT_SOURCE_DIR}/${tier}/test_*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/${tier}/bench_*.cpp")
	list(SORT found)
	foreach(src ${found})
		set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${src})
		file(READ ${src} text)
		get_filename_component(stem ${src} NAME_WE)
		file(RELATIVE_PATH rel "${GAME_DIR}" ${src})
		if(NOT text MATCHES "TEST_CASE\\(")
			message(FATAL_ERROR "${rel}: a unit test file with no doctest TEST_CASE")
		endif()
		if(tier STREQUAL "engine")
			# (an engine test sees only the engine, as src/engine does: what reaches further is its tier's)
			if(text MATCHES "#include \"(src/(client|server)/|library/render/|tests/game/game\\.h|tests/unit/(mesh_compare|mock_server)\\.h)")
				message(FATAL_ERROR "${rel}: an engine test including the server, the client or what draws: it belongs in tests/unit/server or tests/unit/client")
			endif()
			list(APPEND unit_world_SRCS ${src})
			add_test(NAME unit.${stem} COMMAND "${REPO_DIR}/.output/bin/terraverse-world" --source-file=*${rel})
		else()
			list(APPEND unit_game_SRCS ${src})
			add_test(NAME unit.${stem} COMMAND "${REPO_DIR}/.output/bin/terraverse" --config ${NO_CONFIG} --run-game-tests --source-file=*${rel})
		endif()
		set_tests_properties(unit.${stem} PROPERTIES LABELS "unit;unit-${tier}")
	endforeach()
endforeach()

set(unit_world_SRCS ${unit_world_SRCS} PARENT_SCOPE)
set(unit_game_SRCS ${unit_game_SRCS} PARENT_SCOPE)
