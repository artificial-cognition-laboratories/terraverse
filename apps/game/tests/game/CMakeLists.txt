# The game's tests (tests/game): doctest cases against a TestWorld (the engine's world alone) or a
# TestGame (a real server), on a world a test describes. A TestWorld's are their own binary, linking the engine alone
# (terraverse-world: src/CMakeLists.txt); a TestGame's are built into the game, as its unit modules are, and run by
# `terraverse --run-game-tests`, each test file its own ctest (labelled `game`) and its own process, as a TestGame
# needs while the server reads g_settings.

set(game_test_FILES
	${CMAKE_CURRENT_SOURCE_DIR}/server.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/official.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/creatures.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/magic.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/arms.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/machine_seam.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/fell.cpp
)

set(game_test_SRCS
	${CMAKE_CURRENT_SOURCE_DIR}/game.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/land.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/atlas.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/world.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/run.cpp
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

# The world's own: one binary, the engine alone (each case a world of its own, one after another)
add_test(NAME game.world COMMAND "${REPO_DIR}/.output/bin/terraverse-world")
set_tests_properties(game.world PROPERTIES LABELS "game")

# The client's doctest cases, built into the game with its unit modules (tests/unit)
foreach(file test_clientactiveobjectmgr.cpp)
	get_filename_component(stem ${file} NAME_WE)
	add_test(NAME game.${stem}
		COMMAND "${REPO_DIR}/.output/bin/terraverse" --config /dev/null --run-game-tests --source-file=*${file})
	set_tests_properties(game.${stem} PROPERTIES LABELS "game")
endforeach()
