# fluid: a fluid layer on a spinning sphere (weather). Depends on matter for
# what the air is made of and what condenses; nothing else from the engine.
set(fluid_SRCS
	${CMAKE_CURRENT_SOURCE_DIR}/src/circulation.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/events.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/layer.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/sample.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/save.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/storms.cpp
	PARENT_SCOPE)
