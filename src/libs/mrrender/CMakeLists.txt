cmake_minimum_required(VERSION 3.10)

add_library(mrrender render.cpp)
target_include_directories(mrrender PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mrrender PRIVATE project_options mrcommon mrlogs mrshpp)
target_link_libraries(mrrender PUBLIC raylib glm::glm mrobj mrprot)
