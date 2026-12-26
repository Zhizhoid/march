add_library(mrui
    ui.cpp
    helpers.cpp
    editor_settings.cpp
    render_properties.cpp
    native_dialogs.cpp
    project_handlers.cpp
    popup.cpp
    popup_message.cpp
    popup_dialog.cpp
    scheduled.cpp
)
target_include_directories(mrui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mrui PRIVATE project_options mrcommon mrimgui mrlogs mrobj mrmath mrproject mrsettings nfd)
