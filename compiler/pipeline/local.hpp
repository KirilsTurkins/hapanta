#pragma once

#include "hir/program.hpp"
#include "machine/generate.hpp"

#include <functional>
#include <map>

namespace hap::pipeline {
enum class Entry { application, tests, kernels };
struct Options {
    Entry entry = Entry::application;
    bool optimize = true;
    bool release_arrays = true;
    bool debug = false;
    bool managed = false;
    device::Mode device_mode = device::Mode::automatic;
    // A read-only view of verified application or test IR. Its lifetime
    // ends when the callback returns. Kernel exports have no such stage.
    std::function<void(const ir::Program&)> before;
};
inline obj::Bytes object_bytes(const obj::Image& image) {
#ifdef _WIN32
    return obj::coff(image);
#elif defined(__APPLE__)
    return obj::macho(image);
#else
    return obj::elf(image);
#endif
}
struct NativeProgram {
    ir::Program program;
    obj::Image image;
    machine::Report report;
    obj::Bytes object() const {
        return object_bytes(image);
    }
};

using Settings = std::map<std::string, std::string>;
struct Launch {
    const Settings& grants;
    const Settings& resources;
};

// Compilation always requires a checked application and a locally
// validated machine. The publication path has neither of these outputs.
ir::Program prepare(const hir::Program&, Launch, const Options&, const machine::LocalMachine&);
NativeProgram compile(const hir::Program&, Launch, const Options&, const machine::LocalMachine&);
} // namespace hap::pipeline
