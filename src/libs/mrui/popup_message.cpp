#include "popup.hpp"

#include "popup_internal.hpp"

#include <cassert>
#include <imgui.h>

namespace mr::ui::popup::msg {

class PopupMessage : public Popup {
  public:
    PopupMessage(Level level, std::string msg) : level(level), msg(std::move(msg)) {}

    void open() override;
    bool show() override;

  private:
    Level level;
    std::string msg;
};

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

void PopupMessage::open() {
    const char *label = level_to_str(level);

    ImGui::OpenPopup(label, ImGuiPopupFlags_None);
}

bool PopupMessage::show() {
    const char *label = level_to_str(level);
    bool open = true;

    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(300, 200), ImGuiCond_Appearing);
    if (ImGui::BeginPopupModal(label, &open)) {
        ImGui::TextWrapped("%s", msg.c_str());
        ImGui::EndPopup();
    }

    return open;
}

void vpush(Level level, const char *fmt, va_list args) {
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

    push_popup(std::make_unique<PopupMessage>(level, std::move(msg)));
}

void push(Level level, const char *fmt, ...) {
    va_list args;

    va_start(args, fmt);
    vpush(level, fmt, args);
    va_end(args);
}

} // namespace mr::ui::popup::msg
