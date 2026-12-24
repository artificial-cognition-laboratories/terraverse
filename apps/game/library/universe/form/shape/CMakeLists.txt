# shape: which sixteenths of a node its material fills (sprint 44). Kept by
# map blocks, saved and sent with them; drawn, stood on and pointed at.
# Sees only library/platform/base (Irrlicht's types, a node's size, the exception a bad read throws).
include(LibraryBoundary)
add_library(shape STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/shape.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/melt.cpp)
target_include_directories(shape PUBLIC "${GAME_DIR}")
target_include_directories(shape SYSTEM PUBLIC $<TARGET_PROPERTY:IrrlichtMt::IrrlichtMt,INTERFACE_INCLUDE_DIRECTORIES>)
library_boundary(shape DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/universe/form/shape/" "library/platform/base/")

if(BUILD_UNITTESTS)
	library_test(shape LINK shape SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tests/shape.cpp)
endif()
