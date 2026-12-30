#pragma once
#include "standard/desktop/surface.hpp"

namespace hap::rt::lib::ui::display {
// The AT-SPI bridge owns a stable copy of published labels. It can only
// enqueue an action. The window thread admits it against the current tree.
struct Reader {
    virtual ~Reader() = default;
    virtual int descriptor() = 0;
    virtual void process_requests() = 0;
    virtual void publish(const std::string& window, const std::string& title, Rect frame,
                         const std::vector<Element>& elements) = 0;
    virtual void remove(const std::string& window) = 0;
};
std::unique_ptr<Reader> screen_reader(std::deque<Input>& input);
} // namespace hap::rt::lib::ui::display
