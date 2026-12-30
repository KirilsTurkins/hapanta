#include <hapanta/native.hpp>
#include "common/device/select.hpp"
#include "core/value.hpp"
#include "core/debug.hpp"
#include "platform/process.hpp"
#include "common/console_encoding.hpp"

#include <cstring>
#include <iostream>
#include <charconv>

using namespace hap;
using namespace hap::rt;
extern "C" P hapanta_entry(P, P, P, Site);

namespace {
// Only the pre-entry guard can signal the launcher. Ordinary application
// exits, including codes 3 and 4, must never replay user code. The optional
// GPU is the only resource for which the old CPU implementation is safe.
enum class Admission : int { ready = 0, cpu = 3, device = 4 };

Admission admit_image() {
    const auto* descriptor = hapanta_requirements();
    if (descriptor[4] == 2)
        return native::compatible() ? Admission::ready : Admission::cpu;
    constexpr auto variable = "HAPANTA_STARTUP_EVENT";
    char value[24]{};
    const auto size = GetEnvironmentVariableA(variable, value, sizeof(value));
    HANDLE event = nullptr;
    if (size && size < sizeof(value)) {
        _putenv_s(variable, "");
        uintptr_t handle = 0;
        const auto result = std::from_chars(value, value + size, handle, 16);
        DWORD flags{};
        if (result.ec == std::errc{} && result.ptr == value + size && handle &&
            GetHandleInformation(reinterpret_cast<HANDLE>(handle), &flags) && (flags & HANDLE_FLAG_INHERIT))
            event = reinterpret_cast<HANDLE>(handle);
    }
    auto state = native::compatible() ? Admission::ready : Admission::cpu;
    if (state == Admission::ready && event) {
        device::Targets compiled{};
        std::memcpy(&compiled, descriptor + 36, sizeof(compiled));
        if (compiled != device::Targets{} && !device::Selection{device::Visible{}}.matches(compiled))
            state = Admission::device;
    }
    const bool announced = state != Admission::ready && event && SetEvent(event);
    if (event)
        CloseHandle(event);
    if (state != Admission::ready && !announced)
        std::cerr << "Execution domain changed. Rebuild on this machine.\n";
    return state;
}
} // namespace

int wmain(int argc, wchar_t** argv) try {
    static const ConsoleEncoding encoding;
    if (const auto admission = admit_image(); admission != Admission::ready)
        return static_cast<int>(admission);
    _mm_setcsr(0x1f80); // nearest, exceptions masked, gradual underflow
    for (int i = 1; i < argc; ++i) {
        auto len =
            WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, argv[i], -1, nullptr, 0, nullptr, nullptr);
        if (!len)
            throw std::invalid_argument("invalid command-line text");
        std::string arg(static_cast<size_t>(len), '\0');
        WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, argv[i], -1, arg.data(), len, nullptr, nullptr);
        arg.pop_back();
        arguments.push_back(std::move(arg));
    }
    init_debugger();
    DebugFrame frame;
    (void)hapanta_entry(nullptr, nullptr, nullptr, nullptr);
    if (arena.passed)
        std::cout << arena.passed << " passed\n";
    return exit_status;
} catch (const std::exception& e) {
    if (!arena.test.empty())
        std::cerr << "FAIL  " << arena.test << '\n';
    std::cerr << e.what() << '\n';
    return 1;
}
