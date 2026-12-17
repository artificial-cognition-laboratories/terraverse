# system: a planetary system (planning/sprint-35-system.md): the star, each
# body's causes and card, their orbits, the calendar and the sun. Takes a world
# code's share as a SystemSeed (terragen's WorldCode::system()); knows no land.
include(LibraryBoundary)
add_library(space_system STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/body.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/calendar.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/planet.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/star.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/sun.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/system.cpp)
target_include_directories(space_system PUBLIC "${GAME_DIR}")
target_link_libraries(space_system PUBLIC fixed error)
library_boundary(space_system DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/universe/space/system/" "library/platform/fixed/")
