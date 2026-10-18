#include <mrdiag.hpp>

#include <chrono>
#include <mrlogs.hpp>

using namespace std::chrono_literals;

namespace diag {

static int target_fps = 0;

void init(int target_fps) {
    diag::target_fps = target_fps;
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
        logs::log(logs::Level::Debug, "FPS: %d (target: %d), Frame time: %f", fps, target_fps, frame_time);
    }
}

} // namespace diag
