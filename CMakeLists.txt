cmake_minimum_required(VERSION 3.30)

option(XLZ_BUILD_EXAMPLE OFF)

project(XLZ_CLI LANGUAGES CXX
	VERSION 0.0.1
	DESCRIPTION "Cpp Cli Implementation."
)

add_library(xlz_lib INTERFACE)
file(GLOB_RECURSE XLZ_HEADER CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/include/*.hpp")

target_sources(xlz_lib
	INTERFACE FILE_SET HEADERS
	BASE_DIRS "${PROJECT_SOURCE_DIR}/include"
	FILES ${XLZ_HEADER}
)
target_compile_features(xlz_lib INTERFACE cxx_std_23)

add_library(XLZ::xlz_lib ALIAS xlz_lib)

if(XLZ_BUILD_EXAMPLES)
	add_subdirectory(example)
endif()
