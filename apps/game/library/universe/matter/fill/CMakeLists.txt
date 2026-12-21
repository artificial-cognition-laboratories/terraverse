# fill: liquid in a node's open space (sprint 81). Kept by map blocks beside
# their cut nodes' shapes, saved and sent with them; run by the world's
# matter, drawn by the client's liquid layer.
# Sees only library/platform/base and shape.
include(LibraryBoundary)
add_library(fill STATIC ${CMAKE_CURRENT_SOURCE_DIR}/src/fill.cpp)
target_include_directories(fill PUBLIC "${GAME_DIR}")
target_include_directories(fill SYSTEM PUBLIC $<TARGET_PROPERTY:IrrlichtMt::IrrlichtMt,INTERFACE_INCLUDE_DIRECTORIES>)
target_link_libraries(fill PUBLIC shape)
library_boundary(fill DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/universe/matter/fill/" "library/platform/base/" "library/universe/form/shape/")
