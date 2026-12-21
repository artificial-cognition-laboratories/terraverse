# sward: the grass a node of ground keeps (sprint 170): which grass, how tall
# and thick, what's been done to it. Kept by map blocks beside their sprigs,
# saved and sent with them; drawn by the client as tufts.
# Sees only library/platform/base.
include(LibraryBoundary)
add_library(sward STATIC ${CMAKE_CURRENT_SOURCE_DIR}/src/sward.cpp)
target_include_directories(sward PUBLIC "${GAME_DIR}")
target_include_directories(sward SYSTEM PUBLIC $<TARGET_PROPERTY:IrrlichtMt::IrrlichtMt,INTERFACE_INCLUDE_DIRECTORIES>)
library_boundary(sward DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/universe/worlds/sim/flora/sward/" "library/platform/base/")
