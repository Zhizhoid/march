#include "logs.hpp"

#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <mrcommon.hpp>
#include <mrfs.hpp>
#include <mrlogs.hpp>

namespace mr::logs::logfile {

static constexpr const char *LOG_FILE_DIR_RPATH = "logs/";
static constexpr const char *LOG_FILE_NAME = "march.log";

static constexpr uint64_t LOG_FILE_SIZE_MAX = 1024 * 1024 * 10; /* 10 MiB */
static constexpr size_t LOG_FILE_BACKUP_COUNT_MAX = 3;

std::ofstream fout;
uint64_t log_file_size_estimate;

static std::filesystem::path get_log_file_path(size_t backup_idx) {
    std::string name;

    if (backup_idx == 0)
        name = LOG_FILE_NAME;
    else
        name = std::format("{}.{}", LOG_FILE_NAME, backup_idx);

    return fs::resolve_rpath(LOG_FILE_DIR_RPATH) / fs::to_path(name);
}

static Status open_log_file(std::filesystem::path path) {
    try {
        if (std::filesystem::exists(path))
            log_file_size_estimate = std::filesystem::file_size(path);
        else
            log_file_size_estimate = 0;

        std::filesystem::path path_dir = path;
        path_dir.remove_filename();
        std::filesystem::create_directories(path_dir);
    } catch (const std::filesystem::filesystem_error &e) {
        std::cerr << "Failed to open log file: " << e.what() << std::endl;
        return Status::ERROR;
    }

    fout = std::ofstream(path, std::ios::app);

    if (!fout) {
        std::cerr << "Failed to open log file" << std::endl;
        return Status::ERROR;
    }

    return Status::OK;
}

static Status close_log_file() {
    if (!fout.is_open())
        return Status::OK;

    fout.close();
    if (fout.fail()) {
        std::cerr << "Failed to close log file" << std::endl;
        return Status::ERROR;
    }

    return Status::OK;
}

static Status rotate_error_fallback() {
    return open_log_file(get_log_file_path(0));
}

static Status rotate() {
    MR_LOG_DEBUG("Rotating log files");

    if (close_log_file() != Status::OK) {
        rotate_error_fallback();
        return Status::ERROR;
    }

    try {
        auto path_oldest = get_log_file_path(LOG_FILE_BACKUP_COUNT_MAX);
        if (std::filesystem::exists(path_oldest)) {
            MR_LOG_DEBUG("Removing oldest log file: %s", fs::to_utf8(path_oldest).c_str());
            std::filesystem::remove(path_oldest);
        }

        for (int backup_idx = (int)LOG_FILE_BACKUP_COUNT_MAX - 1; backup_idx >= 0; backup_idx--) {
            auto path_cur = get_log_file_path(backup_idx);
            if (!std::filesystem::exists(path_cur))
                continue;

            auto path_new = get_log_file_path(backup_idx + 1);

            MR_LOG_DEBUG("Renaming log file: %s -> %s", fs::to_utf8(path_cur).c_str(), fs::to_utf8(path_new).c_str());
            std::filesystem::rename(path_cur, path_new);
        }
    } catch (const std::filesystem::filesystem_error &e) {
        std::cerr << "Failed to rotate log files: " << e.what() << std::endl;
        rotate_error_fallback();
        return Status::ERROR;
    }

    if (open_log_file(get_log_file_path(0)) != Status::OK)
        return Status::ERROR;

    return Status::OK;
}

static bool need_rotate() {
    return log_file_size_estimate > LOG_FILE_SIZE_MAX;
}

Status init() {
    auto path = get_log_file_path(0);
    if (open_log_file(path) != Status::OK)
        return Status::ERROR;

    if (need_rotate() && rotate() != Status::OK) {
        close_log_file();
        return Status::ERROR;
    }

    return Status::OK;
}

void deinit() {
    close_log_file();
}

Status write_line(std::string_view str) {
    /* in reality real log file size may exceed LOG_FILE_SIZE_MAX, 1) because the last written log may be larger than
     * the remaining size, 2) because '\n' may be turned into '\r\n' */
    log_file_size_estimate += str.size() + 1; /* +1 for '\n */
    fout << str << '\n';

    if (!fout) {
        std::cerr << "Failed to write to log file" << std::endl;
        return Status::ERROR;
    }

    if (need_rotate() && rotate() != Status::OK)
        return Status::ERROR;

    return Status::OK;
}

Status flush() {
    fout.flush();

    if (!fout) {
        std::cerr << "Failed to flush log file" << std::endl;
        return Status::ERROR;
    }

    return Status::OK;
}

} // namespace mr::logs::logfile
