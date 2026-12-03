# physics: rigid bodies on Jolt Physics (sprint 57): the world, machines, flight through air.
# Not yet a target of its own: world.cpp still reaches src/ (the profiler, the thread pool).
set(physics_SRCS
	${CMAKE_CURRENT_SOURCE_DIR}/aero.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/driver.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/powertrain.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/structure.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/vehicle.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/world.cpp
	PARENT_SCOPE)
