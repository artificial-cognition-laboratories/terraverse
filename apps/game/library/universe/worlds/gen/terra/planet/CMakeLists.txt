# planet: the atlas laid out in the map. No engine dependencies: what it has to
# say (a mover reached a tile not paged in) goes to the Notice it's made with.
include(LibraryBoundary)
add_library(planet STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/atlas.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/atlas_cells.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/pager.cpp)
target_include_directories(planet PUBLIC "${GAME_DIR}")
target_link_libraries(planet PUBLIC terragen)
library_boundary(planet DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/universe/worlds/gen/terra/planet/" "library/universe/worlds/gen/terra/terragen/")

if(BUILD_UNITTESTS)
	library_test(planet LINK planet SOURCES
		${CMAKE_CURRENT_SOURCE_DIR}/tests/atlas.cpp
		${CMAKE_CURRENT_SOURCE_DIR}/tests/scale.cpp)
endif()
