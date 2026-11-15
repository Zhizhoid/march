cmake_minimum_required(VERSION 3.10)

add_library(mrprot prot.cpp generate.cpp)
target_include_directories(mrprot PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mrprot PRIVATE project_options mrcommon mrlogs mrobj)
target_link_libraries(mrprot PUBLIC glm::glm)
