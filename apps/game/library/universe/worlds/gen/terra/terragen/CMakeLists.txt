# terragen: the world model. No engine dependencies. src/ is spec/ (what a code
# says), planet/ (made once per code, kept: the grid), land/ (each place, on
# demand) and out/ (atlas, preview); world.h is the door. The map generator, the
# menu preview and its own tests (tests/) all link it as a
# static library, so a change here rebuilds terragen and relinks, never more.
set(terragen_SRCS
	${CMAKE_CURRENT_SOURCE_DIR}/src/base/memory.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/base/lattice.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/base/noise.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/base/parallel.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/base/progress.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/base/sphere.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/base/stages.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/land/ground/column.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/land/ground/ground.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/land/life/vegetation.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/land/relief/amplify.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/land/relief/amplify_field.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/land/relief/landform/catalogue.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/land/relief/landform/landform.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/land/relief/relief.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/land/relief/surface.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/land/relief/volcanic.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/land/rivers/river_line.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/land/rivers/runs.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/land/rivers/warp.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/land/streams/streams.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/land/streams/streams_coarse.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/land/streams/streams_grow.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/land/streams/streams_regions.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/land/streams/streams_kept.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/land/streams/streams_tiles.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/land/under/soil.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/land/under/kinds.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/land/under/strata.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/out/atlas.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/out/preview.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/planet/climate/climate.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/planet/climate/coast.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/planet/climate/fertility.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/planet/climate/water.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/planet/grid/crust.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/planet/grid/drift.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/planet/grid/grid.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/planet/grid/grid_file.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/planet/grid/history.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/planet/grid/past.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/planet/grid/setting.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/planet/shape/drainage.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/planet/shape/erosion.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/planet/shape/geology.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/planet/shape/wear.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/planet/shape/flatland.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/planet/surface/craters.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/planet/surface/lid.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/planet/surface/maria.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/spec/code.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/spec/map.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/spec/processes.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/spec/scale.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/out/worlds.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/world.cpp)

# What a grid is built from: every source but those only a column's read runs
# (the drainage land, soil, cover, the preview, the atlas). A kept grid is
# named by their hash, so a change to how columns are read keeps the planets
# already worked out (grid_file.cpp); anything else here works them out again.
set(terragen_sampling memory.cpp stages.cpp streams.cpp streams_coarse.cpp streams_grow.cpp streams_regions.cpp streams_kept.cpp streams_tiles.cpp amplify_field.cpp lattice.cpp warp.cpp river_line.cpp soil.cpp kinds.cpp vegetation.cpp preview.cpp atlas.cpp progress.cpp)
# (with fixed and the system model: what a code decides goes through them too)
file(GLOB_RECURSE terragen_headers "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h" "${GAME_DIR}/library/platform/fixed/*.h" "${GAME_DIR}/library/universe/space/system/*.h")
# (and its generated headers, beside their JSON at the top)
file(GLOB terragen_generated "${CMAKE_CURRENT_SOURCE_DIR}/*.gen.h")
list(APPEND terragen_headers ${terragen_generated})
file(GLOB_RECURSE terragen_below "${GAME_DIR}/library/platform/fixed/*.cpp" "${GAME_DIR}/library/universe/space/system/*.cpp")
set(terragen_grid_SRCS ${terragen_headers} ${terragen_below})
foreach(src ${terragen_SRCS})
	get_filename_component(name ${src} NAME)
	if(NOT name IN_LIST terragen_sampling)
		list(APPEND terragen_grid_SRCS ${src})
	endif()
endforeach()

# The hash of what terragen's grids are built from: kept grids are named by it
# (sorted: a list's order mustn't change the hash)
list(SORT terragen_grid_SRCS)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/terragen_grid_sources.txt" "${terragen_grid_SRCS}") # (a list in -D would split the command)
# (whether this is a release, for the hashes below: rewritten only when it changes, so they run again then)
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/stable.txt" CONTENT "${TERRAVERSE_VERSION}")
add_custom_command(
	OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/terragen_grid_sources.cpp"
	COMMAND ${CMAKE_COMMAND}
	-D "GRID_SRCS_FILE=${CMAKE_CURRENT_BINARY_DIR}/terragen_grid_sources.txt"
	-D "TEMPLATE=${CMAKE_CURRENT_SOURCE_DIR}/src/grid_sources.cpp.in"
	-D "OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/terragen_grid_sources.cpp"
	-D "STABLE=${TERRAVERSE_VERSION}"
	-P "${GAME_DIR}/cmake/Modules/HashGridSources.cmake"
	DEPENDS
		${terragen_grid_SRCS}
		"${CMAKE_CURRENT_SOURCE_DIR}/src/grid_sources.cpp.in"
		"${GAME_DIR}/cmake/Modules/HashGridSources.cmake"
		"${CMAKE_CURRENT_BINARY_DIR}/stable.txt")
