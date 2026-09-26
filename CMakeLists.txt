cmake_minimum_required(VERSION 3.16)

project(march VERSION 0.1.0 LANGUAGES CXX)

#  deps
add_subdirectory(deps/raylib)

add_executable(${PROJECT_NAME} src/main.cpp)
target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_23)
target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic -Wformat -Werror=format -Werror=mismatched-new-delete)

target_link_libraries(${PROJECT_NAME} raylib)
