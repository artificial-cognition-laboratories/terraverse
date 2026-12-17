# physics: rigid bodies on Jolt Physics (sprint 57): the world, machines, flight through air.
# Not yet a target of its own: world.cpp still reaches src/ (the profiler, the thread pool).
set(physics_SRCS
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
	${CMAKE_CURRENT_SOURCE_DIR}/src/rigid/world.cpp
	PARENT_SCOPE)
