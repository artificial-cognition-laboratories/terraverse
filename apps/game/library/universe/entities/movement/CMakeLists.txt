# movement: how a body moves under its own power (sprint 130): walking, its stances, reaching for and climbing
# what's around it (mover, walk, reach), and its limbs as bodies in the physics world. It decides; library/universe/entities/figure
# shows what it decided. It sees itself, the figure, library/platform/base and the physics world (library/universe/physics), nothing
# of the engine's; the client's body, the server's player and the wiki's Movement scenes all link it.
include(LibraryBoundary)

add_library(movement STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/actor.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/ladder.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/limbs.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/mover.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/reach.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/walk.cpp)
target_include_directories(movement PUBLIC "${GAME_DIR}")
target_include_directories(movement SYSTEM PUBLIC $<TARGET_PROPERTY:IrrlichtMt::IrrlichtMt,INTERFACE_INCLUDE_DIRECTORIES>)
target_link_libraries(movement PUBLIC figure)
library_boundary(movement DIR "${CMAKE_CURRENT_SOURCE_DIR}"
	ALLOW "library/universe/entities/movement/" "library/universe/entities/figure/" "library/platform/base/" "library/universe/physics/")
