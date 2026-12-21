# The game's benchmarks (README.md): engine/'s and library/'s are built into terraverse-bench, which links the engine
# alone; client/'s into the game binary (--run-game-tests). Found by name (bench_*.cpp). No ctests: a benchmark is
# run by `bun perf` (run.ts), never in a test run.

set(bench_world_SRCS ${CMAKE_CURRENT_SOURCE_DIR}/main.cpp ${CMAKE_CURRENT_SOURCE_DIR}/perf.cpp)
set(bench_game_SRCS ${CMAKE_CURRENT_SOURCE_DIR}/perf.cpp)
foreach(tier engine library client)
	file(GLOB_RECURSE found CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${tier}/bench_*.cpp")
	list(SORT found)
	if(tier STREQUAL "client")
		list(APPEND bench_game_SRCS ${found})
	else()
		foreach(src ${found})
			file(READ ${src} text)
			file(RELATIVE_PATH rel "${GAME_DIR}" ${src})
			if(text MATCHES "#include \"(src/(client|server)/|library/render/)")
				message(FATAL_ERROR "${rel}: a ${tier} benchmark including the server, the client or what draws: it belongs in tests/benchmarks/client")
			endif()
		endforeach()
		list(APPEND bench_world_SRCS ${found})
	endif()
endforeach()

set(bench_world_SRCS ${bench_world_SRCS} PARENT_SCOPE)
set(bench_game_SRCS ${bench_game_SRCS} PARENT_SCOPE)
