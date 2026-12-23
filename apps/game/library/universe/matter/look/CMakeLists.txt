# look: what a material looks like, painted from what it's made of (sprint 192). Pure: a material (minerals
# by share, grain, fabric, inclusions) and a seed in, a tile out; the tables read from assets/matter. It sees
# matter (substances, rocks) and errors.
include(LibraryBoundary)
add_library(look STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/bake.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalogue.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/covers.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/fabrics.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/inclusions.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/matrix.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/names.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/paint.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/pebbles.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/png.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/veins.cpp)
target_include_directories(look PUBLIC "${GAME_DIR}")
target_include_directories(look SYSTEM PUBLIC ${JSON_INCLUDE_DIR})
target_link_libraries(look PUBLIC matter error ${JSON_LIBRARY})
library_boundary(look DIR "${CMAKE_CURRENT_SOURCE_DIR}"
	ALLOW "library/universe/matter/look/" "library/universe/matter/matter/" "library/platform/error/")

if(BUILD_UNITTESTS)
	library_test(look LINK look SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tests/look.cpp)
	target_compile_definitions(look_tests PRIVATE MATTER_DATA="${GAME_DIR}/assets/matter")
	# the sheet: every material painted, to a PNG (look_sheet <out.png> [size] [seed])
	add_executable(look_sheet ${CMAKE_CURRENT_SOURCE_DIR}/tools/sheet.cpp)
	target_link_libraries(look_sheet PRIVATE look)
	target_compile_definitions(look_sheet PRIVATE MATTER_DATA="${GAME_DIR}/assets/matter")
	# the covers: each over a material, top and side (look_covers <out.png> [material])
	add_executable(look_covers ${CMAKE_CURRENT_SOURCE_DIR}/tools/covers.cpp)
	target_link_libraries(look_covers PRIVATE look)
	target_compile_definitions(look_covers PRIVATE MATTER_DATA="${GAME_DIR}/assets/matter")
endif()
