cmake_minimum_required(VERSION 3.10)

# wrapper library for imgui, rlImGui and ImGuizmo

add_library(mrimgui
    ${CMAKE_SOURCE_DIR}/deps/imgui/imgui.cpp
    ${CMAKE_SOURCE_DIR}/deps/imgui/imgui_draw.cpp
    ${CMAKE_SOURCE_DIR}/deps/imgui/imgui_tables.cpp
    ${CMAKE_SOURCE_DIR}/deps/imgui/imgui_widgets.cpp
    ${CMAKE_SOURCE_DIR}/deps/imgui/imgui_demo.cpp

    ${CMAKE_SOURCE_DIR}/deps/imgui/misc/cpp/imgui_stdlib.cpp

    ${CMAKE_SOURCE_DIR}/deps/ImGuizmo/src/ImGuizmo.cpp

    ${CMAKE_SOURCE_DIR}/deps/rlImGui/rlImGui.cpp
)
target_include_directories(mrimgui PUBLIC
    ${CMAKE_SOURCE_DIR}/deps/imgui
    ${CMAKE_SOURCE_DIR}/deps/imgui/misc/cpp
    ${CMAKE_SOURCE_DIR}/deps/ImGuizmo/src
    ${CMAKE_SOURCE_DIR}/deps/rlImGui
)
target_link_libraries(mrimgui PRIVATE project_options_external)
target_link_libraries(mrimgui PUBLIC raylib)
