#include "popup.hpp"

#include "popup_internal.hpp"

#include <imgui.h>
#include <mrlogs.hpp>
#include <string>

namespace mr::ui::popup::dialog {

class PopupDialog : public Popup {
  public:
    PopupDialog(std::string label, std::string body, std::vector<DialogOption> options, OptionCb default_cb)
        : label(std::move(label)), body(std::move(body)), options(std::move(options)),
          default_cb(std::move(default_cb)) {}

    void open() override;
    bool show() override;

  private:
    std::string label;
    std::string body;
    std::vector<DialogOption> options;
    OptionCb default_cb;

    bool was_option_selected = false;
};

void PopupDialog::open() {
    ImGui::OpenPopup(label.c_str(), ImGuiPopupFlags_None);
}

bool PopupDialog::show() {
    bool open = true;

    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(300, 200), ImGuiCond_Appearing);
    if (ImGui::BeginPopupModal(label.c_str(), &open)) {
        ImGui::TextWrapped("%s", body.c_str());

        for (size_t i = 0; i < options.size(); i++) {
            const auto &opt = options[i];
            if (ImGui::Button(opt.label.c_str())) {
                MR_LOG_DEBUG("Popup dialog option chosen: %s", opt.label.c_str());
                if (opt.cb)
                    opt.cb();

                ImGui::CloseCurrentPopup();
                was_option_selected = true;
                break;
            }

            if (i != options.size() - 1)
                ImGui::SameLine();
        }
        ImGui::EndPopup();
    }

    if (!open && !was_option_selected) {
        MR_LOG_DEBUG("Popup dialog closed");
        if (default_cb)
            default_cb();
    }

    return open;
}

void push(std::string label, std::string body, std::vector<DialogOption> options, OptionCb default_cb) {
    push_popup(
        std::make_unique<PopupDialog>(std::move(label), std::move(body), std::move(options), std::move(default_cb)));
}

} // namespace mr::ui::popup::dialog
