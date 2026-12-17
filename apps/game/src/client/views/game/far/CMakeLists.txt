# far: the far view. `terrain` (the land as blocks) and `horizon` (its
# packet) are built everywhere: the server sends, the unit tests build
# tiles, `palette` and `baked` are read anywhere. `mesh`, `palette_live` (textures),
# `tiles` and `view` are the client's.
set(far_SRCS
	${CMAKE_CURRENT_SOURCE_DIR}/land/terrain.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/land/kinds.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/land/canopy.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/land/survey.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/land/stands.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/land/stands_shapes.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/land/plant_faces.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/tiles/tiling.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/land/horizon.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/bake/palette.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/bake/baked.cpp
	PARENT_SCOPE)

set(far_client_SRCS
	${CMAKE_CURRENT_SOURCE_DIR}/tiles/coverage.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/tiles/plants_texture.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/bake/export.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/bake/landbake.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/tiles/mask.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/land/mesh.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/land/relief.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/land/resident.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/bake/palette_live.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/tiles/tilecache.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/tiles/tiles.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/tiles/held.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/tiles/held_release.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/tiles/choice.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/tiles/places.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/tiles/boxes.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/tiles/smooth.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/grain.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/tiles/stats.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/tiles/preview.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/tiles/order.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/tiles/workers.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/tiles/budget.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/view.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/draw_state.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/edge.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/placed.cpp
	PARENT_SCOPE)
