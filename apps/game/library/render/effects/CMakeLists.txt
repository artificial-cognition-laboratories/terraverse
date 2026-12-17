# effects: effects made of voxels (sprint 183), as data and a step. Pure: an effect's definition read from JSON,
# played at a place from a seed, its voxels thrown, pushed, bounced and aged on the CPU, gathered to draw. The
# client's render/effects draws them. It sees the base types and errors.
include(LibraryBoundary)
add_library(effects STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/bake.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/effects.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/playing.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/pool.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/read.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/write.cpp)
target_include_directories(effects PUBLIC "${GAME_DIR}")
# the base types are Irrlicht's
target_include_directories(effects SYSTEM PUBLIC $<TARGET_PROPERTY:IrrlichtMt::IrrlichtMt,INTERFACE_INCLUDE_DIRECTORIES>)
target_include_directories(effects SYSTEM PUBLIC ${JSON_INCLUDE_DIR})
target_link_libraries(effects PUBLIC error ${JSON_LIBRARY})
library_boundary(effects DIR "${CMAKE_CURRENT_SOURCE_DIR}"
	ALLOW "library/render/effects/" "library/platform/base/" "library/platform/error/")

if(BUILD_UNITTESTS)
	library_test(effects LINK effects SOURCES
		${CMAKE_CURRENT_SOURCE_DIR}/tests/read.cpp
		${CMAKE_CURRENT_SOURCE_DIR}/tests/play.cpp)
	target_compile_definitions(effects_tests PRIVATE EFFECTS_LAB="${CMAKE_CURRENT_SOURCE_DIR}/lab/effects.json")
endif()
