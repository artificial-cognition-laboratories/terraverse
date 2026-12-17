# sandbox: a tiny voxel piece of the universe for the wiki's demos, run with
# the game's own matter physics. Depends on matter only.
set(sandbox_SRCS
	${CMAKE_CURRENT_SOURCE_DIR}/src/flow.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/physics.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/sandbox.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/pouring.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/world.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/wind.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/stage.cpp
	PARENT_SCOPE)
