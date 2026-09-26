#include "diag.hpp"
#include <algorithm>
#include <chrono>
#include <logs.hpp>

using namespace std::chrono_literals;

namespace diag {

static int target_fps = 0;

void init(int target_fps) {
    diag::target_fps = target_fps;
}

void update_fps() {
    /* TODO: calculate average over report time interval instead of instant */
    constexpr double MIN_FRAME_TIME = 0.000'000'001;
    constexpr auto FPS_REPORT_INTERVAL = 1s;

    static thread_local auto prev_time = std::chrono::high_resolution_clock::now();
    static thread_local auto prev_report_time = prev_time;

    auto cur_time = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> elapsed = cur_time - prev_time;

    double frame_time = elapsed.count();
    double fps_instant = 1.0 / std::max(frame_time, MIN_FRAME_TIME);

    if (cur_time - prev_report_time > FPS_REPORT_INTERVAL) {
        prev_report_time += FPS_REPORT_INTERVAL; /* not working */
        logs::log(logs::Level::Debug, "FPS (instant): %f (target: %d), Frame time: %f", fps_instant, target_fps,
                  frame_time);
    }

    prev_time = cur_time;
}

} // namespace diag
