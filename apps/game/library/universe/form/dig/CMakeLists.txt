# dig: the shovel (sprint 124): where a form goes, what of the box it takes and a swing's bite of
# it. The rules the server digs by and the client outlines by. Sees only library/platform/base.
include(LibraryBoundary)
add_library(dig STATIC ${CMAKE_CURRENT_SOURCE_DIR}/src/earthwork.cpp)
target_include_directories(dig PUBLIC "${GAME_DIR}")
target_include_directories(dig SYSTEM PUBLIC $<TARGET_PROPERTY:IrrlichtMt::IrrlichtMt,INTERFACE_INCLUDE_DIRECTORIES>)
library_boundary(dig DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/universe/form/dig/" "library/platform/base/")

if(BUILD_UNITTESTS)
	library_test(dig LINK dig SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tests/scoop.cpp)
endif()
