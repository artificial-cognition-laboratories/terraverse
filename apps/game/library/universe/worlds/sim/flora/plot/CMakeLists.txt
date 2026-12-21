# plot: a ground node's spots (sprint 171): the quarter grid's sixteen places
# a plant stands, each which plant and when it was sown. Kept by map blocks
# beside their sprigs, saved and sent with them; drawn in the block's mesh.
# Sees only library/platform/base.
include(LibraryBoundary)
add_library(plot STATIC ${CMAKE_CURRENT_SOURCE_DIR}/src/plot.cpp)
target_include_directories(plot PUBLIC "${GAME_DIR}")
target_include_directories(plot SYSTEM PUBLIC $<TARGET_PROPERTY:IrrlichtMt::IrrlichtMt,INTERFACE_INCLUDE_DIRECTORIES>)
library_boundary(plot DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/universe/worlds/sim/flora/plot/" "library/platform/base/")
