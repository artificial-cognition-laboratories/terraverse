# orbit: flight on a planet (terragen's Planet card): gravity, air, thrust,
# the orbit a state is on; the field (sprint 59): that pull in the atlas's
# grids. No engine dependencies.
include(LibraryBoundary)
add_library(orbit STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/field.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/flight.cpp)
target_include_directories(orbit PUBLIC "${GAME_DIR}")
target_include_directories(orbit SYSTEM PUBLIC $<TARGET_PROPERTY:IrrlichtMt::IrrlichtMt,INTERFACE_INCLUDE_DIRECTORIES>)
target_link_libraries(orbit PUBLIC space_system planet terragen)
library_boundary(orbit DIR "${CMAKE_CURRENT_SOURCE_DIR}"
	ALLOW "library/universe/space/orbit/" "library/universe/space/system/" "library/universe/worlds/gen/terra/planet/" "library/platform/base/")

if(BUILD_UNITTESTS)
	library_test(orbit LINK orbit SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tests/orbit.cpp)
endif()
