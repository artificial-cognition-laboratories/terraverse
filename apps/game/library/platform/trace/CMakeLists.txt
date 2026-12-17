# trace: the always-on recorder behind the debugger's Perf, Network and Memory tabs (README.md). Client and
# server both record. It sees nothing of ours but itself, the base types and errors.
include(LibraryBoundary)
add_library(trace STATIC
	${CMAKE_CURRENT_SOURCE_DIR}/src/counters.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/frames.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/marks.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/net.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/owned.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/report.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/zones.cpp)
target_include_directories(trace PUBLIC "${GAME_DIR}")
# the base types are Irrlicht's
target_include_directories(trace SYSTEM PUBLIC $<TARGET_PROPERTY:IrrlichtMt::IrrlichtMt,INTERFACE_INCLUDE_DIRECTORIES>)
target_link_libraries(trace PUBLIC error Threads::Threads)
library_boundary(trace DIR "${CMAKE_CURRENT_SOURCE_DIR}"
	ALLOW "library/platform/trace/" "library/platform/base/" "library/platform/error/")

if(BUILD_UNITTESTS)
	library_test(trace LINK trace SOURCES
		${CMAKE_CURRENT_SOURCE_DIR}/tests/zones.cpp
		${CMAKE_CURRENT_SOURCE_DIR}/tests/record.cpp)
endif()
