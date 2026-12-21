# flora: plants grown from where they stand (README.md). No engine
# dependencies, as terragen (whose fixed point it's written in): the wiki,
# the unit tests and the generator call it through flora.h.
include(LibraryBoundary)
add_library(floragen STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/common/colour.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/genes/genes.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/genes/species.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/genes/presets.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/genes/lineages.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/site/site.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/leaf/leaf.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/fruit/fruit.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/grow/grow.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/cover/cover.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/derive/voxels.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/derive/beams.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/derive/mesh.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/derive/shell.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/derive/shade.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/derive/paint.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/derive/fruits.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/derive/bones.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/derive/tuft.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/bend/bend.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/forest/forest.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/forest/forests.cpp)
target_include_directories(floragen PUBLIC "${GAME_DIR}")
target_link_libraries(floragen PUBLIC fixed error)
library_boundary(floragen DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/universe/worlds/gen/flora/floragen/" "library/platform/fixed/")

if(BUILD_UNITTESTS)
	library_test(floragen LINK floragen SOURCES
		${CMAKE_CURRENT_SOURCE_DIR}/tests/foot.cpp
		${CMAKE_CURRENT_SOURCE_DIR}/tests/paint.cpp
		${CMAKE_CURRENT_SOURCE_DIR}/tests/shade.cpp
		${CMAKE_CURRENT_SOURCE_DIR}/tests/bench_mesh.cpp)
endif()
