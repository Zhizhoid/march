cmake_minimum_required(VERSION 3.10)

add_library(mrsettings settings.cpp)
target_include_directories(mrsettings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mrsettings PRIVATE project_options mrcommon mrlogs)
target_link_libraries(mrsettings PUBLIC glm::glm)
