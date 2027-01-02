#include "ui.hpp"

#include "popup.hpp"
#include "scheduled.hpp"

#include <imgui.h>
#include <mrproject.hpp>
#include <mrui.hpp>
#include <nfd.h>
#include <nfd.hpp>
#include <utility>

namespace mr::ui {

/* blocks and waits for user input */
static NativeDialogResult show_native_dialog_project_load(std::string &path, std::string &error) {
    constexpr std::array filters = {
        nfdfilteritem_t{"March project", "march"},
    };

    nfd_op_begin();
    NFD::UniquePath nfd_path;
    nfdresult_t result = NFD::OpenDialog(nfd_path, filters.data(), filters.size());
    nfd_op_end();

    return handle_nfd_result(result, nfd_path, path, error);
}

/* blocks and waits for user input */
/* warns if file already exists (at least on Windows) */
static NativeDialogResult show_native_dialog_project_save_as(std::string &path, std::string &error) {
    constexpr std::array filters = {
        nfdfilteritem_t{"March project", "march"},
    };

    nfd_op_begin();
    NFD::UniquePath nfd_path;
    nfdresult_t result = NFD::SaveDialog(nfd_path, filters.data(), filters.size());
    nfd_op_end();

    return handle_nfd_result(result, nfd_path, path, error);
}

static void project_save_for_real();

void unsaved_changes_confirm_action(std::function<void()> cb) {
    if (!project::get().is_dirty) {
        scheduled::push(std::move(cb));
        return;
    }

    popup::dialog::push("Unsaved changes", "Save changes to file?",
                        {
                            {
                                "Save",
                                [cb] {
                                    scheduled::push(project_save_for_real);
                                    scheduled::push(std::move(cb));
                                },
                            },
                            {
                                "Don't save",
                                [cb] { scheduled::push(std::move(cb)); },
                            },
                            {
                                "Cancel",
                                {},
                            },
                        });
}

static void project_save_as_for_real() {
    std::string path, dialog_error;
    NativeDialogResult dialog_ret = show_native_dialog_project_save_as(path, dialog_error);

    if (dialog_ret == NativeDialogResult::ERROR) {
        MR_LOG_ERROR("Failed to open save as dialog: %s", dialog_error.data());
        popup::msg::push(popup::msg::Level::ERROR, "Failed to open save as dialog: %s", dialog_error.data());
        return;
    }

    if (dialog_ret == NativeDialogResult::CANCEL) {
        MR_LOG_DEBUG("Project save as canceled");
        return;
    }

    EventDataProjectSave evt_data = {
        .path = path,

        .out_error = "Unknown error",
    };

    if (dispatch_event(EventType::PROJECT_SAVE, &evt_data) != Status::OK) {
        popup::msg::push(popup::msg::Level::ERROR, "Failed to save project as: %s", evt_data.out_error.data());
    }
}

void handle_project_save_as() {
    scheduled::push(project_save_as_for_real);
}

static void project_save_for_real() {
    if (!project::get().has_location) {
        project_save_as_for_real();
        return;
    }

    EventDataProjectSave evt_data = {
        .path = "",

        .out_error = "Unknown error",
    };

    if (dispatch_event(EventType::PROJECT_SAVE, &evt_data) != Status::OK) {
        MR_LOG_ERROR("Failed to save project: %s", evt_data.out_error.data());
        popup::msg::push(popup::msg::Level::ERROR, "Failed to save project: %s", evt_data.out_error.data());
    }
}

void handle_project_save() {
    scheduled::push(project_save_for_real);
}

/* TODO: maybe save/load viewport camera transform (also reset to default on "New project") */
static void project_load_for_real() {
    std::string path, dialog_error;
    NativeDialogResult dialog_ret = show_native_dialog_project_load(path, dialog_error);

    if (dialog_ret == NativeDialogResult::ERROR) {
        MR_LOG_ERROR("Failed to show project load dialog: %s", dialog_error.data());
        popup::msg::push(popup::msg::Level::ERROR, "Failed to show project load dialog: %s", dialog_error.data());
        return;
    }

    if (dialog_ret == NativeDialogResult::CANCEL) {
        MR_LOG_DEBUG("Project load canceled");
        return;
    }

    EventDataProjectLoad evt_data = {
        .path = path,

        .out_error = "Unknown error",
    };

    if (dispatch_event(EventType::PROJECT_LOAD, &evt_data) != Status::OK) {
        MR_LOG_ERROR("Failed to load project: %s", evt_data.out_error.data());
        popup::msg::push(popup::msg::Level::ERROR, "Failed to load project: %s", evt_data.out_error.data());
    }
}

void handle_project_load() {
    unsaved_changes_confirm_action(project_load_for_real);
}

static void project_new_for_real() {
    dispatch_event(EventType::PROJECT_NEW, NULL);
}

void handle_project_new() {
    unsaved_changes_confirm_action(project_new_for_real);
}

static void project_reload_for_real() {
    EventDataProjectReload evt_data = {
        .out_error = "Unknown error",
    };

    if (dispatch_event(EventType::PROJECT_RELOAD, &evt_data) != Status::OK) {
        MR_LOG_ERROR("Failed to reload project: %s", evt_data.out_error.data());
        popup::msg::push(popup::msg::Level::ERROR, "Failed to reload project: %s", evt_data.out_error.data());
    }
}

void handle_project_reload() {
    unsaved_changes_confirm_action(project_reload_for_real);
}

} // namespace mr::ui
