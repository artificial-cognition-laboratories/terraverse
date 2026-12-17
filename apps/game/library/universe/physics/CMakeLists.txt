# physics: rigid bodies on Jolt Physics (sprint 57): the world, machines, flight through air.
# Not yet a target of its own: world.cpp still reaches src/ (the profiler, the thread pool).
set(physics_SRCS
	${CMAKE_CURRENT_SOURCE_DIR}/flight/aero.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/flight/air.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/flight/flaps.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/vehicles/driver.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/flight/flight.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/rigid/ground.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/rigid/hinges.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/flight/jet.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/flight/pilot.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/flight/propeller.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/vehicles/powertrain.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/flight/sections.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/rigid/shapes.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/rigid/structure.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/vehicles/vehicle.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/rigid/world.cpp
	PARENT_SCOPE)
