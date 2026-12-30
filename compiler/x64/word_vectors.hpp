#pragma once

#include "x64/pack.hpp"

namespace hap::x64 {
namespace words {
struct Plan;
}
// Optional AVX2 prefix to the checked scalar map. Both leave R10 at
// the first unprocessed element, so a failed vector replays in order.
class WordVectors : public Pack {
    unsigned frame_space = 0, scratch = 0;
    uint8_t allocation_end = 0;
    std::vector<obj::RegisterSave> saves;
    void read_lanes(unsigned dst, unsigned width, bool left, bool two);
    void store_lanes(unsigned src, unsigned width, unsigned output);
    void blocks(const words::Plan& p, unsigned output, bool two, bool advance_left);

  protected:
    bool zero_broadcast = false;
    Memory scalar_home(unsigned index) const {
        return Memory::stack(frame_space + (index + 1) * 8);
    }
    explicit WordVectors(obj::Image& os) : Pack(os) {}
    bool vector_words(const ir::Recurrence& k, size_t begin);
    void stride(unsigned offset, bool left);
    void end_words(const std::string& symbol, size_t begin);
};
} // namespace hap::x64
