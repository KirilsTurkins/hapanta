#include "link/native.hpp"

#include "link/pe.hpp"
#include "link/profiles.hpp"
#include "common/launch.hpp"
#include "object/image.hpp"
#include "pipeline/local.hpp"
#include "machine/local.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <limits>

namespace hap::linker {
namespace {
using namespace artifact;
using namespace detail;
struct Archive {
    std::string_view name, digest;
};
constexpr Archive trusted[]{
#include "support.inc"
};
static_assert(std::ranges::equal(trusted, profile::profiles, {}, &Archive::name, &profile::Profile::name),
              "CMake and compiler disagree on native support profiles");
Platform archive(View bytes) {
    const auto hash = hex(sha256(bytes));
    const auto it = std::ranges::find(trusted, hash, &Archive::digest);
    if (it == std::end(trusted))
        throw std::invalid_argument("support archive does not match this compiler build");
    auto result = decode_verified(bytes);
    if (result.profile != it->name)
        throw std::invalid_argument("wrong native support profile");
    return result;
}

template <class Available>
bool covers(const profile::Profile& selected, const release::Application& app, Available available) {
    const auto& m = app.manifest;
    const bool window = m.required.contains("window") || m.optional.contains("window");
    if (window != selected.window)
        return false;
    for (const auto& provider : app.graph.providers()) {
        if (!available(provider))
            return false;
    }
    // The publisher cannot know which legal backend the operator will
    // bind. A database declaration must carry local and remote choices.
    const auto grant = [&](const std::string& role) {
        return available("hp_grant_" + role) &&
               (!launch::postgres_role(role) || available("hp_grant_pg_" + role));
    };
    return std::ranges::all_of(m.required, grant) && std::ranges::all_of(m.optional, grant);
}

void standalone(const release::Application& app) {
    const auto dependencies = app.external_dependencies();
    if (!dependencies.empty())
        throw std::invalid_argument("offline setup requires external software: " + *dependencies.begin());
}

void require_support(const Platform& p, const release::Application& app) {
    if (!covers(profile::descriptor(p.profile), app,
                [&](const std::string& symbol) { return p.symbols.contains(symbol); }))
        throw std::invalid_argument("incomplete native support for this release");
}

// Support profiles are prepared at toolchain build time. Report a missing
// Windows component before activation, without loading a provider or
// invoking any program code during installation.
void dependencies(const Platform& p) {
    wchar_t system[MAX_PATH + 1]{};
    const auto n = GetSystemDirectoryW(system, MAX_PATH);
    if (!n || n >= MAX_PATH)
        throw std::runtime_error("cannot resolve the Windows system directory");
    for (const auto& name : p.imports)
        if (!std::filesystem::is_regular_file(std::filesystem::path(system) / name))
            throw std::runtime_error("missing Windows component " + name);
}

template <class T> T get(const Bytes& data, size_t offset) {
    if (offset > data.size() || sizeof(T) > data.size() - offset)
        throw std::logic_error("relocation outside object section");
    T word{};
    std::memcpy(&word, data.data() + offset, sizeof(word));
    return word;
}
template <class T> void put(Bytes& data, size_t offset, T word) {
    if (offset > data.size() || sizeof(T) > data.size() - offset)
        throw std::logic_error("invalid native link destination");
    std::memcpy(data.data() + offset, &word, sizeof(word));
}
int32_t displacement(uint32_t from, uint32_t to, int32_t addend = 0) {
    const int64_t delta = int64_t(to) - from - 4 + addend;
    if (delta < INT32_MIN || delta > INT32_MAX)
        throw std::invalid_argument("native call exceeds x64 REL32 reach");
    return static_cast<int32_t>(delta);
}
void connect(Platform& p, uint32_t branch, uint32_t destination) {
    auto& s = p.section(branch, 5);
    const auto at = branch - s.rva;
    if (s.name != ".text" || s.data[at] != 0xe9 || get<uint32_t>(s.data, at + 1))
        throw std::logic_error("invalid runtime branch slot");
    put(s.data, at + 1, displacement(branch + 1, destination));
}

constexpr size_t code = static_cast<size_t>(obj::Area::text);
constexpr size_t constants = static_cast<size_t>(obj::Area::data);
constexpr size_t procedures = static_cast<size_t>(obj::Area::procedures);
constexpr size_t info = static_cast<size_t>(obj::Area::unwind);

struct Layout {
    Platform& p;
    obj::Image& image;
    std::array<uint32_t, 4> rvas{};
    std::vector<uint32_t> targets;
    uint32_t entry{}, requirements{}, contract{};

    void symbols() {
        targets.reserve(image.symbols.size());
        for (const auto& symbol : image.symbols) {
            if (!symbol.number) {
                const auto it = p.symbols.find(symbol.name);
                if (it == p.symbols.end())
                    throw std::invalid_argument("missing runtime operation " + symbol.name);
                targets.push_back(it->second);
                continue;
            }
            const auto part = static_cast<size_t>(symbol.number - 1);
            if (part >= rvas.size() || !rvas[part] || symbol.offset > image.sections[part].bytes.size())
                throw std::logic_error("invalid local object definition");
            const auto address = narrow(uint64_t(rvas[part]) + symbol.offset);
            targets.push_back(address);
            if (part == code && symbol.name == "hapanta_entry")
                entry = address;
            if (part == code && symbol.name == "hapanta_requirements")
                requirements = address;
            if (part == constants && symbol.name == "hapanta_local_profile")
                contract = address;
        }
        if (!entry || !requirements)
            throw std::invalid_argument("application has no native entry or machine contract");
    }

