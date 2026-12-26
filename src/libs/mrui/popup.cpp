#include "popup.hpp"

#include "popup_internal.hpp"
#include "ui.hpp"

#include <imgui.h>
#include <queue>

namespace mr::ui::popup {

static std::queue<std::unique_ptr<Popup>> q;
static bool need_open = false;
static uint64_t unique_id = 0;

void push_popup(std::unique_ptr<Popup> popup) {
    if (q.empty())
        need_open = true;

    q.push(std::move(popup));
}

static bool show_popup(Popup &popup) {

    if (need_open) {
        unique_id++;
    }

    helpers::PushID_u64(unique_id);
    if (need_open) {
        popup.open();
        need_open = false;
    }

    bool open = popup.show();
    helpers::PopID_u64();

    return open;
}

void show_popups() {
    if (q.empty())
        return;

    if (!show_popup(*q.front())) {
        q.pop();

        if (!q.empty())
            need_open = true;
    }
}

} // namespace mr::ui::popup
