# sandbox: a tiny voxel piece of the universe for the wiki's demos, run with
# the game's own matter physics. Depends on matter and shape only.
include(LibraryBoundary)
add_library(sandbox STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/flow.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/physics.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/sandbox.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/pouring.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/world.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/wind.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/stage.cpp)
target_include_directories(sandbox PUBLIC "${GAME_DIR}")
target_link_libraries(sandbox PUBLIC matter shape)
library_boundary(sandbox DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/universe/matter/sandbox/" "library/universe/matter/matter/" "library/universe/form/shape/")

if(BUILD_UNITTESTS)
	library_test(sandbox LINK sandbox SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tests/sandbox.cpp)
	target_compile_definitions(sandbox_tests PRIVATE MATTER_DATA="${GAME_DIR}/assets/matter")
endif()
