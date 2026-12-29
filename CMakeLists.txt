cmake_minimum_required(VERSION 3.19)
project(March VERSION 0.1.0 LANGUAGES CXX)

include(CTest)

# project_options library
add_library(project_options INTERFACE)
target_compile_features(project_options INTERFACE cxx_std_23)
target_compile_options(project_options INTERFACE -Wall -Wextra -Wpedantic -Wformat -Wmissing-declarations -Werror=format -Werror=mismatched-new-delete)
target_compile_definitions(project_options INTERFACE
    MARCH_VERSION_STR="${PROJECT_VERSION}"
    MARCH_VERSION_MAJOR="${PROJECT_VERSION_MAJOR}"
    MARCH_VERSION_MINOR="${PROJECT_VERSION_MINOR}"
    MARCH_VERSION_PATCH="${PROJECT_VERSION_PATCH}"
)

# project_options_external library
add_library(project_options_external INTERFACE)
target_compile_features(project_options_external INTERFACE cxx_std_23)

# external dependencies
set(GRAPHICS "GRAPHICS_API_OPENGL_43" CACHE STRING "Graphics API" FORCE)
add_subdirectory(deps/raylib)

add_subdirectory(deps/glm)
add_subdirectory(deps/json)
add_subdirectory(deps/nativefiledialog-extended)

# internal libraries
add_subdirectory(src/libs/mrcommon)
add_subdirectory(src/libs/mrlogs)
add_subdirectory(src/libs/mrdiag)
add_subdirectory(src/libs/mrimgui)
add_subdirectory(src/libs/mrui)
add_subdirectory(src/libs/mrobj)
add_subdirectory(src/libs/mrprot)
add_subdirectory(src/libs/mrmath)
add_subdirectory(src/libs/mrrender)
add_subdirectory(src/libs/mrshpp)
add_subdirectory(src/libs/mrproject)
add_subdirectory(src/libs/mrsettings)
add_subdirectory(src/libs/mrundo)
add_subdirectory(src/libs/mrfs)

set(MARCH_LIBS
    project_options

    # Internal libraries
    mrcommon
    mrlogs
    mrdiag
    mrui
    mrobj
    mrprot
    mrmath
    mrrender
    mrshpp
    mrproject
    mrsettings
    mrundo
    mrfs

    # External dependencies
    raylib
    glm::glm
)

# main executable
add_executable(march
    src/main.cpp

    src/app/builtins/builtins.cpp
    src/app/ui_handlers/ui_handlers.cpp
)
target_link_libraries(march PRIVATE
    ${MARCH_LIBS}
)

# don't depend on MinGW runtime DLLs
if(MINGW)
    message("MinGW detected, using -static")
    target_link_options(march PRIVATE -static)
endif()

# make command prompt not appear when lauching the Windows Release executable
if(WIN32)
    set_target_properties(march PROPERTIES
        WIN32_EXECUTABLE "$<CONFIG:Release>"
    )
endif()

# res
add_custom_target(copy_resources ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/res"
            "${CMAKE_BINARY_DIR}/res"
    COMMENT "Copying resources to output directory"
)
add_dependencies(march copy_resources)

# tests
if (BUILD_TESTING)
    add_subdirectory(deps/Catch2)
    add_subdirectory(tests)
endif()

# packaging

# to build a package run:
# cmake -B build -DCMAKE_BUILD_TYPE=Release
# cmake --build build --target package

install(TARGETS march RUNTIME DESTINATION . COMPONENT march)
install(DIRECTORY res DESTINATION . COMPONENT march)
install(DIRECTORY examples DESTINATION . COMPONENT march)
install(DIRECTORY DESTINATION logs COMPONENT march) # empty logs/

if(WIN32)
    set(CPACK_GENERATOR ZIP)
else()
    set(CPACK_GENERATOR TGZ)
endif()

string(TOLOWER "${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}" MARCH_PLATFORM)
string(REPLACE "amd64" "x86_64" MARCH_PLATFORM "${MARCH_PLATFORM}")
set(CPACK_PACKAGE_FILE_NAME "${PROJECT_NAME}-${PROJECT_VERSION}-${MARCH_PLATFORM}")

# prevent packaging unneeded files
set(CPACK_INSTALL_CMAKE_PROJECTS "${CMAKE_BINARY_DIR};${PROJECT_NAME};march;/")

include(CPack)
