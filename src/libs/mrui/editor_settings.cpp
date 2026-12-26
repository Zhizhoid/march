#include "ui.hpp"

#include <algorithm>
#include <functional>
#include <imgui.h>
#include <mrlogs.hpp>
#include <mrui.hpp>
#include <raylib.h>

namespace mr::ui::editor_settings {

static void set_default_settings(EditorSettings *settings) {
    settings->log_level_threshold = logs::Level::INFO;
    settings->target_fps_mode = TargetFPSMode::AUTO;
    settings->target_fps = 0;
}

void SettingsManager::init(EditorSettings *_settings) {
    settings = _settings;
    is_open = false;

    /* TODO: store/read to/from config */
    set_default_settings(settings);
}

void SettingsManager::open() {
    is_open = true;
}

void SettingsManager::close() {
    is_open = false;
}

template <typename T, size_t N>
static bool show_enum_combo(const char *label, T &dst, const std::array<T, N> &values,
                            std::function<const char *(T)> label_map) {
    bool changed = false;

    if (ImGui::BeginCombo(label, label_map((dst)))) {
        for (T value : values) {
            const bool is_selected = value == dst;

            if (ImGui::Selectable(label_map(value), is_selected) && !is_selected) {
                dst = value;
                changed = true;
            }

            if (is_selected)
                ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }

    return changed;
}

static const char *target_fps_mode_str(ui::TargetFPSMode mode) {
    switch (mode) {
    case TargetFPSMode::AUTO:
        return "Auto";
    case TargetFPSMode::CUSTOM:
        return "Custom";
    case TargetFPSMode::UNCAPPED:
        return "Uncapped";
    }
    return "Unknown target fps mode";
}

static void show_setting_target_fps(EditorSettings *settings) {
    // clang-format off
    constexpr std::array modes = {
        TargetFPSMode::AUTO,
        TargetFPSMode::CUSTOM,
        TargetFPSMode::UNCAPPED,
    };
    // clang-format on

    ImGui::Text("Target FPS:");

    ImGui::SameLine();
    ImGui::SetNextItemWidth(120);
    bool mode_changed =
        show_enum_combo("##target_fps_mode", settings->target_fps_mode, modes, std::function(target_fps_mode_str));

    if (settings->target_fps_mode == TargetFPSMode::CUSTOM) {
        if (mode_changed) {
            settings->target_fps = GetMonitorRefreshRate(GetCurrentMonitor());
        }

        ImGui::SameLine();
        ImGui::SetNextItemWidth(100);
        ImGui::DragInt("##target_fps", &settings->target_fps, 1, MIN_TARGET_FPS, MAX_TARGET_FPS, "%d FPS");
        settings->target_fps = std::clamp(settings->target_fps, MIN_TARGET_FPS, MAX_TARGET_FPS);
    }
}

static const char *log_level_str(logs::Level level) {
    switch (level) {
    case logs::Level::TRACE:
        return "Trace";
    case logs::Level::DEBUG:
        return "Debug";
    case logs::Level::INFO:
        return "Info";
    case logs::Level::WARNING:
        return "Warning";
    case logs::Level::ERROR:
        return "Error";
    }
    return "Unknown log level";
}

static void show_setting_log_level_threshold(EditorSettings *settings) {
    // clang-format off
    constexpr std::array levels = {
        logs::Level::TRACE,
        logs::Level::DEBUG,
        logs::Level::INFO,
        logs::Level::WARNING,
        logs::Level::ERROR,
    };
    // clang-format on

    ImGui::Text("Log level threshold:");

    ImGui::SameLine();
    ImGui::SetNextItemWidth(120);
    show_enum_combo("##log_level_threshold", settings->log_level_threshold, levels, std::function(log_level_str));
}

void SettingsManager::show() {
    if (!is_open)
        return;

    bool ret_open = true;

    const ImGuiViewport *viewport = ImGui::GetMainViewport();
    ImVec2 wpos = ImVec2(viewport->WorkPos.x + 100, viewport->WorkPos.y + 100);

    ImGui::SetNextWindowPos(wpos, ImGuiCond_Appearing);
    ImGui::SetNextWindowSize(ImVec2(600, 400), ImGuiCond_Appearing);
    if (ImGui::Begin("Settings###settings", &ret_open)) {
        show_setting_target_fps(settings);
        show_setting_log_level_threshold(settings);
    }
    ImGui::End();

    if (!ret_open)
        close();
}

} // namespace mr::ui::editor_settings
