# herbgen: the small plants of the quarter grid painted from their genes (README.md). Pure: a herb and a stage in,
# a pixel sprite out; herbs.json read and written, and baked into the crop table. It sees errors.
include(LibraryBoundary)
add_library(herbgen STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/bake.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/canvas.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/habits.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/life.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/odd.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/sward.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/parts.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/png.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/table.cpp)
target_include_directories(herbgen PUBLIC "${GAME_DIR}")
target_include_directories(herbgen SYSTEM PUBLIC ${JSON_INCLUDE_DIR})
target_link_libraries(herbgen PUBLIC error ${JSON_LIBRARY})
library_boundary(herbgen DIR "${CMAKE_CURRENT_SOURCE_DIR}"
	ALLOW "library/universe/worlds/gen/flora/herbgen/" "library/platform/error/")

if(BUILD_UNITTESTS)
	library_test(herbgen LINK herbgen SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tests/herbgen.cpp)
	target_compile_definitions(herbgen_tests PRIVATE HERBS_JSON="${GAME_DIR}/assets/world/herbs.json")
	# the sheet: every herb's stages and pictures side by side, to a PNG (herbgen_sheet <herbs.json> <out.png> [scale] [id…])
	add_executable(herbgen_sheet ${CMAKE_CURRENT_SOURCE_DIR}/tools/sheet.cpp)
	target_link_libraries(herbgen_sheet PRIVATE herbgen)
	# the bake: herbs.json into crops.json and the sprites' PNGs (herbgen_bake <herbs.json> <crops.json> <textures dir>)
	add_executable(herbgen_bake ${CMAKE_CURRENT_SOURCE_DIR}/tools/bake.cpp)
	target_link_libraries(herbgen_bake PRIVATE herbgen)
endif()
