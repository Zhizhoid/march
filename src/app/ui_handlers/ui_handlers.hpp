#pragma once

#include <mrrender.hpp>
#include <mrui.hpp>

namespace mr::ui_handlers {

void init(render::Renderer *renderer);
Status event_handler_cb(ui::EventType type, void *data);

} // namespace mr::ui_handlers
