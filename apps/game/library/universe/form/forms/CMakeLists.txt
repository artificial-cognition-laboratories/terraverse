# forms: the stock shapes any block is laid as, a slab, stairs, a panel, a post (sprint 197), turned to face a side.
# What the server places a formed block as; held, with the scene API's, to assets/misc/forms.json.
# Sees only shape and library/platform/base.
include(LibraryBoundary)
add_library(forms STATIC ${CMAKE_CURRENT_SOURCE_DIR}/src/forms.cpp)
target_include_directories(forms PUBLIC "${GAME_DIR}")
target_include_directories(forms SYSTEM PUBLIC $<TARGET_PROPERTY:IrrlichtMt::IrrlichtMt,INTERFACE_INCLUDE_DIRECTORIES>)
target_link_libraries(forms PUBLIC shape)
library_boundary(forms DIR "${CMAKE_CURRENT_SOURCE_DIR}" ALLOW "library/universe/form/forms/" "library/universe/form/shape/" "library/platform/base/")

if(BUILD_UNITTESTS)
	library_test(forms LINK forms SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tests/forms.cpp)
	target_compile_definitions(forms_tests PRIVATE FORMS_GOLDEN="${GAME_DIR}/assets/misc/forms.json")
endif()
