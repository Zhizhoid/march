cmake_minimum_required(VERSION 3.10)

add_library(mrmath math.cpp)
target_include_directories(mrmath PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mrmath PRIVATE project_options mrcommon mrlogs)
target_link_libraries(mrmath PUBLIC glm::glm)
