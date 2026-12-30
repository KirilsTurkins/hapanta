#pragma once

#include "common/product_norm.hpp"
#include <string>

namespace hap::ir {
struct ProductNorm {
    static constexpr auto entry = "hp_try_product_norm";
    bool integer = false;
    bool valid() const {
        return true;
    }
    bool dyad() const {
        return true;
    }
    std::string metadata() const {
        return {};
    }
    uint64_t layout() const {
        return integer ? norm::as_integer : 0;
    }
};
} // namespace hap::ir
