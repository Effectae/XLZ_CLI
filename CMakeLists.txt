cmake_minimum_required(VERSION 3.30)

project(XLZ_CLI LANGUAGES CXX)

include(cmake/options.cmake)

add_library(${PROJECT_NAME} INTERFACE)
target_include_directories(${PROJECT_NAME}
    INTERFACE ${PROJECT_SOURCE_DIR}/include)
target_compile_features(${PROJECT_NAME} INTERFACE cxx_std_23)

if(${${PROJECT_NAME}_BUILD_EXAMPLE})
    add_subdirectory(${PROJECT_SOURCE_DIR}/example)
endif()
