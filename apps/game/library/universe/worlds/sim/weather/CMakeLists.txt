# weather: a terra world's weather. Earth's fluid layer (src/fluid) built from
# terragen's terrain and climate, kept in step with the game clock.
include(LibraryBoundary)
add_library(weather STATIC ${CMAKE_CURRENT_SOURCE_DIR}/src/weather.cpp)
target_include_directories(weather PUBLIC "${GAME_DIR}")
target_link_libraries(weather PUBLIC fluid matter space_system terragen)
library_boundary(weather DIR "${CMAKE_CURRENT_SOURCE_DIR}"
	ALLOW "library/universe/worlds/sim/weather/" "library/universe/worlds/sim/fluid/" "library/universe/matter/matter/"
		"library/universe/space/system/" "library/universe/worlds/gen/terra/terragen/")

if(BUILD_UNITTESTS)
	library_test(weather LINK weather SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tests/fluid.cpp)
	target_compile_definitions(weather_tests PRIVATE MATTER_DATA="${GAME_DIR}/assets/matter")
endif()
