#include "scheduled.hpp"

#include <queue>
#include <utility>

namespace mr::ui::scheduled {

std::queue<ActionCb> q;

void begin() {
    q = {};
}

void push(ActionCb action) {
    q.push(std::move(action));
}

void end() {
    while (!q.empty()) {
        q.front()();
        q.pop();
    }
}

} // namespace mr::ui::scheduled
