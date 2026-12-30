#include "pipeline/compile.hpp"
#include "tests/equivalence.hpp"
#include "release/edition.hpp"
#include "release/file.hpp"
#include "release/project.hpp"
#include "workspace/bind.hpp"
#include "machine/local.hpp"

#include <algorithm>
#include <iostream>

namespace {
namespace fs = std::filesystem;
using namespace hap;
using namespace hap::release;
using artifact::Bytes;

void require(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}

template <class F> void reject(F attempt) {
    try {
        attempt();
    } catch (const std::invalid_argument&) {
        return;
    } catch (const Diagnostic&) {
        return;
    }
    throw std::runtime_error("accepted a malformed graph");
}

hir::Program checked(std::string source) {
    SourceUnit root{parse({"private/project/main.hap", std::move(source)}), "$file/main", {}, {}, {}};
    return workspace::bind({std::move(root)});
}

// Exercise the reader after successful section and module authentication.
// Different literal contents may still describe a valid program. Every such
// graph must pass rebinding and reproduce the exact bytes that were read.
// Never lower to native code or execute a mutated program.
void challenge_reader(const hir::Program& program) {
    Lock lock;
    auto bytes = encode(program, lock);
    artifact::Reader reader(bytes);
    require(reader.u32() == 1 && lock.size() == 1, "expected one test module");
    const auto body = reader.blob();
    size_t accepted = 0, rejected = 0;
    for (size_t i = 0; i < bytes.size(); ++i) {
        const auto original = bytes[i];
        for (auto mask : {0x01, 0x80, 0xff}) {
            bytes[i] = static_cast<uint8_t>(original ^ mask);
            lock.front().identity = artifact::sha256(body);
            try {
                auto graph = hir::admit(decode(bytes, lock), edition());
                Lock again;
                require(encode(graph, again) == bytes && again == lock, "accepted a noncanonical encoding");
                ++accepted;
            } catch (const std::invalid_argument&) {
                ++rejected;
            } catch (const Diagnostic&) {
                ++rejected;
            }
        }
        bytes[i] = original;
    }
    require(rejected > bytes.size() && accepted, "ineffective reader mutation coverage");
    std::cout << "Reader changes with fresh module digests: " << rejected << " rejected, " << accepted
              << " valid round trips\n";
}

template <class F> void mismatch(F compare, std::string_view reason) {
    try {
        compare();
    } catch (const std::runtime_error& error) {
        if (error.what() == reason)
            return;
        throw;
    }
    throw std::runtime_error("equivalence check missed a deliberate difference");
}

void hostile() {
    const auto source = checked(R"(Offset x ←
    Private y ← x + y
    Private 2
answer ← Offset 5
"not shipped" ⊨ answer ≡ 7
)");
    require(std::ranges::any_of(source.bindings().links,
                                [](auto& link) { return link.edge == hir::Edge::capture; }),
            "no capture edge");
    challenge_reader(project(checked(R"(Apply x ←
    Add y ← x + y
    ⟨message: "round trip", total: Add 3, data: [1‿2 ⋄ 3‿4]@[row,col]⟩
record ← Apply 42
record.total
)"),
                             edition()));
    SourceMap map;
    const auto projected = project(source, edition(), &map);
    const test::Equivalence same(source, projected, map);
    ir::Program control;
    control.byte_maps.emplace_back().table = "abc";
    auto altered = control;
    altered.byte_maps.front().table[1] = 'x';
    mismatch([&] { same.program(control, altered); }, "release changed byte map or table");
    control.devices.push_back({"region", {{gpu::Lane::integer, {{gpu::Op::multiply, 0, 0}}}}});
    altered = control;
    altered.devices.front().variants.front().steps.front().op = gpu::Op::add;
    mismatch([&] { same.program(control, altered); },
             "release changed GPU operations, operands or lane types");
    Lock lock;
    auto bytes = encode(projected, lock);
    require(!map.empty() && lock.size() == 1, "missing private map or lock");
    const auto text = std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    for (auto hidden : {"Offset", "Private", "answer", "not shipped", "project", ".hap"})
        require(text.find(hidden) == text.npos, "private data escaped into public graph");
    Lock changed;
    auto renamed = checked("Result a ←\n    Internal b ← a + b\n    Internal 2\nvalue ← Result 5\n");
    require(encode(project(renamed, edition()), changed) == bytes && changed == lock,
            "private renaming changed a release");
    for (size_t n = 0; n < bytes.size(); ++n)
        reject([&] { (void)decode(artifact::View(bytes).first(n), lock); });
    auto mutate = [&](auto modify) {
        auto graph = decode(bytes, lock);
        modify(graph);
        reject([&] { (void)hir::admit(std::move(graph), edition()); });
    };
    mutate([](auto& graph) { graph.claimed.links.back().slot.value = 0; });
    mutate([](auto& graph) { graph.claimed.links.front().scope.value = 42; });
    mutate([](auto& graph) {
        auto& edges = graph.claimed.links;
        auto capture = std::ranges::find(edges, hir::Edge::capture, &hir::Link::edge);
        require(capture != edges.end(), "missing capture after projection");
        capture->edge = hir::Edge::read;
    });
    mutate([](auto& graph) { graph.claimed.slots += 1; });
    mutate([](auto& graph) { graph.modules.back().body.front().at.site.value = 0; });
    mutate([](auto& graph) { graph.modules.back().body.front().at.file = "path.hap"; });
    mutate([](auto& graph) { graph.modules.back().body.front().name = "V$01"; });
    mutate([](auto& graph) { graph.modules.back().body.front().body.front().shared = true; });
    mutate([](auto& graph) { graph.modules.back().body.back().kind = Statement::guard; });
    mutate([](auto& graph) { graph.modules.back().body.back().gpu = true; });
    mutate([](auto& graph) {
        auto& equation = graph.modules.back().body.front();
        equation.effect = equation.gpu = true;
    });
    mutate([](auto& graph) {
        auto& parameter = graph.modules.back().body.front().right;
        auto invalid = std::make_shared<Expr>(*parameter);
        invalid->gpu = true;
        parameter = invalid;
    });
    mutate([](auto& graph) { graph.modules.back().module = "test/\xff"; });
    mutate([](auto& graph) { graph.modules.back().body.front().right.reset(); });
    mutate([](auto& graph) { graph.modules.back().body.front().kind = Statement::test; });
    mutate([](auto& graph) { graph.modules.back().module = "$std/fs"; });
    mutate([](auto& graph) { graph.modules.back().module = "unsafe/../alias"; });
    mutate([](auto& graph) { graph.modules.back().version = "1.5..0"; });
    mutate([](auto& graph) { graph.modules.back().version = "1.01.0"; });
    mutate([](auto& graph) { graph.modules.back().version = "4294967296.0.0"; });
    mutate([](auto& graph) {
        auto& expr = graph.modules.back().body.back().value;
        auto invalid = std::make_shared<Expr>(*expr);
        invalid->args.clear();
        expr = invalid;
    });
    mutate([](auto& graph) {
        graph.modules.back().imports.emplace("here.other.Name", hir::Export{{0}, "Name"});
    });
    Manifest m;
    m.id = "example";
    const auto file = pack(projected, m, {});
    require(open(file, Trust::development).lock == lock, "wrong release dependency lock");
    reject([&] { (void)open(file, Trust::publisher); });
    for (size_t i = 0; i < file.size(); ++i) {
        auto wrong = file;
        wrong[i] ^= 0x80;
        reject([&] { (void)open(wrong, Trust::development); });
    }
    auto bad = bytes;
    bad.back() ^= 0x80;
    reject([&] { (void)hir::admit(decode(bad, lock), edition()); });
    bad = bytes;
    bad[8] ^= 0x01;
    reject([&] { (void)decode(bad, lock); });
    bytes.push_back(0);
    reject([&] { (void)decode(bytes, lock); });
}

void same_code(const pipeline::NativeProgram& direct, const pipeline::NativeProgram& published) {
    const auto& source = direct.program;
    const auto& a = direct.image;
    const auto& b = published.image;
    const auto& original = a.sections[0].bytes;
    const auto& actual = b.sections[0].bytes;
    if (original == actual)
        return;
    auto offsets = [](const obj::Image& image) {
        std::map<std::string, size_t> table;
        for (const auto& s : image.symbols)
            if (s.number == 1)
                table.emplace(s.name, s.offset);
        return table;
    };
    const auto mismatch = std::ranges::mismatch(original, actual);
    const auto index = static_cast<size_t>(mismatch.in1 - original.begin());
    const auto offsets_a = offsets(a), offsets_b = offsets(b);
    std::cerr << "\nInstructions " << original.size() << " vs " << actual.size() << " first at " << index
              << '\n';
    size_t nearest = 0;
    for (const auto& [symbol, start] : offsets_a)
        if (start <= index)
            nearest = std::max(nearest, start);
    for (const auto& [symbol, start] : offsets_a)
        if (start == nearest)
            std::cerr << "Closest code symbol " << symbol << " at " << start << '\n';
    unsigned details = 0;
    for (const auto& fn : source.functions) {
        if (!offsets_a.contains(fn.symbol) || !offsets_b.contains(fn.symbol))
            continue;
        const auto first = offsets_a.at(fn.symbol);
        const auto second = offsets_b.at(fn.symbol);
        if (first == nearest || (first != second && ++details <= 3))
            std::cerr << fn.symbol << " " << fn.title << " offsets " << first << " vs " << second << '\n';
    }
    throw std::runtime_error("projection changed instructions");
}

void parity(const fs::path& file, const fs::path& installed, const Application* app = nullptr,
            const Fields& grants = {}) {
    pipeline::Input input{file, installed / "standard", grants, app ? app->manifest.resources : Fields{}};
    const auto source = pipeline::application(input);
    SourceMap map;
    const auto portable = project(source, edition(), &map);
    Lock lock, again;
    const auto bytes = encode(portable, lock);
    if (app) {
        Lock packed;
        require(encode(app->graph, packed) == bytes && packed == lock && lock == app->lock,
                "command-line pack differs from in-memory projection");
        app->approve(grants);
    }
    const auto decoded = hir::admit(decode(bytes, lock), edition());
    const test::Equivalence same(source, decoded, map);
    require(encode(decoded, again) == bytes && lock == again, "noncanonical graph encoding");
    if (lock.size() > 1 && portable.modules().front().standard()) {
        auto wrong = decode(bytes, lock);
        wrong.modules.front().body.front().shared = !wrong.modules.front().body.front().shared;
        reject([&] { (void)hir::admit(std::move(wrong), edition()); });
    }
    std::cout << file.filename().string() << "  modules " << lock.size() << "  bytes " << bytes.size()
              << "  sites " << decoded.sites() << "  links " << decoded.bindings().links.size();
    using machine::Ceiling;
#ifdef __aarch64__
    constexpr Ceiling ceilings[]{Ceiling::native, Ceiling::scalar};
#else
    constexpr Ceiling ceilings[]{Ceiling::native, Ceiling::avx2, Ceiling::sse2, Ceiling::scalar};
#endif
    for (auto ceiling : ceilings) {
#ifdef _WIN32
        const machine::LocalMachine machine(installed / "hapanta.local", ceiling);
#else
        const auto machine = machine::LocalMachine::provision(ceiling);
#endif
        const pipeline::Launch launch{input.grants, input.resources};
        // Compare both sides of the optimizer independently.
        ir::Program before;
        pipeline::Options direct, replay;
        direct.before = [&](const auto& ir) { before = ir; };
        replay.before = [&](const auto& ir) { same.program(before, ir); };
        const auto a = pipeline::compile(source, launch, direct, machine);
        const auto b = pipeline::compile(portable, launch, {}, machine);
        auto c = pipeline::compile(decoded, launch, replay, machine);
        require(b.object() == c.object(), "writer/reader changed local object");
        same.stored_data(a.program, c, machine);
        same_code(a, c);
        same.objects(a, c);
        if (ceiling == machine::Ceiling::native) {
            // A changed target byte need not affect the instruction stream.
            auto& data = c.image[obj::Area::data].bytes;
            data.at(0) ^= 1;
            mismatch([&] { same.stored_data(a.program, c, machine); },
                     "release changed stored constants, references or object metadata");
        }
        std::cout << "  " << c.report.code_bytes;
    }
    std::cout << '\n';
}
} // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) try {
#else
int main(int argc, char** argv) try {
#endif
    require(argc >= 3, "expected installation and fixture paths");
    if (fs::path(argv[2]) == "--compare") {
        require(argc >= 5, "expected source, release and optional grants");
        const auto app = open(artifact::read(argv[4]), Trust::development);
        Fields grants;
        for (int i = 5; i < argc; ++i) {
            const auto arg = fs::path(argv[i]).u8string();
            std::string text(arg.begin(), arg.end());
            auto pos = text.find('=');
            auto settings = pos == text.npos ? std::string{} : text.substr(pos + 1);
            require(grants.emplace(text.substr(0, pos), settings).second, "duplicate grant");
        }
        parity(argv[3], argv[1], &app, grants);
        return 0;
    }
    hostile();
    for (int i = 2; i < argc; ++i) {
        const fs::path input(argv[i]);
        if (fs::is_directory(input)) {
            for (const auto& file : fs::directory_iterator(input))
                if (file.path().extension() == ".hap")
                    parity(file.path(), argv[1]);
        } else
            parity(input, argv[1]);
    }
} catch (const std::exception& e) {
    std::cerr << "HIR: " << e.what() << '\n';
    return 1;
}
