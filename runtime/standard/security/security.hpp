#pragma once
#include "standard/data/scope.hpp"
#include <span>
#include <string_view>

namespace hap::rt::lib {
// Inspect every byte of equal-length inputs. The lengths are public.
bool fixed_equal(std::string_view left, std::string_view right);
struct Entropy final : Opaque {};
bool random_bytes(std::span<unsigned char> data);
std::string random_hex(size_t bytes);
struct Secret final : Opaque {
    std::shared_ptr<Lease> life;
    std::mutex guard;
    std::vector<unsigned char> data;
    void clear() noexcept;
    ~Secret() {
        clear();
    }
};
std::shared_ptr<Secret> credential(const std::string& target);
} // namespace hap::rt::lib
