#include "driver/release.hpp"

#include "artifact/json.hpp"
#include "driver/link.hpp"
#include "driver/process.hpp"
#include "link/native.hpp"
#include "syntax/source.hpp"
#include "toolchain.hpp"
#include "bundle.inc"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <compressapi.h>

#include <iostream>
#include <sstream>
#include <utility>

namespace hap::driver {
namespace fs = std::filesystem;
namespace {
using namespace artifact;
constexpr WORD index_id = 51001, worker_id = 51002, hir_id = 51003, support_id = 51004;
constexpr auto worker = L"hapanta-finalize.exe", bootstrap = L"hapanta-launcher.exe";
constexpr size_t tool_limit = 32 * 1024 * 1024;

struct Options {
    fs::path hir, output;
    std::string certificate;
    std::string deployment;
    bool force = false;
    bool development = false;
};
Options parse(int argc, wchar_t** argv) {
    Options opts;
    if (argc < 3 || (opts.hir = argv[2]).extension() != L".hir")
        throw std::invalid_argument("bundle expects a checked application .hir");
    for (int i = 3; i < argc; ++i) {
        const std::wstring_view arg = argv[i];
        if (arg == L"-o" && opts.output.empty() && i + 1 < argc)
            opts.output = argv[++i];
        else if (arg == L"--sign-cert" && opts.certificate.empty() && i + 1 < argc)
            opts.certificate = utf8(argv[++i]);
        else if (arg == L"--deployment" && opts.deployment.empty() && i + 1 < argc) {
            opts.deployment = utf8(argv[++i]);
            if (opts.deployment != "desktop" && opts.deployment != "managed")
                throw std::invalid_argument("expected --deployment desktop or managed");
        } else if (arg == L"--force" && !opts.force)
            opts.force = true;
        else if (arg == L"--allow-unsigned" && !opts.development)
            opts.development = true;
        else
            throw std::invalid_argument("invalid or repeated bundle option " + utf8(argv[i]));
    }
    if (opts.deployment.empty())
        opts.deployment = "desktop";
    if (opts.output.empty() || (opts.development != opts.certificate.empty()))
        throw std::invalid_argument("expected -o App.exe and either --sign-cert SHA256 or --allow-unsigned");
    preflight(opts.output, L".exe", opts.force, std::span(&opts.hir, 1));
    if (fs::exists(opts.output)) {
        for (auto file : {bootstrap, worker, L"hapanta.exe"}) {
            const auto path = tools() / file;
            if (fs::exists(path) && fs::equivalent(path, opts.output))
                throw std::invalid_argument("the launcher would replace a compiler component");
        }
    }
    return opts;
}

[[noreturn]] void error(const char* operation) {
    const auto code = GetLastError();
    throw std::runtime_error(std::string(operation) + " failed, Windows error " + std::to_string(code));
}

Bytes component(const fs::path& path, std::string_view digest) {
    auto data = read(path, tool_limit);
    if (hex(sha256(data)) != digest)
        throw std::runtime_error("mismatched or modified toolchain component " + utf8(path.filename()));
    return data;
}

// The stripped Go linker still points at a zero-entry COFF table.
// Windows UpdateResource can move this section without adjusting the
// obsolete debug pointer. PE images use zero for an absent symbol table.
Bytes template_image(const fs::path& path, bool window) {
    auto bytes = component(path, launcher_digest);
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    if (bytes.size() < sizeof(dos))
        throw std::invalid_argument("truncated launcher template");
    std::memcpy(&dos, bytes.data(), sizeof(dos));
    if (dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < static_cast<LONG>(sizeof(dos)) ||
        size_t(dos.e_lfanew) + sizeof(nt) > bytes.size())
        throw std::invalid_argument("invalid launcher template");
    std::memcpy(&nt, bytes.data() + dos.e_lfanew, sizeof(nt));
    if (nt.Signature != IMAGE_NT_SIGNATURE || nt.FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
        nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
        nt.OptionalHeader.Subsystem != IMAGE_SUBSYSTEM_WINDOWS_GUI || nt.FileHeader.NumberOfSymbols ||
        nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY].Size)
        throw std::invalid_argument("expected an unsigned stripped Windows x64 launcher template");
    nt.FileHeader.PointerToSymbolTable = 0;
    if (!window)
        nt.OptionalHeader.Subsystem = IMAGE_SUBSYSTEM_WINDOWS_CUI;
    std::memcpy(bytes.data() + dos.e_lfanew, &nt, sizeof(nt));
    return bytes;
}

struct Stage {
    fs::path folder, image, compiler;
    explicit Stage(const fs::path& directory) {
        folder = directory / (L"hapanta-launcher-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
                              std::to_wstring(GetTickCount64()));
        image = folder / L"launcher.exe";
        compiler = folder / worker;
        if (!fs::create_directory(folder))
            throw std::runtime_error("cannot reserve launcher staging directory");
    }
    ~Stage() {
        DeleteFileW(image.c_str());
        DeleteFileW(compiler.c_str());
        RemoveDirectoryW(folder.c_str());
    }
};

void sign_image(const fs::path& path, const Signer& publisher) {
    const std::wstring selector(publisher.thumbprint.begin(), publisher.thumbprint.end());
    if (execute(signing_tool, {L"sign", L"/q", L"/fd", L"SHA256", L"/sha1", selector, path.native()}) != 0 ||
        execute(signing_tool, {L"verify", L"/q", L"/pa", path.native()}) != 0)
        throw std::runtime_error("could not sign and verify " + utf8(path.filename()));
}

struct Compressor {
    COMPRESSOR_HANDLE handle{};
    Compressor() {
        if (!CreateCompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &handle))
            error("creating launcher compressor");
    }
    ~Compressor() {
        CloseCompressor(handle);
    }
};
struct Part {
    WORD resource;
    size_t bytes;
    std::string digest;
    Bytes compressed;
    Part(WORD id, View content) : resource(id), bytes(content.size()), digest(hex(sha256(content))) {
        Compressor codec;
        size_t length = 0;
        auto raw = const_cast<uint8_t*>(content.data());
        if (Compress(codec.handle, raw, bytes, nullptr, 0, &length) ||
            GetLastError() != ERROR_INSUFFICIENT_BUFFER)
            error("sizing launcher resource");
        if (!length || length > maximum)
            throw std::invalid_argument("compressed launcher component exceeds 256 MiB");
        compressed.resize(length);
        if (!Compress(codec.handle, raw, bytes, compressed.data(), compressed.size(), &length))
            error("compressing launcher resource");
        compressed.resize(length);
    }
};
using Parts = std::array<Part, 3>;
std::string index(const release::Application& app, std::string_view profile, const Parts& parts,
                  std::string_view deployment) {
    std::ostringstream stream;
    stream << '{';
    json::Fields root(stream);
    root.count("format", 2);
    root.count("protocol", 2);
    root.text("architecture", "windows-amd64");
    root.text("id", app.manifest.id);
    root.text("version", app.manifest.version);
    root.text("identity", hex(app.identity));
    root.text("publisher", app.publisher.fingerprint);
    root.flag("development", app.publisher.fingerprint.empty());
    root.text("profile", profile);
    root.text("deployment", deployment);
    root.records("components", parts, [](json::Fields& row, const Part& p) {
        row.count("id", p.resource);
        row.count("bytes", p.bytes);
        row.count("packed", p.compressed.size());
        row.text("digest", p.digest);
        row.text("compressed", hex(sha256(p.compressed)));
    });
    stream << '}';
    return stream.str();
}

