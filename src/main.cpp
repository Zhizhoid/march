#include <iostream>
#include <mrcommon.hpp>
#include <mrdiag.hpp>
#include <mrfs.hpp>
#include <mrlogs.hpp>
#include <mrmath.hpp>
#include <mrobj.hpp>
#include <mrproject.hpp>
#include <mrrender.hpp>
#include <mrui.hpp>

#include <cassert>
#include <raylib.h>
#include <rlgl.h>

#include <glm/glm.hpp>

#include "app/builtins/builtins.hpp"
#include "app/ui_handlers/ui_handlers.hpp"

using namespace mr;

constexpr int MR_INITIAL_SCREEN_W = 800;
constexpr int MR_INITIAL_SCREEN_H = 450;
constexpr int MR_MAX_OBJECTS = 256;

/* TODO: add anti-aliasing */
/* TODO: add tests */

static render::Renderer renderer;

static void raylib_trace_log_func(int msgType, const char *text, va_list args) {
    logs::Level level = logs::Level::ERROR;
    const char *tag = "UNKNOWN_MESSAGE_TYPE";

    switch (msgType) {
    case LOG_TRACE:
        tag = "TRACE";
        level = logs::Level::TRACE;
        break;
    case LOG_DEBUG:
        tag = "DEBUG";
        level = logs::Level::TRACE;
        break;
    case LOG_INFO:
        tag = "INFO";
        level = logs::Level::TRACE;
        break;
    case LOG_WARNING:
        tag = "WARNING";
        level = logs::Level::WARNING;
        break;
    case LOG_ERROR:
        tag = "ERROR";
        level = logs::Level::ERROR;
        break;
    case LOG_FATAL:
        tag = "FATAL";
        level = logs::Level::ERROR;
        break;
    }

    std::string fmt = std::string("[raylib] [") + tag + "] " + text;

    logs::vlog(level, fmt.c_str(), args);
}

static bool target_fps_settings_changed = true;
static ui::TargetFPSMode cur_target_fps_mode = ui::TargetFPSMode::AUTO;
static int cur_target_fps = 0;
static int last_set_target_fps = -1;

static void set_target_fps(int fps) {
    SetTargetFPS(fps);
    diag::set_target_fps(fps);
    last_set_target_fps = fps;
}

static void update_target_fps() {
    if (!(target_fps_settings_changed || cur_target_fps_mode == ui::TargetFPSMode::AUTO))
        return;

    int fps;

    switch (cur_target_fps_mode) {
    case ui::TargetFPSMode::AUTO:
        fps = GetMonitorRefreshRate(GetCurrentMonitor());
        break;
    case ui::TargetFPSMode::UNCAPPED:
        fps = 0;
        break;
    case ui::TargetFPSMode::CUSTOM:
        fps = cur_target_fps;
        break;
    }

    /* always set if settings changed */
    if (target_fps_settings_changed) {
        MR_LOG_DEBUG("Setting target FPS (%d -> %d) because settings changed", last_set_target_fps, fps);
        set_target_fps(fps);
        target_fps_settings_changed = false;
        return;
    }

    assert(cur_target_fps_mode == ui::TargetFPSMode::AUTO);

    if (fps != last_set_target_fps) {
        MR_LOG_DEBUG("Setting target FPS (%d -> %d) because monitor refrech rate changed", last_set_target_fps, fps);
        set_target_fps(fps);
    }
}

static void apply_settings(ui::EditorSettings *settings) {
    logs::set_level_threshold(settings->log_level_threshold);

    target_fps_settings_changed =
        cur_target_fps_mode != settings->target_fps_mode ||
        (cur_target_fps_mode == ui::TargetFPSMode::CUSTOM && cur_target_fps != settings->target_fps);

    if (target_fps_settings_changed) {
        cur_target_fps_mode = settings->target_fps_mode;
        cur_target_fps = settings->target_fps;
    }
}

static void init_window() {
    SetTraceLogCallback(raylib_trace_log_func);
    SetConfigFlags(FLAG_WINDOW_RESIZABLE); /* TODO: fix rendering while resizing */

    InitWindow(MR_INITIAL_SCREEN_W, MR_INITIAL_SCREEN_H, "");

    update_target_fps();
    SetExitKey(KEY_NULL);
}

static void deinit_window() {
    CloseWindow();
}

std::string cur_window_title = "";

static void update_window_title() {
    const auto &project = project::get();
    const char *dirty_str = project.is_dirty ? "*" : "";
    std::string project_filename;

    if (project.has_location) {
        project_filename = fs::to_utf8(project.project_path.filename());
    } else {
        project_filename = "(Unsaved)";
    }

    std::string new_window_title = std::format("{}{} - March! v{}", dirty_str, project_filename, MARCH_VERSION_STR);

    if (new_window_title != cur_window_title) {
        SetWindowTitle(new_window_title.c_str());
        cur_window_title = new_window_title;
    }
}

int main() {
    if (logs::init() != Status::OK) {
        std::cerr << "Failed to initialize the logging library" << std::endl;
        return 1;
    }

    MR_LOG_INFO("Starting March! v%s", MARCH_VERSION_STR);

    init_window();

    settings::project::init();
    obj::init();
    builtins::register_builtin_shapes();

    renderer.init(MR_MAX_OBJECTS);
    ui_handlers::init(&renderer);

    ui::init();
    ui::get_state()->to.event_handler_cb = ui_handlers::event_handler_cb;

    /* resets undo buffer and creates initial commit */
    project::get().clear();

    while (true) {
        ui::get_state()->to.window_should_close = WindowShouldClose();

        update_window_title();

        BeginDrawing();
        ClearBackground(WHITE);
        ui::draw_ui();
        EndDrawing();

        apply_settings(&ui::get_state()->from.settings);
        update_target_fps();
        diag::update_fps(GetFPS(), GetFrameTime());

        if (!ui::get_state()->from.open)
            break;
    }

    ui::deinit();
    obj::deinit();

    renderer.deinit();

    deinit_window();

    MR_LOG_INFO("March! v%s stopped successfully", MARCH_VERSION_STR);

    logs::deinit();

    return 0;
}
