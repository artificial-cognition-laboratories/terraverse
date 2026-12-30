# sidecar: TypeScript mods, run by `terra runtime` in a process of their own (sprint 119).
# The engine opens a window each step and answers the sidecar's calls inside it.
set(sidecar_SRCS
	${CMAKE_CURRENT_SOURCE_DIR}/content.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/content_arms.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/content_blocks.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/content_held.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/content_recipes.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/msgpack.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/sidecar.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/process.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/handlers.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/outbox.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/terra.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/ledger.cpp
	PARENT_SCOPE)
