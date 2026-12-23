# fauna: creatures' bodies from their genes (README.md, sprint 175): a body plan × genes → a rig,
# posed each frame by its gait, drawn as cubes (voxel/) or beams. Pure: it sees only itself and library/platform/base
# (Irrlicht's vector types); the faunagen lab, and later the game, link it.
include(LibraryBoundary)

add_library(fauna STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/genes/genes.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/genes/quadruped.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/genes/bird.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/genes/biped.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/plan/plan.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/rig/rig.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/rig/quadruped.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/rig/bird.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/rig/biped.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/gait/gait.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/gait/reach.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/gait/chain.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/gait/carriage.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/gait/carry/quadruped.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/gait/carry/bird.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/gait/carry/biped.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/gait/walker.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/gait/flyer.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/body/body.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/voxel/shape.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/voxel/paint.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/voxel/cover.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/voxel/field.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/voxel/model.cpp)
target_include_directories(fauna PUBLIC "${GAME_DIR}")
target_include_directories(fauna SYSTEM PUBLIC $<TARGET_PROPERTY:IrrlichtMt::IrrlichtMt,INTERFACE_INCLUDE_DIRECTORIES>)
library_boundary(fauna DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/universe/entities/fauna/faunagen/" "library/platform/base/")

if(BUILD_UNITTESTS)
	library_test(fauna LINK fauna SOURCES
		${CMAKE_CURRENT_SOURCE_DIR}/tests/rig.cpp
		${CMAKE_CURRENT_SOURCE_DIR}/tests/walker.cpp
		${CMAKE_CURRENT_SOURCE_DIR}/tests/flyer.cpp
		${CMAKE_CURRENT_SOURCE_DIR}/tests/model.cpp)
endif()
