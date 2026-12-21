# air: a body's atmosphere as light meets it, from its card, and the tables
# drawing it reads (planning/arc-atmosphere.md). No engine dependencies.
include(LibraryBoundary)
add_library(air STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/optics.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/tables.cpp)
target_include_directories(air PUBLIC "${GAME_DIR}")
target_link_libraries(air PUBLIC space_system)
library_boundary(air DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/render/space/air/" "library/universe/space/system/")

if(BUILD_UNITTESTS)
	library_test(air LINK air SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tests/air.cpp)
endif()
