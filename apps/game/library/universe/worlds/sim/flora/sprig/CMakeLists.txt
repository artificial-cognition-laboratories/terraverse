# sprig: small plants as the world keeps them (sprint 113): which plant, not
# its blocks. Kept by map blocks beside their shapes and fills, saved and
# sent with them; grown and drawn by the client.
# Sees only library/platform/base.
include(LibraryBoundary)
add_library(sprig STATIC ${CMAKE_CURRENT_SOURCE_DIR}/src/sprig.cpp)
target_include_directories(sprig PUBLIC "${GAME_DIR}")
target_include_directories(sprig SYSTEM PUBLIC $<TARGET_PROPERTY:IrrlichtMt::IrrlichtMt,INTERFACE_INCLUDE_DIRECTORIES>)
library_boundary(sprig DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/universe/worlds/sim/flora/sprig/" "library/platform/base/")