constexpr std::string_view launcher_manifest = R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
  <assemblyIdentity type="win32" name="Hapanta.Launcher" version="1.0.0.0" processorArchitecture="amd64"/>
  <dependency>
    <dependentAssembly>
      <assemblyIdentity name="Microsoft.Windows.Common-Controls" publicKeyToken="6595b64144ccf1df" type="win32" version="6.0.0.0" processorArchitecture="amd64" language="*"/>
    </dependentAssembly>
  </dependency>
  <trustInfo xmlns="urn:schemas-microsoft-com:asm.v3"><security><requestedPrivileges>
    <requestedExecutionLevel level="asInvoker" uiAccess="false"/>
  </requestedPrivileges></security></trustInfo>
  <compatibility xmlns="urn:schemas-microsoft-com:compatibility.v1"><application>
    <supportedOS Id="{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}"/>
  </application></compatibility>
  <application xmlns="urn:schemas-microsoft-com:asm.v3"><windowsSettings>
    <dpiAware xmlns="http://schemas.microsoft.com/SMI/2005/WindowsSettings">true</dpiAware>
    <longPathAware xmlns="http://schemas.microsoft.com/SMI/2016/WindowsSettings">true</longPathAware>
  </windowsSettings></application>
</assembly>)";

void resources(const fs::path& path, std::string_view catalog, const Parts& parts) {
    auto update = BeginUpdateResourceW(path.c_str(), FALSE);
    if (!update)
        error("opening launcher resources");
    const auto add = [&](WORD kind, WORD id, View data) {
        if (!UpdateResourceW(update, MAKEINTRESOURCEW(kind), MAKEINTRESOURCEW(id), 0,
                             const_cast<uint8_t*>(data.data()), narrow(data.size())))
            error("writing launcher resource");
    };
    try {
        add(24, 1, view(launcher_manifest));
        add(10, index_id, view(catalog));
        for (const auto& part : parts)
            add(10, part.resource, part.compressed);
    } catch (...) {
        EndUpdateResourceW(update, TRUE);
        throw;
    }
    if (!EndUpdateResourceW(update, FALSE))
        error("finalizing launcher resources");
}

