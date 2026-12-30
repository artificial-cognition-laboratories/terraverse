# arms: what weapons do, as numbers in and numbers out: a shot in flight, a blast's front, a gun's recoil and bloom, and where
# its moving parts are (sprint 208). Pure: the engine fires them, the figure holds them.
include(LibraryBoundary)

add_library(arms STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/ballistics.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/blast.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/bloom.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/recoil.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/works.cpp)
target_include_directories(arms PUBLIC "${GAME_DIR}")
target_include_directories(arms SYSTEM PUBLIC $<TARGET_PROPERTY:IrrlichtMt::IrrlichtMt,INTERFACE_INCLUDE_DIRECTORIES>)
library_boundary(arms DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/universe/arms/" "library/platform/base/")

if(BUILD_UNITTESTS)
	library_test(arms LINK arms SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tests/recoil.cpp ${CMAKE_CURRENT_SOURCE_DIR}/tests/works.cpp)
endif()
