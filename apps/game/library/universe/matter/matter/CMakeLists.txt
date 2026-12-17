# matter: elements and substances, and the states they're in. No engine
# dependencies beyond jsoncpp; the data is matter/*.json at the repo root.
set(matter_SRCS
	${CMAKE_CURRENT_SOURCE_DIR}/src/grains.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/matter.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/src/mixture.cpp
	PARENT_SCOPE)
