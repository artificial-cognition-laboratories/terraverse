# rivers: the planet's rivers as the weather fills them (sprint 115): rain
# run off the ground and routed down terragen's drainage. No engine dependencies.
include(LibraryBoundary)
add_library(rivers STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/rivers.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/basin.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/field.cpp)
target_include_directories(rivers PUBLIC "${GAME_DIR}")
target_link_libraries(rivers PUBLIC terragen weather)
library_boundary(rivers DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/universe/worlds/gen/terra/rivers/" "library/universe/worlds/gen/terra/terragen/" "library/universe/worlds/sim/weather/")

if(BUILD_UNITTESTS)
	library_test(rivers LINK rivers SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tests/rivers.cpp)
	target_compile_definitions(rivers_tests PRIVATE MATTER_DATA="${GAME_DIR}/assets/matter")
endif()
