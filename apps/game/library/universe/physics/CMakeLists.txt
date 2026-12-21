# physics: rigid bodies on Jolt Physics (sprint 57): the world, machines, flight through air.
# No engine dependencies: the ground's shapes are made where World::Opts::spawn says, and its zones go to trace.
include(LibraryBoundary)
add_library(physics STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/flight/aero.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/flight/air.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/flight/flaps.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/vehicles/driver.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/flight/flight.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/rigid/ground.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/rigid/hinges.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/flight/jet.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/flight/pilot.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/flight/propeller.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/vehicles/powertrain.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/flight/sections.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/rigid/shapes.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/rigid/structure.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/vehicles/vehicle.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/rigid/world.cpp)
target_include_directories(physics PUBLIC "${GAME_DIR}")
target_include_directories(physics SYSTEM PUBLIC $<TARGET_PROPERTY:IrrlichtMt::IrrlichtMt,INTERFACE_INCLUDE_DIRECTORIES>)
target_link_libraries(physics PUBLIC Jolt terragen trace)
library_boundary(physics DIR "${CMAKE_CURRENT_SOURCE_DIR}"
	ALLOW "library/universe/physics/" "library/universe/worlds/gen/terra/terragen/" "library/platform/trace/" "library/platform/base/")

if(BUILD_UNITTESTS)
	library_test(physics LINK physics SOURCES
		${CMAKE_CURRENT_SOURCE_DIR}/tests/driving.cpp
		${CMAKE_CURRENT_SOURCE_DIR}/tests/flight.cpp)
endif()
