#include "ir/specialization.hpp"
#include "x64/encoder.hpp"
#include "x64/generate.hpp"

#include <cstring>

namespace hap::x64 {
namespace {
// Win64 leaf. RCX/RDX describe one row, R8 advances through private
// output. Return the updated pointer or null for a failed precondition.
class RowCode final : public Encoder {
    using Guard = ir::RowGuard;
    std::vector<size_t> replay;

    void advance(unsigned n) {
        emit({0x49, 0x83, 0xc0});
        byte(n);
    }
    void literal(std::string_view data) {
        while (!data.empty()) {
            auto n = unsigned(std::min<size_t>(8, data.size()));
            emit({0x48, 0xb8});
            for (unsigned i = 0; i < 8; i++)
                byte(i < n ? static_cast<uint8_t>(data[i]) : 0);
            emit({0x49, 0x89, 0x00});
            advance(n);
            data.remove_prefix(n);
        }
    }
    void slice(unsigned first, unsigned count) {
        while (count) {
            unsigned n = count >= 8 ? 8 : count >= 4 ? 4 : count >= 2 ? 2 : 1;
            if (n == 8)
                byte(0x48);
            if (n == 2)
                byte(0x66);
            byte(n == 1 ? 0x8a : 0x8b);
            byte(first < 128 ? 0x41 : 0x81);
            if (first < 128)
                byte(first);
            else
                word(first);
            if (n == 2)
                byte(0x66);
            byte(n == 8 ? 0x49 : 0x41);
            byte(n == 1 ? 0x88 : 0x89);
            byte(0x00);
            advance(n);
            first += n;
            count -= n;
        }
    }
    void finish_row() {
        emit({0x4c, 0x89, 0xc0, 0xc3}); // mov rax,r8; ret
    }
    void guard(const Guard& g) {
        if (g.kind == Guard::Kind::member) {
            obj::Bytes membership(256);
            for (unsigned char c : g.set)
                membership[c] = 1;
            emit({0x4c, 0x8d, 0x1d});
            ref(image.constant(membership, 64));
            emit({0x0f, 0xb6, 0x81});
            word(g.offset);
            emit({0x41, 0x80, 0x3c, 0x03, 0}); // cmp byte ptr [r11+rax],0
        } else {
            emit({0x48, 0x81, 0xfa});
            word(g.offset);
            if (g.kind == Guard::Kind::require) {
                replay.push_back(branch(0x82)); // jb
                return;
            }
        }
        const bool on_zero = (g.kind == Guard::Kind::length) != g.invert;
        auto skip = branch(on_zero ? 0x85 : 0x84);
        literal(g.result);
        finish_row();
        here(skip);
    }
    void map(unsigned offset, const std::string& table) {
        emit({0x4c, 0x8d, 0x1d});
        ref(image.constant(obj::Bytes(table.begin(), table.end()), 64));
        emit({0x41, 0xb9});
        word(offset);
        const auto loop = bytes.size();
        emit({0x42, 0x0f, 0xb6, 0x04, 0x09});       // movzx eax,byte [rcx+r9]
        emit({0x4d, 0x8b, 0x94, 0xc3, 0, 1, 0, 0}); // r10 = [r11+rax*8+256]
        emit({0x41, 0x0f, 0xb6, 0x04, 0x03});       // eax = length
        emit({0x4d, 0x89, 0x10, 0x49, 0x01, 0xc0}); // store the word, add r8,rax
        emit({0x49, 0xff, 0xc1, 0x49, 0x39, 0xd1}); // inc r9; cmp r9,rdx
        resolve(branch(0x82), loop);
    }

  public:
    explicit RowCode(obj::Image& os) : Encoder(os) {}
    void write(const std::string& name, const ir::RowTransform& plan, Report& report) {
        auto begin = start(name);
        for (const auto& g : plan.guards)
            guard(g);
        for (const auto& p : plan.pieces) {
            using Kind = ir::RowPiece::Kind;
            switch (p.kind) {
            case Kind::literal:
                this->literal(p.data);
                break;
            case Kind::slice:
                this->slice(p.offset, p.size);
                break;
            case Kind::map:
                this->map(p.offset, p.data);
                break;
            }
        }
        finish_row();
        for (auto h : replay)
            here(h);
        if (!replay.empty())
            emit({0x31, 0xc0, 0xc3});
        finish();
        report.details.push_back(
            name + "  native text rows, checked fallback  bytes=" + std::to_string(bytes.size() - begin));
    }
};
} // namespace

void emit_native(obj::Image& image, const std::string& name, const ir::RowTransform& plan, Target,
                 Report& report) {
    RowCode(image).write(name, plan, report);
}
} // namespace hap::x64
