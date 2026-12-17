# flora: plants grown from where they stand (README.md). No engine
# dependencies, as terragen (whose fixed point it's written in): the wiki,
# the unit tests and the generator call it through flora.h.
set(flora_SRCS
	${CMAKE_CURRENT_SOURCE_DIR}/src/common/colour.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/genes/genes.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/genes/species.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/genes/presets.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/genes/lineages.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/site/site.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/leaf/leaf.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/fruit/fruit.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/grow/grow.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/cover/cover.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/derive/voxels.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/derive/beams.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/derive/mesh.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/derive/shell.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/derive/shade.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/derive/paint.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/derive/fruits.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/derive/bones.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/derive/tuft.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/bend/bend.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/forest/forest.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/forest/forests.cpp
	PARENT_SCOPE)
