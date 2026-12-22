# matter: elements and substances, and the states they're in. No engine
# dependencies beyond jsoncpp; the data is assets/matter/*.json.
include(LibraryBoundary)
add_library(matter STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/blend.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/grains.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/matter.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/mixture.cpp)
target_include_directories(matter PUBLIC "${GAME_DIR}")
target_include_directories(matter SYSTEM PUBLIC ${JSON_INCLUDE_DIR})
target_link_libraries(matter PUBLIC ${JSON_LIBRARY})
library_boundary(matter DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/universe/matter/matter/")

if(BUILD_UNITTESTS)
	library_test(matter LINK matter SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tests/matter.cpp)
	target_compile_definitions(matter_tests PRIVATE MATTER_DATA="${GAME_DIR}/assets/matter")
endif()
