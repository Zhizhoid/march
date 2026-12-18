cmake_minimum_required(VERSION 3.10)

add_library(mrproject project.cpp)
target_include_directories(mrproject PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mrproject PRIVATE project_options mrcommon mrlogs mrobj mrsettings mrundo nlohmann_json)
