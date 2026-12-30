#pragma once

#include "x64/value_plan.hpp"
#include "object/image.hpp"
#include "common/value_node.hpp"
#include <array>
#include <optional>

namespace hap::x64::value_code {
// Rank one, then one native-sized length. The ordinary entry uses
// the same length-delimited representation, including embedded NULs.
inline constexpr size_t literal_header = 1 + sizeof(size_t);
inline constexpr size_t literal_limit = 64;
using TextEntries = std::array<std::string_view, literal_limit>;
Step sequence(const ir::Instruction&);
std::optional<TextEntries> text_entries(const Step& literal);

class LiteralPool {
    using Layout = rt::transient::Layout;
    // The string symbol identifies the original packed array. Its
    // element type is separate, so equally sized payloads may differ.
    std::map<std::pair<Layout, std::string>, std::string> arrays;
    // An empty symbol denotes a scalar word. A reference includes the
    // full addend, so distinct entries of one text vector stay distinct.
    using Member = std::pair<std::string, Word>;
    using Record = std::pair<std::string, std::vector<Member>>;
    std::map<Record, std::string> records;
    std::string record(obj::Image&, Record, uint16_t recovery);
    unsigned pool_records(obj::Image&, const ir::Function&, Steps&);
    static void literal_address(Step&, std::string, size_t offset = 0);
    std::string vector(obj::Image&, const Step&);
    unsigned observations(obj::Image&, const ir::Function&, Steps&);

  public:
    struct Stats {
        unsigned dimensions = 0, vectors = 0, folded = 0, records = 0;
    };
    Stats collect(obj::Image&, const ir::Function&, Steps&);
};
} // namespace hap::x64::value_code
