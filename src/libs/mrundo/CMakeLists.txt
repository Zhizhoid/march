cmake_minimum_required(VERSION 3.10)

add_library(mrundo undo.cpp)
target_include_directories(mrundo PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mrundo PRIVATE project_options mrcommon mrlogs mrobj mrsettings)
target_link_libraries(mrundo PUBLIC glm::glm)
