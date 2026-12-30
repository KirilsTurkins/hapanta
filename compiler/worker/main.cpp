#include "artifact/json.hpp"
#include "link/native.hpp"
#include "common/device/targets.hpp"
#include "release/describe.hpp"
#include "machine/local.hpp"

#include <hapanta/native.hpp>
#include <fcntl.h>
#include <io.h>
#include <psapi.h>

#include <chrono>

#include <iostream>

namespace {
using namespace hap;
using namespace hap::artifact;

// One bounded binary request on stdin, one response on stdout, diagnostics
// on stderr. No paths, tool names, compiler options or shell syntax cross
// the channel. The parent supplies a private staging directory as cwd.
struct Request {
    enum class Action : uint32_t { inspect, build, eligible } action;
    release::Trust trust;
    Digest graph, support;
    release::Fields grants;
    Bytes contract;
    bool managed = false;
};
Request receive() {
    if (_setmode(_fileno(stdin), _O_BINARY) == -1)
        throw std::runtime_error("cannot open launcher channel");
    Bytes buffer(1024 * 1024 + 1);
    std::cin.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(buffer.size()));
    const auto n = static_cast<size_t>(std::cin.gcount());
    if (std::cin.bad() || n >= buffer.size())
        throw std::invalid_argument("launcher request exceeds 1 MiB");
    Reader in(View(buffer).first(n));
    if (!std::ranges::equal(in.raw(4), view("HPW2")))
        throw std::invalid_argument("unsupported launcher channel");
    const auto action = in.u32();
    if (action == 2) {
        const auto data = in.raw(in.u32());
        in.finish();
        Request r{};
        r.action = Request::Action::eligible;
        r.contract.assign(data.begin(), data.end());
        return r;
    }
    const auto policy = in.u32();
    const auto deployment = in.u32();
    if (action > 1 || policy > 1 || deployment > 1)
        throw std::invalid_argument("unknown launcher action or trust policy");
    Request r{static_cast<Request::Action>(action),
              policy ? release::Trust::development : release::Trust::publisher,
              in.digest(),
              in.digest(),
              {},
              {}};
    r.managed = deployment == 1;
    const auto count = in.count(action == 0 ? 0 : 64, 8);
    for (uint32_t i = 0; i < count; ++i) {
        auto slot = in.text(32);
        if (!r.grants.emplace(std::move(slot), in.text(32768)).second)
            throw std::invalid_argument("duplicate approval");
    }
    in.finish();
    return r;
}

// Observe launcher stages only. No timing data enters the release, native
// image, instruction selection or machine receipt.
struct StageClock {
    using Clock = std::chrono::steady_clock;
    Clock::time_point last = Clock::now();
    uint64_t elapsed_ns() {
        const auto now = Clock::now();
        const auto elapsed = now - last;
        last = now;
        return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count());
    }
};

Bytes component(const wchar_t* name, const Digest& hash, size_t limit) {
    auto content = read(name, limit);
    if (sha256(content) != hash)
        throw std::invalid_argument("launcher component changed");
    return content;
}
} // namespace

int wmain(int argc, wchar_t** argv) try {
    if (argc == 2 && std::wstring_view(argv[1]) == L"--version") {
        std::cout << hap::release::producer << '\n';
        return 0;
    }
    if (argc != 2 || std::wstring_view(argv[1]) != L"--finalize-v2")
        throw std::invalid_argument("use the Hapanta launcher for local finalization");
    const auto request = receive();
    if (request.action == Request::Action::eligible) {
        if (!native::compatible(request.contract))
            throw std::invalid_argument("local machine or CPU domain changed, repair this installation");
        device::Targets targets{};
        std::memcpy(&targets, request.contract.data() + 36, sizeof(targets));
        if (!targets.valid())
            throw std::invalid_argument("invalid local device requirements");
        std::cout << "{\"eligible\":true}\n";
        return std::cout ? 0 : 1;
    }
    StageClock stages;
    const auto app = release::open(component(L"application.hir", request.graph, maximum), request.trust);
    if (request.action == Request::Action::build)
        app.approve(request.grants);
    const auto admission = stages.elapsed_ns();
    auto runtime = linker::inspect(app, component(L"platform.hps", request.support, 64 * 1024 * 1024));
    const auto components = artifact::resource(41152);
    if (request.action == Request::Action::inspect) {
        release::describe(std::cout, app, true, components.size());
        return std::cout ? 0 : 1;
    }
    const auto support = stages.elapsed_ns();
    const auto machine = machine::LocalMachine::provision();
    const auto profile = stages.elapsed_ns();
    pipeline::Options options;
    options.managed = request.managed;
    auto binary = pipeline::compile(app.graph, {request.grants, app.manifest.resources}, options, machine);
    const auto codegen = stages.elapsed_ns();
    const auto product = std::move(runtime).link(std::move(binary), machine);
    const auto link = stages.elapsed_ns();
    const auto digest = sha256(product.image);
    Bytes notices(components.begin(), components.end());
    const auto publisher = view(app.manifest.notice);
    notices.insert(notices.end(), publisher.begin(), publisher.end());
    // The parent only accepts output after a successful exit. Use its
    // fixed private names even during a write, so cancellation cannot
    // strand a temporary filename outside the cleanup contract.
    stage(L"NOTICE.txt", notices);
    stage(L"candidate.exe", product.image);
    if (sha256(read(L"candidate.exe")) != digest)
        throw std::runtime_error("local image changed before activation");
    machine.check_domain();
    const auto output = stages.elapsed_ns();
    const auto target = machine.target();
    std::cout << '{';
    json::Fields row(std::cout);
    row.count("protocol", 2);
    row.flag("managed", request.managed);
    row.count("device", static_cast<uint32_t>(product.report.gpu_targets.standard));
    row.count("extendedDevice", static_cast<uint32_t>(product.report.gpu_targets.extended));
    row.text("identity", hex(app.identity));
    row.text("profile", product.profile);
    row.text("sha256", hex(digest));
    row.text("instructions", hex(product.instructions));
    row.text("notice", hex(sha256(notices)));
    row.count("bytes", product.image.size());
    row.count("code", product.report.code_bytes);
    row.count("contract", product.contract_offset);
    row.count("affinity", target.affinity);
    row.count("l1", target.l1_data_bytes);
    row.count("l2", target.l2_bytes);
    row.count("l3", target.l3_bytes);
    row.flag("avx", product.report.avx);
    row.flag("avx2", product.report.avx2);
    row.flag("avx512f", product.report.avx512f);
    row.flag("avx512vl", product.report.avx512vl);
    row.flag("fma", product.report.fma);
    row.flag("popcnt", product.report.popcnt);
    row.list("imports", product.imports, quote_json);
    row.object("build", [&](json::Fields& fields) {
        fields.count("admissionNS", admission);
        fields.count("supportNS", support);
        fields.count("machineNS", profile);
        fields.count("compileNS", codegen);
        fields.count("linkNS", link);
        fields.count("outputNS", output);
        PROCESS_MEMORY_COUNTERS counters{sizeof(PROCESS_MEMORY_COUNTERS)};
        if (GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)))
            fields.count("peakWorkingSet", counters.PeakWorkingSetSize);
    });
    std::cout << "}\n";
    return std::cout ? 0 : 1;
} catch (const std::exception& e) {
    std::cerr << "Hapanta finalization: " << e.what() << '\n';
    return 1;
}
