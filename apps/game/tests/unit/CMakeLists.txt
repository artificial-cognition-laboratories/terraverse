file(GLOB unittest_HDRS "${CMAKE_CURRENT_SOURCE_DIR}/*.h")

set(unittest_SRCS
	${unittest_HDRS}
	${CMAKE_CURRENT_SOURCE_DIR}/test.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_address.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_activeobject.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_areastore.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_access.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_home.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_ban.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_collision.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_compression.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_connection.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_craft.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_datastructures.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_filesys.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_inventory.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_irrptr.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_logging.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_lbmmanager.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_map.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_mapblock.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_mapdatabase.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_mapgen.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_map_settings_manager.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_mapnode.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_moveaction.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_thrust.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_noderesolver.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_noise.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_fluid.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_rivers.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_water.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_online.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_ref.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_release.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_air.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_milkyway.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_orbit.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_moves.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_structure.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_physics.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_pose.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_figure.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_sandbox.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_pile.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_matter.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_terragen_matter.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_flora.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_flora_shade.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_sphere.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_atlas.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_atlas_view.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_atlas_render.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_planet_atlas.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_planet_map.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_far.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_objdef.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_profiler.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_random.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_sao.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_schematic.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_serialization.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_server_shutdown_state.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_settings.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_socket.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_threading.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_utilities.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_voxelarea.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_voxelalgorithms.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_voxelmanipulator.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_gettext.cpp
)

set(unittest_client_SRCS
	${CMAKE_CURRENT_SOURCE_DIR}/mesh_compare.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_far_palette.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_far_pass.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_far_cost.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_frame_budget.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_far_format.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_far_ahead.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_far_relief.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_far_levels.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_far_survey.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_ground.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_fell.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_breaking.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_pose_buffer.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_holding.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_peel.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_scoop.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_shape.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_sculpt.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_piece.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_axond.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_shell_page.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_library.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_listed.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_memory.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_machine.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_scale.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_planet_window.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_bodies.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_lab.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_flora_foot.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_flora_paint.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_flora_fruit.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_flora_species.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_floragen_lab.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_faunagen_lab.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_planetarium.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_system.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_clientactiveobjectmgr.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_body_rig.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_driving.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_flight.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_getting_out.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_solar.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/bench_ground_mesh.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/bench_flora_mesh.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_content_mapblock.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_detail_rings.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_eventmanager.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_gameui.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_keycode.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_world_server.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/test_mesh_compare.cpp
)

# Sprint E: the modules move to doctest a file at a time. A file holding a TEST_CASE is doctest's: one needing only
# the engine is built into terraverse-world, one needing the client or the server into the game binary
# (--run-game-tests), each a ctest of its own (unit.<stem>); the rest are still TestBase's (test.cpp runs them). Each
# file is read again when it changes, so a file moved needs no edit here.
set(unit_world_SRCS ${CMAKE_CURRENT_SOURCE_DIR}/defs.cpp)
set(unit_game_SRCS)
set(still_SRCS)
set(still_client_SRCS)
foreach(list_name unittest_SRCS unittest_client_SRCS)
	foreach(src ${${list_name}})
		get_filename_component(name ${src} NAME)
		if(NOT name MATCHES "^test_.*\\.cpp$")
			if(list_name STREQUAL "unittest_SRCS")
				list(APPEND still_SRCS ${src})
			else()
				list(APPEND still_client_SRCS ${src})
			endif()
			continue()
		endif()
		set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${src})
		file(READ ${src} text)
		get_filename_component(stem ${src} NAME_WE)
		if(NOT text MATCHES "TEST_CASE\\(")
			if(list_name STREQUAL "unittest_SRCS")
				list(APPEND still_SRCS ${src})
			else()
				list(APPEND still_client_SRCS ${src})
			endif()
		# (what only the client links: its folder, the render libraries, and the helpers here that reach the client or server)
		elseif(text MATCHES "\"src/(client|server)/|\"library/render/|tests/game/game\\.h|tests/unit/(mesh_compare|mock_server)\\.h")
			list(APPEND unit_game_SRCS ${src})
			add_test(NAME unit.${stem} COMMAND "${REPO_DIR}/.output/bin/terraverse" --config /dev/null --run-game-tests --source-file=*tests/unit/${name})
			set_tests_properties(unit.${stem} PROPERTIES LABELS "unit")
		else()
			list(APPEND unit_world_SRCS ${src})
			add_test(NAME unit.${stem} COMMAND "${REPO_DIR}/.output/bin/terraverse-world" --source-file=*tests/unit/${name})
			set_tests_properties(unit.${stem} PROPERTIES LABELS "unit")
		endif()
	endforeach()
endforeach()
set(unittest_SRCS ${still_SRCS} ${CMAKE_CURRENT_SOURCE_DIR}/defs.cpp PARENT_SCOPE)
set(unittest_client_SRCS ${still_client_SRCS} PARENT_SCOPE)
set(unit_world_SRCS ${unit_world_SRCS} PARENT_SCOPE)
set(unit_game_SRCS ${unit_game_SRCS} PARENT_SCOPE)
