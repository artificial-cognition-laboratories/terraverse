# voxels: a hand-sized thing at the world's finest grain (sprint 132): sixteenth-metre cells,
# each empty or a colour. terra makes it from a mod's shape, the item's definition carries it,
# and the client draws its faces in the hand. Pure: it sees only itself and library/base.
include(LibraryBoundary)

add_library(voxels STATIC ${CMAKE_CURRENT_SOURCE_DIR}/src/voxels.cpp)
target_include_directories(voxels PUBLIC "${GAME_DIR}")
target_include_directories(voxels SYSTEM PUBLIC $<TARGET_PROPERTY:IrrlichtMt::IrrlichtMt,INTERFACE_INCLUDE_DIRECTORIES>)
library_boundary(voxels DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/universe/form/voxels/" "library/platform/base/")

if(BUILD_UNITTESTS)
	library_test(voxels LINK voxels SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tests/voxels.cpp)
endif()
