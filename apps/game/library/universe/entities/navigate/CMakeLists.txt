# navigate: how a mind's body gets about (sprint 209): what a block is to a body's feet (cell), what it's seen and
# remembers (memory, sight), a route over that (plan, far), and walking it with a player's own keys (walker, journey).
# Pure: ground in, keys out. No map, client, clock or thread, so a course is a test (tests/).
include(LibraryBoundary)

add_library(navigate STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/far.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/journey.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/memory.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/moves.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/plan.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/reader.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/sight.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/standing.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/walker.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/works.cpp)
target_include_directories(navigate PUBLIC "${GAME_DIR}")
target_include_directories(navigate SYSTEM PUBLIC $<TARGET_PROPERTY:IrrlichtMt::IrrlichtMt,INTERFACE_INCLUDE_DIRECTORIES>)
library_boundary(navigate DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/universe/entities/navigate/" "library/platform/base/")

if(BUILD_UNITTESTS)
	library_test(navigate LINK navigate SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tests/courses.cpp ${CMAKE_CURRENT_SOURCE_DIR}/tests/reader.cpp
		${CMAKE_CURRENT_SOURCE_DIR}/tests/sight.cpp ${CMAKE_CURRENT_SOURCE_DIR}/tests/far.cpp ${CMAKE_CURRENT_SOURCE_DIR}/tests/speed.cpp
		${CMAKE_CURRENT_SOURCE_DIR}/tests/works.cpp)
endif()
