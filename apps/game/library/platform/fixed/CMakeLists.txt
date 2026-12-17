# fixed: the fixed-point numbers everything that decides a world is worked in
# (terragen, the system model): the same on every machine. No dependencies.
include(LibraryBoundary)
add_library(fixed STATIC ${CMAKE_CURRENT_SOURCE_DIR}/src/fixed.cpp)
target_include_directories(fixed PUBLIC "${GAME_DIR}")
library_boundary(fixed DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/platform/fixed/")
