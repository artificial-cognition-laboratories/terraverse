# fluid: a fluid layer on a spinning sphere (weather). Depends on matter for
# what the air is made of and what condenses; nothing else from the engine.
include(LibraryBoundary)
add_library(fluid STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/circulation.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/events.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/layer.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/sample.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/save.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/storms.cpp)
target_include_directories(fluid PUBLIC "${GAME_DIR}")
target_link_libraries(fluid PUBLIC matter)
library_boundary(fluid DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/universe/worlds/sim/fluid/" "library/universe/matter/matter/")
