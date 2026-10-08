cmake_minimum_required(VERSION 3.16)
project(March VERSION 0.1.0 LANGUAGES CXX)

# project_options library
add_library(project_options INTERFACE)
target_compile_features(project_options INTERFACE cxx_std_23)
target_compile_options(project_options INTERFACE -Wall -Wextra -Wpedantic -Wformat -Werror=format -Werror=mismatched-new-delete)
target_compile_definitions(project_options INTERFACE
    MARCH_VERSION="${PROJECT_VERSION}"
)

# external dependencies
add_subdirectory(deps/raylib)

# internal libraries
add_subdirectory(src/mrcommon)
add_subdirectory(src/mrlogs)
add_subdirectory(src/mrdiag)

# main executable
add_executable(march src/main.cpp)
target_link_libraries(march PRIVATE
    project_options

    # internal libraries
    mrcommon
    mrlogs
    mrdiag

    # external dependencies
    raylib
)

add_custom_command(
    TARGET march POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/res"
            "$<TARGET_FILE_DIR:march>/res"
    COMMENT "Copying resources to output directory"
    VERBATIM
)
