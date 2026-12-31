# The game's tests (tests/game): doctest cases against a TestWorld (the engine's world alone) or a
# TestGame (a real server), on a world a test describes. A TestWorld's are their own binary, linking the engine alone
# (terraverse-world: src/CMakeLists.txt); a TestGame's are built into the game, as its unit modules are, and run by
# `terraverse --run-game-tests`, each test file its own ctest (labelled `game`) and its own process, as a TestGame
# needs while the server reads g_settings.

set(game_test_FILES
	${CMAKE_CURRENT_SOURCE_DIR}/server.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/official.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/crafting.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/armour.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/melee.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/furnishing.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/firing.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/creatures.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/magic.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/arms.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/machine_seam.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/fell.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/vehicle.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/aircraft.cpp
)

set(game_test_SRCS
	${CMAKE_CURRENT_SOURCE_DIR}/game.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/land.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/atlas.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/world.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/run.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/mods.cpp # (no ctest: skipped unless asked, by tests/checks/mods/check.sh)
	${CMAKE_CURRENT_SOURCE_DIR}/pass.cpp # (no ctest: a measure, by tests/checks/pass.sh)
	${CMAKE_CURRENT_SOURCE_DIR}/holdout.cpp # (no ctest: skipped unless asked, by tests/checks/holdout.sh)
	${CMAKE_CURRENT_SOURCE_DIR}/delve.cpp # (no ctest: skipped unless asked, by tests/checks/delve.sh)
	${CMAKE_CURRENT_SOURCE_DIR}/ways.cpp # (no ctest: skipped unless asked, by tests/checks/body.sh)
	${CMAKE_CURRENT_SOURCE_DIR}/deeds.cpp # (as ways.cpp)
	${CMAKE_CURRENT_SOURCE_DIR}/worn.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/played.cpp
	${game_test_FILES}
	PARENT_SCOPE)

foreach(src ${game_test_FILES})
	get_filename_component(file ${src} NAME)
	get_filename_component(stem ${src} NAME_WE)
	# (no config but the engine's defaults: a test can't depend on whoever runs it)
	add_test(NAME game.${stem}
		COMMAND "${REPO_DIR}/.output/bin/terraverse" --config /dev/null --run-game-tests --source-file=*${file})
	set_tests_properties(game.${stem} PROPERTIES LABELS "game")
endforeach()

# The world's own: one binary, the engine alone (src/CMakeLists.txt's terraverse-world), a ctest a test file, side by
# side; and the engine's own doctest cases built into it (everything not in tests/game)
set(world_test_STEMS clock matter shapes players placing building timber plane interact atlas_world atlas_window seams terragen far land_order herbs tools wayfinding)
set(world_test_SRCS
	${CMAKE_CURRENT_SOURCE_DIR}/world_main.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/world.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/land.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/atlas.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/walked.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/flight.cpp) # (no ctest: a measure, by tests/checks/perf-flight.sh)
foreach(stem ${world_test_STEMS})
	list(APPEND world_test_SRCS ${CMAKE_CURRENT_SOURCE_DIR}/${stem}.cpp)
	add_test(NAME game.world.${stem} COMMAND "${REPO_DIR}/.output/bin/terraverse-world" --source-file=*tests/game/${stem}.cpp)
	set_tests_properties(game.world.${stem} PROPERTIES LABELS "game")
endforeach()
set(world_test_SRCS ${world_test_SRCS} PARENT_SCOPE)
# (the engine's own tests are tests/unit/engine's ctests, unit.<stem>)

