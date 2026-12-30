#pragma once

#include "standard/storage/fixture.hpp"
#include "standard/system/system.hpp"
namespace hap::rt::lib {
inline V instant(Integer n) {
    return tag("unixNanoseconds", int_value(std::move(n)));
}
inline V duration(Integer n) {
    return tag("nanoseconds", int_value(std::move(n)));
}
inline Integer nanos(const V& x) {
    return whole(field(x, "nanoseconds"));
}
inline Integer unix_ns(const V& x) {
    return whole(field(x, "unixNanoseconds"));
}
struct Clock final : SystemPort {
    V dispatch(const host::Import&, SystemCall, const V&) override;
    V read(const host::Import&, SystemCall, const V&, Site destination, bool& mapped);
    static bool physical(SystemCall call, uint64_t& bits) {
        return call(nullptr, &bits, sizeof(bits), nullptr) != 0;
    }
    std::shared_ptr<Lease> life;
    std::shared_ptr<Journal> log;
    bool logical = false;
    bool timer = false;
    std::mutex guard;
    Integer wall, tick;
    Integer sample();
    void sleep(const Integer& ns);
};
std::shared_ptr<Clock> clock_port(const V& x, bool timer);
} // namespace hap::rt::lib
