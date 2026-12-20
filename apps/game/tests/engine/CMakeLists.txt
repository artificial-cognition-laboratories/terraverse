# The engine's own doctest cases (matrices, rotations, the k-d tree, node definitions, the object manager, image
# loaders): built into terraverse-world, which links the engine alone (src/CMakeLists.txt).
set(engine_doctest_SRCS
	${CMAKE_CURRENT_SOURCE_DIR}/test_irr_matrix4.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_irr_rotation.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_k_d_tree.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_nodedef.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_serveractiveobjectmgr.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/client/test_irr_image_loader.cpp
	PARENT_SCOPE)
