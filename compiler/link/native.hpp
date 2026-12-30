#pragma once

#include "artifact/bytes.hpp"
#include "link/platform.hpp"
#include "release/file.hpp"
#include "pipeline/local.hpp"

#include <utility>

namespace hap::linker {
struct Product {
    artifact::Bytes image;
    machine::Report report;
    artifact::Digest instructions;
    uint32_t contract_offset{};
    std::string profile;
    std::vector<std::string> imports;
};

// The caller may only select an archive from this compiler build. No
// application-supplied symbols, target flags or search paths are accepted.
std::string_view select(const release::Application&);
std::string filename(std::string_view profile);
Product develop(pipeline::NativeProgram&& binary, bool window, const release::Application* app,
                const std::filesystem::path& toolchain, const machine::LocalMachine&);

// Inspection returns only owned, checked runtime sections. The transport
// bytes can be released before we allocate the application IR. Linking
// consumes the sections together with one locally generated object.
class VerifiedSupport {
    Platform platform_;
    explicit VerifiedSupport(Platform platform) : platform_(std::move(platform)) {}
    friend VerifiedSupport inspect(const release::Application&, artifact::View);

  public:
    VerifiedSupport(VerifiedSupport&&) = default;
    Product link(pipeline::NativeProgram binary, const machine::LocalMachine&) &&;
};
VerifiedSupport inspect(const release::Application&, artifact::View support);
} // namespace hap::linker
