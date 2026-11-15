cmake_minimum_required(VERSION 3.10)

add_library(mrobj obj.cpp node.cpp object_type.cpp)
target_include_directories(mrobj PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mrobj PRIVATE project_options mrcommon mrlogs)
target_link_libraries(mrobj PUBLIC glm::glm mrmath)
