#include <hapanta/native.hpp>
#include "core/value.hpp"
#include "core/debug.hpp"
#include "platform/process.hpp"

#include <iostream>
#include <csignal>

namespace hap::rt {
HAP_ENTRY P hapanta_entry(P, P, P, Site);
} // namespace hap::rt

int main(int argc, char** argv) try {
    using namespace hap::rt;
    if (!hap::native::compatible()) {
        std::cerr << "Execution domain changed. Rebuild on this machine.\n";
        return 3;
    }
    // A disconnected pipe reports a write failure through the source
    // or sink contract instead of terminating the application.
    std::signal(SIGPIPE, SIG_IGN);
    hap::native::detail::set_fp_control(hap::native::detail::default_fp_control);
    for (int i = 1; i < argc; ++i)
        arguments.emplace_back(argv[i]);
    init_debugger();
    DebugFrame frame;
    (void)hapanta_entry(nullptr, nullptr, nullptr, nullptr);
    if (arena.passed)
        std::cout << arena.passed << " passed\n";
    return exit_status;
} catch (const std::exception& e) {
    if (!hap::rt::arena.test.empty())
        std::cerr << "FAIL  " << hap::rt::arena.test << '\n';
    std::cerr << e.what() << '\n';
    return 1;
}
