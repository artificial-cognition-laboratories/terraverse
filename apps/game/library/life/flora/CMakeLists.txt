# flora: plants grown from where they stand (README.md). No engine
# dependencies, as terragen (whose fixed point it's written in): the wiki,
# the unit tests and the generator call it through flora.h.
set(flora_SRCS
	${CMAKE_CURRENT_SOURCE_DIR}/common/colour.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/genes/genes.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/genes/species.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/genes/presets.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/genes/lineages.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/site/site.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/leaf/leaf.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/fruit/fruit.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/grow/grow.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/cover/cover.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/derive/voxels.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/derive/beams.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/derive/mesh.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/derive/shell.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/derive/shade.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/derive/paint.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/derive/fruits.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/derive/bones.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/derive/tuft.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/bend/bend.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/forest/forest.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/forest/forests.cpp
	PARENT_SCOPE)