    void resolve() {
        for (size_t i = 0; i < image.sections.size(); ++i) {
            auto& section = image.sections[i];
            for (const auto& ref : section.refs) {
                const auto address = targets.at(ref.symbol);
                const auto place = narrow(uint64_t(rvas[i]) + ref.offset);
                if (i == procedures && ref.kind != obj::Fixup::rva)
                    throw std::logic_error("procedure table requires an RVA");
                switch (ref.kind) {
                case obj::Fixup::rel32:
                    put(section.bytes, ref.offset,
                        displacement(place, address, get<int32_t>(section.bytes, ref.offset)));
                    break;
                case obj::Fixup::rva:
                    put(section.bytes, ref.offset,
                        narrow(uint64_t(address) + get<uint32_t>(section.bytes, ref.offset)));
                    break;
                case obj::Fixup::address64: {
                    const auto extra = get<uint64_t>(section.bytes, ref.offset);
                    if (extra > UINT32_MAX)
                        throw std::invalid_argument("absolute object reference outside image");
                    put(section.bytes, ref.offset, base + address + extra);
                    p.relocations.push_back(place);
                    break;
                }
                default:
                    throw std::logic_error("unsupported native relocation");
                }
            }
        }
    }

    Bytes build(uint32_t& contract_offset) {
        constexpr uint32_t rx = IMAGE_SCN_CNT_CODE | IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_READ;
        constexpr uint32_t ro = IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ;
        const auto& tail = p.sections.back();
        auto cursor = aligned(size_t(tail.rva) + tail.extent, page);
        for (auto part : {code, constants, info}) {
            if (image.sections[part].bytes.empty())
                continue;
            rvas[part] = cursor;
            cursor = aligned(size_t(cursor) + image.sections[part].bytes.size(), page);
        }
        symbols();
        resolve();
        connect(p, p.entry_branch, entry);
        connect(p, p.requirements_branch, requirements);
        const auto place = [&](size_t i, const char* name, uint32_t flags) {
            if (append(p, name, flags, std::move(image.sections[i].bytes)) != rvas[i])
                throw std::logic_error("native application layout changed");
        };
        place(code, ".htext", rx);
        place(constants, ".hdata", ro);
        place(info, ".xdata", ro);
        unwind(p, std::move(image.sections[procedures].bytes));
        rebase(p);
        return executable(p, contract, contract_offset);
    }
};
// Pick the smallest eligible profile for a developer object. Release
// selection instead covers every role and every reachable provider,
// independent of the publishing CPU or the destination's approvals.
std::string_view select_image(const obj::Image& image, bool window) {
    for (const auto& spec : profile::profiles) {
        if (window != spec.window)
            continue;
        if (std::ranges::all_of(image.symbols, [&](const obj::Symbol& symbol) {
                return symbol.number || profile::eligible(symbol.name, spec);
            }))
            return spec.name;
    }
    throw std::invalid_argument("no native support profile for this application");
}

Product finish(Platform platform, pipeline::NativeProgram&& binary, const machine::LocalMachine& machine) {
    Product result;
    result.profile = platform.profile;
    result.imports = platform.imports;
    result.report = std::move(binary.report);
    result.instructions = sha256(binary.image.sections[code].bytes);
    result.image = Layout{platform, binary.image}.build(result.contract_offset);
    machine.check_domain();
    return result;
}
} // namespace

std::string filename(std::string_view profile) {
    return "hapanta-" + std::string(profile) + ".hps";
}
std::string_view select(const release::Application& app) {
    for (const auto& spec : profile::profiles)
        if (covers(spec, app, [&](std::string_view name) { return profile::eligible(name, spec); }))
            return spec.name;
    throw std::invalid_argument("no native support profile for the declared providers");
}
VerifiedSupport inspect(const release::Application& app, View support) {
    standalone(app);
    auto platform = archive(support);
    require_support(platform, app);
    dependencies(platform);
    return VerifiedSupport(std::move(platform));
}

Product develop(pipeline::NativeProgram&& binary, bool window, const release::Application* app,
                const std::filesystem::path& toolchain, const machine::LocalMachine& machine) {
    const auto selected = app ? select(*app) : select_image(binary.image, window);
    auto platform = archive(read(toolchain / filename(selected)));
    if (platform.profile != selected)
        throw std::invalid_argument("wrong native support profile");
    if (app)
        require_support(platform, *app);
    dependencies(platform);
    return finish(std::move(platform), std::move(binary), machine);
}

Product VerifiedSupport::link(pipeline::NativeProgram binary, const machine::LocalMachine& machine) && {
    // All symbols and data are owned by the object. No further optimizer
    // queries can occur in the launcher. Retire the IR before PE layout.
    binary.program = {};
    return finish(std::move(platform_), std::move(binary), machine);
}
} // namespace hap::linker
