#include "transform/optimize.hpp"

#include <algorithm>

namespace hap::transform {
namespace {
using namespace ir;

// Only inert construction of a primitive or a built-in form may appear
// between these calls. A general expression on the left could fail before
// the rank check or perform an effect and must retain the original order.
void fold_layouts(Function& f, Program& program) {
    std::vector<unsigned> users(f.values + 1);
    for (const auto& op : f.code)
        for (const auto& arg : op.args)
            if (arg.kind == Arg::Kind::value)
                ++users[arg.id()];
    std::vector<Instruction> out;
    out.reserve(f.code.size());
    for (auto& op : f.code) {
        const bool pack = op.target == "hp_reverse_rows";
        if ((pack || op.target == "hp_decode") && !out.empty()) {
            auto pos = out.size() - 1;
            const auto construct = pack ? "hp_function" : "hp_form";
            if (pos && out[pos].target == construct && out[pos].result == op.args[0].id())
                --pos;
            const auto& prior = out[pos];
            const auto used = prior.result == op.args[1].id() && users[prior.result] == 1;
            if (!pack && used && pos + 2 == out.size() && users[out.back().result] == 1) {
                const auto& target = out.back().args[0].text;
                if (prior.target == "hp_byte_select" && target == "text") {
                    auto sites = prior.args[3].text + '\0' + op.args[3].text;
                    op.target = "hp_byte_select_text";
                    op.args = prior.args;
                    op.args[3] = Arg::str(sites);
                    out.resize(pos);
                    out.push_back(std::move(op));
                    program.notes.push_back(f.title + "  encode selected scalars directly into text");
                    continue;
                }
                if (prior.target == "hp_decode" && (target == "char" || target == "u32") && pos &&
                    out[pos - 1].target == "hp_form" && out[pos - 1].args[0].text == "text" &&
                    out[pos - 1].result == prior.args[0].id() && users[out[pos - 1].result] == 1) {
                    op.target = "hp_utf8_points";
                    op.args[1] = prior.args[1];
                    op.args[2] = prior.args[3];
                    auto form = std::move(out.back());
                    out.resize(pos - 1);
                    out.push_back(std::move(form));
                    out.push_back(std::move(op));
                    program.notes.push_back(f.title + "  decode UTF-8 directly to scalar words");
                    continue;
                }
            }
            const bool bits = !pack && prior.target == "hp_pack_bytes";
            if ((bits || prior.target == (pack ? "hp_pack_bytes" : "hp_reverse_rows")) && used) {
                if (bits) {
                    op.target = "hp_reinterpret";
                    op.args[1] = prior.args[1];
                    op.args[2] = prior.args[3];
                } else if (pack) {
                    op.target = "hp_pack_little";
                    op.args = prior.args;
                } else {
                    op.target = "hp_decode_little";
                    op.args[1] = prior.args[1];
                    op.args[2] = prior.args[0];
                    op.args[3] = Arg::str(prior.args[3].text + '\0' + op.args[3].text);
                }
                out.erase(out.begin() + static_cast<ptrdiff_t>(pos));
                program.notes.push_back(f.title +
                                        (bits ? "  direct word reinterpretation"
                                              : "  little-endian layout without an intermediate reversal"));
            }
        }
        out.push_back(std::move(op));
    }
    f.code = std::move(out);
}
} // namespace

void binary_layouts(ir::Program& program) {
    std::string symbol;
    for (auto& fn : program.functions) {
        if (std::any_of(fn.code.begin(), fn.code.end(), [](const auto& op) {
                return op.target == "hp_reverse_rows" || op.target == "hp_pack_bytes" ||
                       op.target == "hp_decode";
            }))
            fold_layouts(fn, program);
        std::vector<bool> text(fn.values + 1), checked_text(fn.values + 1);
        for (auto& op : fn.code) {
            if (op.target == "hp_form" && op.args[0].text == "text")
                text[op.result] = true;
            if (op.target == "hp_check" && text[op.args[1].id()])
                checked_text[op.result] = true;
            const bool pack = op.target == "hp_pack_bytes";
            // A checked scalar text cannot require a byte swap. Its
            // immutable UTF-8 bytes can be borrowed by read-only users.
            if (pack && checked_text[op.args[1].id()])
                continue;
            // Decoding into text takes a Unicode path for every input.
            // Neither this path nor radix decoding can call a swap kernel.
            if (!pack &&
                (op.target != "hp_decode" || text[op.args[0].id()] || fn.integers.contains(op.args[0].id())))
                continue;
            if (symbol.empty()) {
                auto& k = program.kernels.emplace_back();
                k.type = Element::u8;
                k.algorithm = Algorithm::swap_bytes;
                k.monad = true;
                k.symbol = symbol = "$binary_swap";
            }
            op.target = pack ? "hp_pack_swap" : "hp_decode_swap";
            op.args[2] = Arg::addr(symbol);
        }
    }
}
} // namespace hap::transform
