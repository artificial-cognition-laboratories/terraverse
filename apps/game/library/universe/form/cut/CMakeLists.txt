# cut: what comes off a log where it's aimed, the cuts kept, and what's cut snapped and stacked
# (sprint 123). The rule both the server cuts by and the client shows by. Sees only shape and
# library/platform/base.
include(LibraryBoundary)
add_library(cut STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/crumble.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/peel.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/placed.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/record.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/snap.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/stack.cpp)
target_include_directories(cut PUBLIC "${GAME_DIR}")
target_include_directories(cut SYSTEM PUBLIC $<TARGET_PROPERTY:IrrlichtMt::IrrlichtMt,INTERFACE_INCLUDE_DIRECTORIES>)
target_link_libraries(cut PUBLIC shape)
library_boundary(cut DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/universe/form/cut/" "library/universe/form/shape/" "library/platform/base/")

if(BUILD_UNITTESTS)
	library_test(cut LINK cut SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tests/crumble.cpp ${CMAKE_CURRENT_SOURCE_DIR}/tests/peel.cpp ${CMAKE_CURRENT_SOURCE_DIR}/tests/placed.cpp)
endif()
