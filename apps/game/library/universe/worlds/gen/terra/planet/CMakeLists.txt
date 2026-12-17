# planet: the atlas laid out in the map. No engine dependencies.
set(planet_SRCS
	${CMAKE_CURRENT_SOURCE_DIR}/src/atlas.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/atlas_cells.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/pager.cpp
	PARENT_SCOPE)
