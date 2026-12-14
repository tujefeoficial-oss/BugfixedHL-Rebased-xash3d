cmake_minimum_required(VERSION 3.21)
project(vgui2_support CXX)

# VGUI2DEV_DIR: kungfulon/vgui2-dev checkout, XASH_DIR: xash3d-fwgs checkout
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")

add_library(vgui2_support SHARED
	module.cpp
	surface.cpp
	fonts.cpp
	platform.cpp
	${VGUI2DEV_DIR}/src/KeyValues.cpp
	${VGUI2DEV_DIR}/src/Panel.cpp
	${VGUI2DEV_DIR}/src/VGui2Interfaces.cpp
)

target_include_directories(vgui2_support PRIVATE
	.
	${VGUI2DEV_DIR}/include
	${XASH_DIR}/filesystem
	${XASH_DIR}/engine
)

target_compile_definitions(vgui2_support PRIVATE
	XASH_BUILD_COMMIT="vgui2"
	_CRT_SECURE_NO_WARNINGS
	_WIN32_WINNT=0x0601
)

target_link_libraries(vgui2_support PRIVATE gdi32 user32)
set_target_properties(vgui2_support PROPERTIES INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
