cmake_minimum_required(VERSION 3.10)

add_library(mrcommon common.cpp)
target_include_directories(mrcommon PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mrcommon PRIVATE project_options)
