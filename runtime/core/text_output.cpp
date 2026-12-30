#include "core/text_output.hpp"
#include "core/recycle.hpp"

namespace hap::rt::detail {
V text_output(size_t length) {
    if (!Generated<Strings>::eligible(length))
        return text(std::string(length, '\0'));
    return {Kind::text, {}, false, Generated<Strings>::acquire(length)};
}
} // namespace hap::rt::detail
