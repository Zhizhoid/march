#include "popup.hpp"

#include "ui.hpp"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <imgui.h>
#include <queue>
#include <string>
#include <utility>

namespace mr::ui::popup {

using PopupID = uint64_t;

struct PopupData {
    PopupID id;
    Level level;
    std::string msg;
};

static PopupID next_popup_id = 0;
static std::queue<PopupData> q;
static bool need_open = false;

static const char *level_to_str(Level level) {
    switch (level) {
    case Level::INFO:
        return "Information";
    case Level::WARNING:
        return "Warning!";
    case Level::ERROR:
        return "Error!";
    }

    return "UNKNOWN_LEVEL";
}

static void push_str(Level level, std::string &&str) {
    PopupID id = next_popup_id++;

    if (q.empty())
        need_open = true;

    q.emplace(PopupData{
        .id = id,
        .level = level,
        .msg = std::move(str),
    });
}

void vpush_message(Level level, const char *fmt, va_list args) {
    int msg_len;

    {
        va_list args2;
        va_copy(args2, args);
        msg_len = vsnprintf(NULL, 0, fmt, args2);
        va_end(args2);
        assert(msg_len >= 0);
    }

    char *buf = new char[msg_len + 1];
    // not using vsnprintf since buf size is calculated by vsnprintf
    vsprintf(buf, fmt, args);
    std::string msg(buf);
    delete[] buf;

    push_str(level, std::move(msg));
}

void push_message(Level level, const char *fmt, ...) {
    va_list args;

    va_start(args, fmt);
    vpush_message(level, fmt, args);
    va_end(args);
}

static bool show_popup(const PopupData &data) {
    bool open = true;
    const char *label = level_to_str(data.level);

    helpers::PushID_u64(data.id);

    if (need_open) {
        ImGui::OpenPopup(label, ImGuiPopupFlags_None);
        need_open = false;
    }

    ImGui::SetNextWindowSize(ImVec2(300, 200), ImGuiCond_Appearing);
    if (ImGui::BeginPopupModal(label, &open)) {
        ImGui::TextWrapped("%s", data.msg.c_str());
        ImGui::EndPopup();
    }
    helpers::PopID_u64();

    return open;
}

void show_messages() {
    if (q.empty())
        return;

    if (!show_popup(q.front())) {
        q.pop();

        if (!q.empty())
            need_open = true;
    }
}

} // namespace mr::ui::popup