void verify(const fs::path& path, std::string_view catalog, const Parts& parts) {
    // Map the final PE as data. The publisher never runs an application,
    // a staged launcher or a destination compiler while packaging.
    const auto image = LoadLibraryExW(path.c_str(), nullptr,
                                      LOAD_LIBRARY_AS_IMAGE_RESOURCE | LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE);
    if (!image)
        error("opening packed resources");
    const auto matches = [&](WORD kind, WORD id, View expected) {
        const auto info = FindResourceW(image, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(kind));
        if (!info || SizeofResource(image, info) != expected.size())
            return false;
        const auto loaded = LoadResource(image, info);
        const auto bytes = loaded ? LockResource(loaded) : nullptr;
        return bytes && std::memcmp(bytes, expected.data(), expected.size()) == 0;
    };
    const bool intact = matches(24, 1, view(launcher_manifest)) && matches(10, index_id, view(catalog)) &&
                        std::ranges::all_of(parts, [&](const Part& part) {
                            return matches(10, part.resource, part.compressed);
                        });
    FreeLibrary(image);
    if (!intact)
        throw std::runtime_error("incomplete Windows launcher resources");
}
} // namespace

int bundle_command(int argc, wchar_t** argv) {
    const auto opts = parse(argc, argv);
    const auto graph = read(opts.hir);
    const auto app =
        release::open(graph, opts.development ? release::Trust::development : release::Trust::publisher);
    if (opts.certificate != app.publisher.fingerprint)
        throw std::invalid_argument("launcher and release must have the same publisher and trust policy");
    const auto root = tools();
    auto compiler = component(root / worker, worker_digest);
    const auto window = app.manifest.required.contains("window") || app.manifest.optional.contains("window");
    const auto launcher = template_image(root / bootstrap, window);
    const auto profile = hap::linker::select(app);
    const auto support = read(root / hap::linker::filename(profile), tool_limit);
    hap::linker::inspect(app, support);
    Stage stage(fs::absolute(opts.output).parent_path());
    if (!opts.development) {
        publish(stage.compiler, compiler, false);
        sign_image(stage.compiler, app.publisher);
        compiler = read(stage.compiler, tool_limit);
    }
    const Parts parts{Part(worker_id, compiler), Part(hir_id, graph), Part(support_id, support)};
    const auto catalog = index(app, profile, parts, opts.deployment);
    size_t total = launcher.size() + catalog.size() + 65536;
    for (const auto& p : parts)
        total += p.compressed.size();
    if (total > maximum)
        throw std::invalid_argument("launcher requires " + std::to_string(total) + " bytes, maximum 256 MiB");
    publish(stage.image, launcher, false);
    resources(stage.image, catalog, parts);
    if (!opts.development)
        sign_image(stage.image, app.publisher);
    verify(stage.image, catalog, parts);
    const auto bytes = fs::file_size(stage.image);
    if (bytes > maximum)
        throw std::invalid_argument("final launcher exceeds 256 MiB");
    if (!MoveFileExW(stage.image.c_str(), opts.output.c_str(),
                     MOVEFILE_WRITE_THROUGH | (opts.force ? MOVEFILE_REPLACE_EXISTING : 0)))
        error("publishing launcher");
    std::cout << "Bundled " << utf8(opts.output) << "  " << profile << "  " << bytes << " bytes\n";
    for (const auto& p : parts)
        std::cout << (p.resource == worker_id ? "Compiler"
                      : p.resource == hir_id  ? "HIR"
                                              : "Platform")
                  << "  " << p.bytes << " bytes, packed " << p.compressed.size() << "\n";
    if (opts.development)
        std::cout
            << "Unsigned development bundle. Unattended use requires --hapanta run or prepare with --allow-unsigned.\n";
    return 0;
}
} // namespace hap::driver
