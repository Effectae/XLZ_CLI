add_executable(XLZ_example)
target_sources(XLZ_example PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/main.cpp)
target_link_libraries(XLZ_example PRIVATE ${PROJECT_NAME})
