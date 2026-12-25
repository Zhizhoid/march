add_library(mrfs fs.cpp)
target_include_directories(mrfs PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mrfs PRIVATE project_options mrcommon mrlogs raylib)
