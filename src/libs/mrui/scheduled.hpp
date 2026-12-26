#pragma once

#include <functional>

namespace mr::ui::scheduled {

using ActionCb = std::function<void()>;

void begin();
void push(ActionCb action);
void end();

} // namespace mr::ui::scheduled
