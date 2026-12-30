#include "transform/byte_domain.hpp"

#include <cstring>

namespace hap::transform {
namespace {
using namespace ir;
enum class Kind { none, list, bytes, box, integer, vector };
struct Value {
    Kind kind = Kind::none;
    std::string bytes;
    std::vector<uint64_t> integers;
};

// Work only with small, concrete positional vectors. The scalar proof
// in byte_domain.hpp handles guards, boolean logic and checked arithmetic.
struct Fragments {
    std::vector<Value> values;
    explicit Fragments(size_t n) : values(n) {}
    void reset() {
        for (auto& v : values) {
            v.kind = Kind::none;
            v.bytes.clear();
            v.integers.clear();
        }
    }
    bool literal(const Instruction& op, Value& out) {
        const auto& raw = op.args[0].text;
        if (raw.size() < 9 || raw[0] != 1)
            return false;
        uint64_t count;
        std::memcpy(&count, raw.data() + 1, sizeof(count));
        const auto& type = op.args[2].text;
        if (type == "u8" && count <= 256 && raw.size() == 9 + count) {
            out.kind = Kind::bytes;
            out.bytes = raw.substr(9);
        } else if (type == "ℤ" && count && count <= 8 && raw.size() == 9 + 8 * count) {
            out.kind = Kind::vector;
            out.integers.resize(static_cast<size_t>(count));
            std::memcpy(out.integers.data(), raw.data() + 9, raw.size() - 9);
        } else
            return false;
        return true;
    }
    bool other(const Instruction& op, int right) {
        auto slot = [&](const Arg& x) -> const Value& {
            return values.at(x.kind == Arg::Kind::value ? x.id() : 0);
        };
        auto& out = values.at(op.result);
        const auto& a = slot(op.args[0]);
        const auto& b = slot(op.args[1]);
        const auto& t = op.target;
        const bool byte = right >= 0 && right <= 255;
        const bool monad = op.args[0].kind == Arg::Kind::null;
        if (t == "hp_array_literal")
            return literal(op, out);
        if (t == "hp_text" && op.args[1].bits == 2 && op.args[0].text.size() <= 256 &&
            op.args[0].text.find('\0') == std::string::npos) {
            out.kind = Kind::bytes;
            out.bytes = op.args[0].text;
        } else if (t == "hp_push" && (monad || a.kind == Kind::list) && byte && a.bytes.size() < 8) {
            out.kind = Kind::list;
            out.bytes = a.bytes + static_cast<char>(right);
        } else if (t == "hp_stack" && a.kind == Kind::list) {
            out.kind = Kind::bytes;
            out.bytes = a.bytes;
        } else if (t == "hp_widen" && monad && byte) {
            out.kind = Kind::integer;
            out.integers.push_back(static_cast<unsigned>(right));
        } else if (t == "hp_encode" && a.kind == Kind::vector && b.kind == Kind::integer) {
            auto n = b.integers.front();
            out.kind = Kind::vector;
            out.integers.resize(a.integers.size());
            for (size_t i = a.integers.size(); i-- > 0;) {
                const auto base = a.integers[i];
                if (base < 2 || base > 256)
                    return false;
                out.integers[i] = n % base;
                n /= base;
            }
            if (n)
                return false;
        } else if (t == "hp_select" && a.kind == Kind::bytes && b.kind == Kind::vector &&
                   op.args[2].text.empty()) {
            out.kind = Kind::bytes;
            for (auto i : b.integers) {
                if (i >= a.bytes.size())
                    return false;
                out.bytes.push_back(a.bytes[static_cast<size_t>(i)]);
            }
        } else if (t == "hp_join" && a.kind == Kind::bytes && b.kind == Kind::bytes &&
                   a.bytes.size() + b.bytes.size() <= 8) {
            out.kind = Kind::bytes;
            out.bytes = a.bytes + b.bytes;
        } else if (t == "hp_box" && monad && b.kind == Kind::bytes) {
            out.kind = Kind::box;
            out.bytes = b.bytes;
        } else
            return false;
        return true;
    }
    bool append(ByteMap& k, Id id, int) {
        const auto& data = values.at(id);
        if (data.kind != Kind::box || data.bytes.size() > 8)
            return false;
        k.mode = ByteMode::expansion;
        k.widths.push_back(static_cast<uint8_t>(data.bytes.size()));
        k.table.append(data.bytes).append(8 - data.bytes.size(), '\0');
        return true;
    }
};
} // namespace

std::optional<ir::ByteMap> byte_expansion(const ir::Function& body) {
    if (body.values > 512 || std::ranges::none_of(body.code, [](auto& op) { return op.target == "hp_box"; }))
        return {};
    Fragments proof(body.values + 1);
    return domain::prove(body, proof);
}

// Keep the mapper and merge verb for exact diagnostic replay. They
// move past only the private construction of the reduction parameters.
void expand_chunks(ir::Program& program) {
    std::map<std::string, const ByteMap*, std::less<>> maps;
    for (auto& k : program.byte_maps)
        if (k.mode == ByteMode::expansion)
            maps.emplace(k.symbol, &k);
    if (maps.empty())
        return;
    for (auto& fn : program.functions) {
        if (fn.byte_chunks.empty())
            continue;
        std::vector<unsigned> users(fn.values + 1);
        for (auto& op : fn.code)
            for (auto& a : op.args)
                if (a.kind == Arg::Kind::value)
                    ++users[a.id()];
        std::vector<Instruction> code;
        for (auto& op : fn.code) {
            if ((op.target == "hp_join_fold" || op.target == "hp_join_tree") && code.size() >= 2 &&
                op.args[0].kind == Arg::Kind::null && op.args[4].text == "boxed") {
                const auto& map = code[code.size() - 2];
                const auto& params = code.back();
                auto symbol = fn.byte_chunks.find(map.result);
                if (symbol != fn.byte_chunks.end() && map.target == "hp_call" &&
                    map.result == op.args[1].id() && !map.args[1].id() && users[map.result] == 1 &&
                    params.target == "hp_with" && !params.args[0].id() && params.result == op.args[2].id() &&
                    params.args[2].text == "verb") {
                    const auto& k = *maps.at(symbol->second);
                    op.target = op.target == "hp_join_tree" ? "hp_expand_tree" : "hp_expand_fold";
                    op.args = {map.args[0],
                               map.args[2],
                               Arg::value(params.result),
                               Arg::str(map.args[3].text + '\0' + op.args[3].text),
                               Arg::addr(k.symbol),
                               Arg::imm(k.dimensions())};
                    code.erase(code.end() - 2);
                    program.notes.push_back(fn.title + "  variable byte output " + k.symbol);
                }
            } else if (op.target == "hp_utf8" || op.target == "hp_decode") {
                // Both the checked UTF-8 conversion and text ⊥ can consume
                // a proved ASCII output. The latter has a literal form
                // between the open and decode and returns untagged text.
                const bool direct = op.target == "hp_decode";
                const size_t count = direct ? 3 : 2;
                if (code.size() >= count) {
                    const auto& expand = code[code.size() - count];
                    const auto& open = code[code.size() - count + 1];
                    const auto& form = code.back();
                    const bool text = direct ? form.target == "hp_form" && form.args[0].text == "text" &&
                                                   form.result == op.args[0].id() && users[form.result] == 1
                                             : !op.args[0].id();
                    if (text && open.target == "hp_open" && open.result == op.args[1].id() &&
                        users[open.result] == 1 &&
                        (expand.target == "hp_expand_tree" || expand.target == "hp_expand_fold") &&
                        open.args[1].id() == expand.result && users[expand.result] == 1 &&
                        maps.at(expand.args[4].text)->ascii_fields()) {
                        auto sites = expand.args[3].text + '\0' + open.args[3].text + '\0' + op.args[3].text;
                        if (!direct)
                            sites = op.args[2].text + '\0' + sites;
                        op.target = expand.target + (direct ? "_decode" : "_text");
                        op.args = expand.args;
                        op.args[3] = Arg::str(std::move(sites));
                        code.resize(code.size() - count);
                        program.notes.push_back(fn.title + "  expanded ASCII into final text");
                    }
                }
            }
            code.push_back(std::move(op));
        }
        fn.code = std::move(code);
        fn.byte_chunks.clear();
    }
}
} // namespace hap::transform
