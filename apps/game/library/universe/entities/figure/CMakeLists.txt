# figure: how a body looks doing what the mover decided (sprint 130). Pure: a pose from how the body moves, the
# catalogue of recorded strides and moves it plays (read from the motion store, assets/motion), and the bones
# it's drawn with. It sees nothing of ours but itself and library/platform/base (Irrlicht's types); the engine, the wiki,
# the pose sheet and its tests all link it.
include(LibraryBoundary)

add_library(figure STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/aim.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/guard.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/reach.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/baked.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/catalogue.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/flight.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/motion.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/pose.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/preview.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/seated.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/skeleton.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/store.cpp)
target_include_directories(figure PUBLIC "${GAME_DIR}")
target_include_directories(figure SYSTEM PUBLIC $<TARGET_PROPERTY:IrrlichtMt::IrrlichtMt,INTERFACE_INCLUDE_DIRECTORIES> ${JSON_INCLUDE_DIR})
target_link_libraries(figure PUBLIC ${JSON_LIBRARY})
library_boundary(figure DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/universe/entities/figure/" "library/platform/base/")

if(BUILD_UNITTESTS)
	library_test(figure LINK figure SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tests/catalogue.cpp ${CMAKE_CURRENT_SOURCE_DIR}/tests/aim.cpp ${CMAKE_CURRENT_SOURCE_DIR}/tests/guard.cpp ${CMAKE_CURRENT_SOURCE_DIR}/tests/rest.cpp)
	target_compile_definitions(figure_tests PRIVATE FIGURE_MOTION="${GAME_DIR}/assets/motion" FIGURE_REST="${GAME_DIR}/assets/misc/figure.json")
endif()
