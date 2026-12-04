# physics: rigid bodies on Jolt Physics (sprint 57): the world, machines, flight through air.
# Not yet a target of its own: world.cpp still reaches src/ (the profiler, the thread pool).
set(physics_SRCS
	${CMAKE_CURRENT_SOURCE_DIR}/aero.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/air.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/flaps.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/driver.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/flight.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/ground.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/hinges.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/jet.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/pilot.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/propeller.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/powertrain.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/sections.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/shapes.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/structure.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/vehicle.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/world.cpp
	PARENT_SCOPE)
