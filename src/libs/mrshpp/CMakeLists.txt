cmake_minimum_required(VERSION 3.10)

add_library(mrshpp shpp.cpp)
target_include_directories(mrshpp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mrshpp PRIVATE project_options mrcommon mrlogs)
