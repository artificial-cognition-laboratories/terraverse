# gear: what a tool's like in each material (sprint 203). Pure: the materials' table (assets/matter/gear.json) and a
# form in, its mass, swing, pace, harm and life out. It sees matter (substances and blends, for density) and errors.
include(LibraryBoundary)
add_library(gear STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/armour.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/form.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/materials.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/read.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/worked.cpp)
target_include_directories(gear PUBLIC "${GAME_DIR}")
target_include_directories(gear SYSTEM PUBLIC ${JSON_INCLUDE_DIR})
target_link_libraries(gear PUBLIC matter error ${JSON_LIBRARY})
library_boundary(gear DIR "${CMAKE_CURRENT_SOURCE_DIR}"
	ALLOW "library/universe/matter/gear/" "library/universe/matter/matter/" "library/platform/error/")

if(BUILD_UNITTESTS)
	library_test(gear LINK gear SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tests/gear.cpp ${CMAKE_CURRENT_SOURCE_DIR}/tests/armour.cpp)
	target_compile_definitions(gear_tests PRIVATE MATTER_DATA="${GAME_DIR}/assets/matter" FORMS_DATA="${GAME_DIR}/assets/world/forms.json"
		ARMOUR_DATA="${GAME_DIR}/assets/world/armour.json")
endif()
