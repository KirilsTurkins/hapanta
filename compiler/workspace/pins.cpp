#include "workspace/pins.hpp"
#include "hir/version.hpp"

#include <algorithm>
#include <sstream>

namespace hap::workspace::dist {
namespace {
constexpr std::string_view letters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
bool component(std::string_view word, size_t limit, std::string_view punctuation) {
    return !word.empty() && word.size() <= limit && word != "." && word != ".." &&
           std::ranges::all_of(word, [&](char c) {
               return letters.find(c) != letters.npos || punctuation.find(c) != punctuation.npos;
           });
}
[[noreturn]] void bad_release() {
    throw std::invalid_argument("expected an exact GitHub release asset such as "
                                "https://github.com/acme/openapi/releases/download/v1.5/openapi.hlib");
}
void fields(const E& record, std::initializer_list<std::string_view> allowed) {
    if (record->kind != Syntax::record)
        fail(record->at, "expected a library record");
    for (const auto& key : record->labels)
        if (std::ranges::find(allowed, key) == allowed.end())
            fail(manifest::field(record, key)->at, "unknown library field " + key);
}
template <typename Check> std::string checked_text(const E& node, Check check) {
    auto value = manifest::text(node);
    try {
        check(value);
    } catch (const std::invalid_argument& error) {
        fail(node->at, error.what());
    }
    return value;
}
void checksum(const std::string& value) {
    if (!digest(value))
        throw std::invalid_argument("expected a lowercase SHA-256 digest");
}
Pins read(const E& list, bool lock) {
    Pins pins;
    if (!list)
        return pins;
    if ((list->kind != Syntax::stack && list->kind != Syntax::strand) || list->args.size() > max_libraries)
        fail(list->at, "libraries must be a list of up to 256 exact releases");
    std::set<std::string> urls;
    for (const auto& row : list->args) {
        fields(row, {"name", "release", "sha256"});
        const auto name = manifest::field(row, "name");
        const auto uri = manifest::field(row, "release");
        Pin pin{checked_text(name, library_name), checked_text(uri, asset), {}};
        if (const auto sha = lock ? manifest::field(row, "sha256") : manifest::optional(row, "sha256"))
            pin.sha256 = checked_text(sha, checksum);
        if (!pins.emplace(pin.name, pin).second)
            fail(name->at, "duplicate library " + pin.name + ". Select one exact release");
        if (!urls.insert(pin.release).second)
            fail(uri->at, "a release asset can supply only one library");
    }
    return pins;
}
} // namespace

Asset asset(std::string_view url) {
    constexpr std::string_view host = "https://github.com/";
    if (!url.starts_with(host))
        bad_release();
    url.remove_prefix(host.size());
    auto part = [&] {
        const auto slash = url.find('/');
        if (slash == url.npos)
            bad_release();
        const auto word = url.substr(0, slash);
        url.remove_prefix(slash + 1);
        return word;
    };
    const auto owner = part();
    const auto repository = part();
    if (!component(owner, 39, "-") || owner.front() == '-' || owner.back() == '-' ||
        !component(repository, 100, "-_.") || part() != "releases" || part() != "download")
        bad_release();
    const auto tag = part();
    const auto version = tag.starts_with('v') ? tag.substr(1) : tag;
    if (!hir::library_version(version) || !component(url, 160, "-_.") || !url.ends_with(".hlib") ||
        url.front() == '.')
        bad_release();
    return {std::string(owner) + "/" + std::string(repository), std::string(tag), std::string(url),
            std::string(version)};
}

bool digest(std::string_view value) {
    return value.size() == 64 && value.find_first_not_of("0123456789abcdef") == value.npos;
}

void library_name(std::string_view remaining) {
    if (remaining.size() > 200 || remaining.find('/') == remaining.npos)
        throw std::invalid_argument("expected a library name such as acme/openapi");
    for (;;) {
        const auto slash = remaining.find('/');
        if (!component(remaining.substr(0, slash), 100, "_.-"))
            throw std::invalid_argument("invalid library name. Use owner/name");
        if (slash == remaining.npos)
            break;
        remaining.remove_prefix(slash + 1);
    }
}
void validate(const Pin& pin, bool lock) {
    (void)asset(pin.release);
    library_name(pin.name);
    if (lock || !pin.sha256.empty())
        checksum(pin.sha256);
}

Pins declarations(const E& workspace) {
    return read(manifest::optional(workspace, "libraries"), false);
}
Pins locked(const E& lock) {
    fields(lock, {"format", "libraries"});
    const auto format = manifest::field(lock, "format");
    if (format->kind != Syntax::number || format->text != "1")
        fail(format->at, "unsupported workspace.lock format");
    return read(manifest::field(lock, "libraries"), true);
}
std::string lock_text(const Pins& pins) {
    std::ostringstream result;
    result << "⟨format: 1, libraries: [";
    bool first = true;
    for (const auto& [_, pin] : pins) {
        // All three values have a restricted ASCII alphabet.
        validate(pin);
        result << (first ? "\n" : " ⋄\n") << "    ⟨name: \"" << pin.name << "\",\n"
               << "     release: \"" << pin.release << "\",\n"
               << "     sha256: \"" << pin.sha256 << "\"⟩";
        first = false;
    }
    result << (first ? "" : "\n") << "]⟩\n";
    return result.str();
}
} // namespace hap::workspace::dist
