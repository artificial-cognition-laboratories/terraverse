# camera: where a shot's camera is at each moment (sprint 207). Pure: a track (places, a look, a lens, eased over its
# seconds) and a time in, a pose out. The client's film shoots with it. It sees the base types only.
include(LibraryBoundary)
add_library(camera STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/flown.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/path.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/trail.cpp)
target_include_directories(camera PUBLIC "${GAME_DIR}")
# the base types are Irrlicht's
target_include_directories(camera SYSTEM PUBLIC $<TARGET_PROPERTY:IrrlichtMt::IrrlichtMt,INTERFACE_INCLUDE_DIRECTORIES>)
library_boundary(camera DIR "${CMAKE_CURRENT_SOURCE_DIR}"
	ALLOW "library/render/camera/" "library/platform/base/")

if(BUILD_UNITTESTS)
	library_test(camera LINK camera SOURCES
		${CMAKE_CURRENT_SOURCE_DIR}/tests/flown.cpp)
endif()