# And of all terragen: what a world model's kept river levels and atlas
# layouts are named by (anything outside it may change and keep them)
file(GLOB_RECURSE terragen_all_SRCS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h" ${terragen_below} "${GAME_DIR}/library/platform/fixed/*.h" "${GAME_DIR}/library/universe/space/system/*.h")
list(APPEND terragen_all_SRCS ${terragen_generated})
list(SORT terragen_all_SRCS)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/terragen_sources.txt" "${terragen_all_SRCS}")
add_custom_command(
	OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/terragen_sources.cpp"
	COMMAND ${CMAKE_COMMAND}
	-D "GRID_SRCS_FILE=${CMAKE_CURRENT_BINARY_DIR}/terragen_sources.txt"
	-D "TEMPLATE=${CMAKE_CURRENT_SOURCE_DIR}/src/terragen_sources.cpp.in"
	-D "OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/terragen_sources.cpp"
	-D "STABLE=${TERRAVERSE_VERSION}"
	-P "${GAME_DIR}/cmake/Modules/HashGridSources.cmake"
	DEPENDS
		${terragen_all_SRCS}
		"${CMAKE_CURRENT_SOURCE_DIR}/src/terragen_sources.cpp.in"
		"${GAME_DIR}/cmake/Modules/HashGridSources.cmake"
		"${CMAKE_CURRENT_BINARY_DIR}/stable.txt")

find_package(Threads REQUIRED)
add_library(terragen STATIC
	${terragen_SRCS}
	"${CMAKE_CURRENT_BINARY_DIR}/terragen_grid_sources.cpp"
	"${CMAKE_CURRENT_BINARY_DIR}/terragen_sources.cpp")
target_include_directories(terragen PUBLIC "${GAME_DIR}")
target_link_libraries(terragen PUBLIC space_system fixed error Threads::Threads)

# Its layers, each seeing only those under it: base/ (numbers on a sphere),
# spec/ (what a code says), planet/ (made once per code and kept: the grid),
# land/ (each place, on demand), out/ (what the game reads: the atlas, each
# body as a world). world.h, the door, wires planet/ to land/.
include(LibraryBoundary)
set(terragen_src "library/universe/worlds/gen/terra/terragen/src")
library_boundary(terragen NAME terragen_base DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/base"
	ALLOW "${terragen_src}/base/" "library/platform/fixed/")
library_boundary(terragen NAME terragen_spec DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/spec"
	ALLOW "${terragen_src}/base/" "${terragen_src}/spec/" "library/platform/fixed/" "library/universe/space/system/" "library/platform/tune/"
		"library/universe/worlds/gen/terra/terragen/errors.gen.h" "library/universe/worlds/gen/terra/terragen/tuning.gen.h")
library_boundary(terragen NAME terragen_planet DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/planet"
	ALLOW "${terragen_src}/base/" "${terragen_src}/spec/" "${terragen_src}/planet/" "library/platform/fixed/" "library/universe/space/system/")

if(BUILD_UNITTESTS)
	library_test(terragen
		MAIN ${CMAKE_CURRENT_SOURCE_DIR}/tests/main.cpp
		LINK terragen
		SOURCES
			${CMAKE_CURRENT_SOURCE_DIR}/tests/atlas.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/tests/bodies.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/tests/climate.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/tests/code.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/tests/geology.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/tests/golden.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/tests/ranges.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/tests/regions.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/tests/soil.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/tests/sphere.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/tests/system.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/tests/tuning.cpp
			${CMAKE_CURRENT_SOURCE_DIR}/tests/water.cpp)
	# where a source build of the game keeps them (.agents/planning/home.md): ~/.terraverse-dev/cache/engine/grids
	if(WIN32)
		# APPDATA has backslashes, which a C string would read as escapes (\U)
		string(REPLACE "\\" "/" TERRAGEN_HOME "$ENV{APPDATA}/Terraverse-dev")
	else()
		set(TERRAGEN_HOME "$ENV{HOME}/.terraverse-dev")
	endif()
	target_compile_definitions(terragen_tests PRIVATE TERRAGEN_TEST_GRIDS="${TERRAGEN_HOME}/cache/engine/grids")
endif()
