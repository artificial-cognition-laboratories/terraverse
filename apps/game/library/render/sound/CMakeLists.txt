# sound: what the world sounds like, as data and value functions (sprint 163). Pure: the store of recorded grains
# (assets/sound, made by bun sweep:sound) and which one a place's matter finds, which grain plays next, and how
# material, force, air and room change how it's heard. The engine's client/sound plays what it decides.
include(LibraryBoundary)

add_library(sound STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/around.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/bed.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalogue.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/fields.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/pick.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/voice.cpp)
target_include_directories(sound PUBLIC "${GAME_DIR}")
target_include_directories(sound SYSTEM PUBLIC ${JSON_INCLUDE_DIR})
target_link_libraries(sound PUBLIC ${JSON_LIBRARY})
library_boundary(sound DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/render/sound/")

if(BUILD_UNITTESTS)
	library_test(sound LINK sound SOURCES
		${CMAKE_CURRENT_SOURCE_DIR}/tests/bed.cpp
		${CMAKE_CURRENT_SOURCE_DIR}/tests/catalogue.cpp
		${CMAKE_CURRENT_SOURCE_DIR}/tests/voice.cpp)
	target_compile_definitions(sound_tests PRIVATE SOUND_STORE="${GAME_DIR}/assets/sound")
endif()
