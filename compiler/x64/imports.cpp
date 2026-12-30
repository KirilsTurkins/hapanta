#include "x64/imports.hpp"
#include "x64/encoder.hpp"
#include "machine/imports.hpp"

namespace hap::x64 {
namespace {
// The resource passes a handle, a borrowed buffer address, its byte
// capacity and a completed-length pointer. No address enters Hapanta.
// A POSIX provider implements this exact signature. Windows imports
// instead need their native parameter layout and failure convention.
class Adapter final : public Encoder {
  public:
    explicit Adapter(obj::Image& out) : Encoder(out) {}
    void generate(const host::Import& api) {
#ifndef _WIN32
        start(std::string(api.symbol));
        // A tail jump leaves the caller's unwind state unchanged.
        byte(0xe9);
        transfer(machine::provider(api));
#else
        const auto symbol = std::string(api.symbol), external = std::string(api.external);
        const auto begin = start(symbol);
        using enum host::Abi;
        if (api.abi == query_i64 || api.abi == close_handle || api.abi == flush_handle) {
            if (api.abi == query_i64)
                emit({0x48, 0x89, 0xd1}); // mov rcx,rdx
            emit({0xff, 0x25});           // jmp [rip + import]
            ref(external);
            return;
        }
        // Shadow space plus a fifth argument or alignment slot.
        adjust(40, true);
        const auto prologue = static_cast<uint8_t>(bytes.size() - begin);
        switch (api.abi) {
        case store_u64:
            emit({0x48, 0x89, 0xd1}); // mov rcx,rdx
            break;
        case read_buffer:
        case write_buffer:
            emit({0x48, 0xc7, 0x44, 0x24, 0x20, 0, 0, 0, 0}); // synchronous, no OVERLAPPED
            break;
        default:
            throw std::logic_error("unknown system ABI");
        }
        emit({0xff, 0x15}); // call [rip + import]
        ref(external);
        if (api.abi == store_u64)
            emit({0xb8, 1, 0, 0, 0}); // void has no failure result
        adjust(40, false);
        byte(0xc3);
        image.frame(symbol, bytes.size() - begin, prologue, 40);
#endif
    }
};
} // namespace
void emit_imports(obj::Image& image, const ir::Program& program) {
    const auto used = machine::imports(program);
    Adapter adapter(image);
    for (size_t i = 0; i < used.size(); ++i)
        if (used[i])
            adapter.generate(host::imports[i]);
}
} // namespace hap::x64
