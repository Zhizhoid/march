#include "ui.hpp"

#include <format>
#include <imgui.h>

namespace mr::ui {

/* Should be called before opening a native dialog. Must used in pair with nfd_op_end(). */
/* This, together with nfd_op_end(), helps avoid keys being stuck due to focus changing to the native dialog window. */
void nfd_op_begin() {
    ImGuiIO &io = ImGui::GetIO();
    io.SetAppAcceptingEvents(false);
}

/* Should be called after opening a native dialog. Must used in pair with nfd_op_begin().*/
/* see nfd_op_begin() comment */
void nfd_op_end() {
    ImGuiIO &io = ImGui::GetIO();
    io.ClearInputKeys();
    io.ClearEventsQueue();
    io.SetAppAcceptingEvents(true);
}

NativeDialogResult handle_nfd_result(nfdresult_t result, const NFD::UniquePath &nfd_path, std::string &path,
                                     std::string &error) {
    switch (result) {
    case NFD_ERROR: {
        const char *nfd_error = NFD::GetError();
        error = (nfd_error == NULL ? "Unknown error" : nfd_error);
        return NativeDialogResult::ERROR;
    }
    case NFD_OKAY:
        path = nfd_path.get();
        return NativeDialogResult::OK;
    case NFD_CANCEL:
        return NativeDialogResult::CANCEL;
    }

    error = std::format("Unknown result code: {}", (int)result);
    return NativeDialogResult::ERROR;
}

} // namespace mr::ui
