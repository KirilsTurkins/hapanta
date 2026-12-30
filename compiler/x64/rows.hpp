#pragma once

#include "x64/pack.hpp"
#include "x64/generate.hpp"

#include <array>

namespace hap::x64 {
class RowTiles : public Pack {
  protected:
    enum class Formula { sum, square, dot, paired, weighted };
    static bool shared(Formula f) {
        return f == Formula::dot || f == Formula::weighted;
    }
    size_t tiles(Formula);
    void scalar_rows(Formula);

  public:
    explicit RowTiles(obj::Image& out) : Pack(out) {}
    void write(const ir::Kernel&, Target, Report&);

  private:
    // r9 = row stride in bytes, rax = three strides.
    static Memory row(unsigned base, unsigned i) {
        return {base, !i ? -1 : i == 3 ? 0 : 9, unsigned(i == 2), 0, {}};
    }
    std::array<unsigned, 16> regs{};
    unsigned producer = 0;
    bool squared = false, weight_first = false;
    void strides();
    void transpose_tile(Formula);
    void consume(Formula, unsigned, bool);
};
} // namespace hap::x64
