#pragma once

#include <memory>

namespace mr::ui::popup {

class Popup {
  public:
    virtual ~Popup() {};

    virtual void open() = 0;
    virtual bool show() = 0;
};

void push_popup(std::unique_ptr<Popup> popup);

} // namespace mr::ui::popup
