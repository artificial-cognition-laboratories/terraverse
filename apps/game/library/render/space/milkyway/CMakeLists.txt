# milkyway: the galaxy's sky as the game and the planetarium draw it. Pure; no
# dependencies.
include(LibraryBoundary)
add_library(milkyway STATIC ${CMAKE_CURRENT_SOURCE_DIR}/src/milkyway.cpp)
target_include_directories(milkyway PUBLIC "${GAME_DIR}")
library_boundary(milkyway DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/render/space/milkyway/")

if(BUILD_UNITTESTS)
	library_test(milkyway LINK milkyway SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tests/milkyway.cpp)
endif()
