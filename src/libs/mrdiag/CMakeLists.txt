cmake_minimum_required(VERSION 3.10)

add_library(mrdiag diag.cpp)
target_include_directories(mrdiag PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mrdiag PRIVATE project_options mrcommon mrlogs)
