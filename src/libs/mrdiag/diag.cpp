#include <mrdiag.hpp>

#include <chrono>
#include <mrlogs.hpp>

using namespace std::chrono_literals;

namespace mr::diag {

static int target_fps = 0;

void    set_target_fps(int _target_fps) {
    target_fps = _target_fps;
}

/**
 * @brief Updates FPS diagnostics state. Must be called every frame.
 *
 * @param fps
 * @param frame_time
 */
void update_fps(int fps, float frame_time) {
    constexpr auto FPS_REPORT_INTERVAL = 1s;
    static thread_local auto next_report_time = std::chrono::steady_clock::now();

    auto cur_time = std::chrono::steady_clock::now();

    if (cur_time >= next_report_time) {
        next_report_time += FPS_REPORT_INTERVAL;
        MR_LOG_DEBUG("FPS: %d (target: %d%s), Frame time: %f", fps, target_fps, (target_fps == 0 ? " (uncapped)" : ""),
                     frame_time);
    }
}

} // namespace mr::diag
