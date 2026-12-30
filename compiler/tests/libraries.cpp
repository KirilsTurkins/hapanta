#include "fetch/github.hpp"
#include "workspace/guard.hpp"
#include "workspace/packages.hpp"
#include "workspace/session.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <iostream>

namespace {
namespace fs = std::filesystem;
using namespace hap;
using namespace hap::workspace::dist;
using namespace hap::artifact;
using fetch::Response;
constexpr auto url = "https://github.com/acme/openapi/releases/download/v1.5/openapi.hlib";
constexpr auto cdn = "https://release-assets.githubusercontent.com/package?key=a%2Bb";
const Pin openapi{"acme/openapi", url, {}};
void expect(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}
template <typename F> void reject(F attempt, std::string_view reason) {
    try {
        attempt();
    } catch (const std::exception& e) {
        if (std::string_view(e.what()).find(reason) != reason.npos)
            return;
        throw;
    }
    throw std::runtime_error("expected rejection: " + std::string(reason));
}
Archive sample(const Pin& pin) {
    Archive a;
    a.name = pin.name;
    a.version = asset(pin.release).version;
    auto& p = a.members[pin.name];
    p.info.name = a.name;
    p.info.modules.insert("api");
    p.sources.emplace("api", "Double n ⇐ 2 × n\n");
    return a;
}
Bytes bytes(std::string_view text) {
    return {view(text).begin(), view(text).end()};
}
std::string changed(std::string input, std::string_view from, std::string_view to) {
    input.replace(input.find(from), from.size(), to);
    return input;
}
// Intercept only HTTP. The resolver, immutable-release checks, digest
// comparison, file layout and lock writer all exercise production code.
Bytes published(const Pin& pin, const Bytes& body) {
    auto item = asset(pin.release);
    return fetch::github(pin, [&](const fetch::Request& get) -> Response {
        const auto& [host, path, limit, kind, authenticated] = get;
        expect(!authenticated, "ambient authentication");
        expect((host == "api.github.com") == (kind == fetch::Resource::metadata), "response type");
        if (host == "api.github.com") {
            expect(path == "/repos/" + item.repository + "/releases/tags/" + item.tag, "release API path");
            auto json = R"({"draft":false,"immutable":true,"tag_name":")" + item.tag +
                        R"(","assets":[{"state":"uploaded","name":")" + item.file +
                        R"(","browser_download_url":")" + pin.release + R"(","size":)" +
                        std::to_string(body.size()) + R"(,"digest":"sha256:)" + hex(sha256(body)) + R"("}]})";
            return {200, {}, bytes(json)};
        }
        expect(host == "github.com" && limit == body.size() &&
                   "https://github.com" + std::string(path) == pin.release,
               "asset URL");
        return {200, {}, body};
    });
}

void github() {
    const auto body = encode(sample(openapi));
    const auto hash = hex(sha256(body));
    const auto metadata =
        std::string(R"({"tag_name":"v1.5","draft":false,"immutable":true,"assets":[)") +
        R"({"name":"notes.txt"},{"state":"uploaded","name":"openapi.hlib","browser_download_url":")" + url +
        R"(","size":)" + std::to_string(body.size()) + R"(,"digest":"sha256:)" + hash + "\"}]}";
    unsigned calls = 0;
    auto response = metadata;
    auto redirect = std::string(cdn);
    auto payload = body;
    auto request = [&](const fetch::Request& get) -> Response {
        const auto& [host, path, limit, kind, authenticated] = get;
        expect(!authenticated, "unexpected authorization");
        expect((host == "api.github.com") == (kind == fetch::Resource::metadata), "wrong resource type");
        ++calls;
        if (host == "api.github.com") {
            expect(path == "/repos/acme/openapi/releases/tags/v1.5" && limit >= metadata.size(),
                   "API endpoint");
            return {200, {}, bytes(response)};
        }
        expect(limit == body.size(), "asset not bounded by the reported size");
        if (host == "github.com") {
            expect(path == "/acme/openapi/releases/download/v1.5/openapi.hlib", "download endpoint");
            return {302, redirect, {}};
        }
        expect(host == "release-assets.githubusercontent.com" && path == "/package?key=a%2Bb",
               "CDN URL changed");
        return {200, {}, payload};
    };
    const auto download = [&] { return fetch::github(openapi, request); };
    expect(download() == body && calls == 3, "GitHub release did not round-trip");
    for (const auto& [from, to, reason] : std::initializer_list<std::array<std::string_view, 3>>{
             {"true", "false", "immutable"},
             {"false", "true", "immutable"},
             {"\"immutable\":true,", "", "immutable"},
             {"v1.5", "v1.5.0", "tag"},
             {"uploaded", "new", "ambiguous"},
             {"openapi.hlib", "other.hlib", "no asset"},
             {"github.com/acme", "github.com/other", "different URL"},
             {"sha256:", "none:", "SHA-256"}}) {
        response = changed(metadata, from, to);
        calls = 0;
        reject(download, reason);
        expect(calls == 1, "downloaded bytes before verifying metadata");
    }
    response = metadata;
    reject([&] { (void)fetch::github({openapi.name, url, std::string(64, '0')}, request); }, "disagrees");
    for (auto target : {"http://release-assets.githubusercontent.com/x", "https://evil.invalid/x",
                        "https://release-assets.githubusercontent.com.evil.invalid/x",
                        "https://release-assets.githubusercontent.com@evil.invalid/x", "/untrusted"}) {
        redirect = target;
        reject(download, "redirect");
    }
    redirect = cdn;
    payload.back() ^= 1;
    reject(download, "SHA-256");
    payload.pop_back();
    reject(download, "size");
    reject([&] { (void)fetch::github(openapi, [](const fetch::Request&) { return Response{429, {}, {}}; }); },
           "rate limit");

    // The authenticated path uses the numeric asset ID on the API. No
    // request or redirect callback is ever given a credential.
    const auto with_id = changed(metadata, "\"size\":", "\"id\":8102345,\"size\":");
    response = with_id;
    calls = 0;
    bool direct = false;
    auto private_release = [&](const fetch::Request& get) -> Response {
        ++calls;
        if (get.resource == fetch::Resource::metadata) {
            expect(get.authenticated && get.host == "api.github.com" &&
                       get.path == "/repos/acme/openapi/releases/tags/v1.5",
                   "private metadata request");
            return {200, {}, bytes(response)};
        }
        expect(get.limit == body.size(), "private asset length");
        if (get.host == "api.github.com") {
            expect(get.authenticated && get.path == "/repos/acme/openapi/releases/assets/8102345",
                   "private asset request");
            if (!direct)
                return {302, std::string(cdn), {}};
        } else {
            expect(get.host == "release-assets.githubusercontent.com" && !get.authenticated,
                   "authorization passed to CDN");
        }
        return {200, {}, body};
    };
    expect(fetch::github(openapi, private_release, true) == body && calls == 3, "private CDN asset");
    direct = true;
    calls = 0;
    expect(fetch::github(openapi, private_release, true) == body && calls == 2, "private streamed asset");
    for (auto id : {"0", "-1", "1.5", "9007199254740992"}) {
        response = changed(with_id, "8102345", id);
        calls = 0;
        reject([&] { (void)fetch::github(openapi, private_release, true); }, "asset ID");
        expect(calls == 1, "invalid asset ID reached the download");
    }
    response = changed(with_id, "true", "false");
    reject([&] { (void)fetch::github(openapi, private_release, true); }, "immutable");
    reject([&] { (void)fetch::https({"github.com", "/asset", 10, fetch::Resource::archive, true}); },
           "restricted to the GitHub API");
}

struct Sandbox {
    fs::path directory = fs::current_path() / ("fetch-test-" + std::to_string(GetCurrentProcessId()));
    Sandbox() {
        expect(fs::create_directory(directory), "scratch directory already exists");
    }
    ~Sandbox() {
        std::error_code ec;
        fs::remove_all(directory, ec);
    }
};
void graph() {
    Sandbox temp;
    const auto file = temp.directory / "workspace.hap";
    const auto declarations =
        std::string(R"(⟨libraries: [⟨name: "acme/openapi", release: ")") + url + R"("⟩]⟩)";
    publish(file, view(declarations));
    auto ws = discover(temp.directory);
    Pin numbers{"acme/totals", "https://github.com/acme/totals/releases/download/2.0.4/math.hlib", {}};
    const auto math = encode(sample(numbers));
    numbers.sha256 = hex(sha256(math));
    auto lib = sample(openapi);
    lib.dependencies.emplace(numbers.name, numbers);
    lib.members.at(lib.name).info.needs.emplace("math", workspace::manifest::Need{numbers.name, {}});
    auto data = encode(lib);
    expect(encode(decode(data, temp.directory)) == data, "archive did not round-trip");
    for (size_t size = 0; size < data.size(); ++size)
        reject([&] { (void)decode(View(data).first(size), temp.directory); }, "artifact");
    auto extra = data;
    extra.push_back(0);
    reject([&] { (void)decode(extra, temp.directory); }, "trailing");
    for (const auto value : {0, 0x80, 0xc2, 0xff}) {
        auto malformed = data;
        malformed.back() = static_cast<uint8_t>(value);
        reject([&] { (void)decode(malformed, temp.directory); }, "source size or encoding");
    }
    for (const auto* stem :
         {"../escape", "workspace", "package", "NUL", "con", "cOm1", "aux", "api/other", "API"}) {
        auto malformed = lib;
        malformed.members.at(lib.name).sources[stem] = "Empty ← 1\n";
        reject([&] { (void)encode(malformed); }, "invalid Hapanta library");
    }
    const auto lock = temp.directory / "workspace.lock";
    unsigned hits = 0;
    bool broken = true;
    const Restore online{false, [&](const Pin& pin) -> Bytes {
                             ++hits;
                             if (pin.name == openapi.name)
                                 return published(pin, data);
                             expect(pin == numbers, "lost a transitive pin");
                             if (broken)
                                 throw std::runtime_error("connection lost");
                             return published(pin, math);
                         }};
    reject([&] { (void)workspace::dist::fetch(ws, online); }, "connection lost");
    expect(!fs::exists(lock), "partial lock after failed download");
    broken = false;
    hits = 0;
    const auto first = workspace::dist::fetch(ws, online);
    expect(first.pins.size() == 2 && first.downloaded.size() == 2 && hits == 2 && first.changed,
           "failed to restore a transitive graph");
    const auto saved = read(lock);
    expect(saved == bytes(lock_text(first.pins)), "noncanonical workspace lock");
    const auto second = workspace::dist::fetch(ws, online);
    expect(!second.changed && second.downloaded.empty() && hits == 2, "repeat fetch reached network");
    expect(installed(ws).pins == first.pins, "ordinary build did not reuse the offline lock");
    // An inspection batch holds one verified view. A later batch must
    // verify the archive again and observe changes to the lock or bytes.
    const auto archive =
        temp.directory / ".hapanta/libraries" / first.pins.at(openapi.name).sha256 / "library.hlib";
    workspace::Snapshot batch;
    workspace::Query app(batch), peer(batch);
    const auto graph = app.packages(temp.directory);
    publish(archive, view("modified"));
    expect(peer.packages(temp.directory) == graph && peer.dependencies().contains(utf8(archive)) &&
               peer.dependencies().contains(utf8(lock)),
           "inspection did not reuse or report the verified inputs");
    workspace::Snapshot next_batch;
    workspace::Query check(next_batch);
    reject([&] { (void)check.packages(temp.directory); }, "SHA-256 mismatch");
    expect(check.dependencies().contains(utf8(archive)), "failed archive verification lost its input");
    publish(archive, data);
    auto conflict = numbers;
    conflict.release = changed(numbers.release, "2.0.4", "2.0.5");
    ws.libraries.emplace(numbers.name, conflict);
    reject([&] { (void)workspace::dist::fetch(ws, {true, {}}); }, "conflicting exact releases");
    reject([&] { (void)workspace::dist::fetch(ws, online); }, "conflicting exact releases");
    expect(hits == 2, "fetched a conflicting direct release");
    ws.libraries.at(numbers.name) = numbers;
    ws.libraries.at(numbers.name).sha256.assign(64, '0');
    reject([&] { (void)workspace::dist::fetch(ws, online); }, "conflicting SHA-256");
    ws.libraries.erase(numbers.name);
    ws.libraries.at(openapi.name).release = changed(url, "v1.5", "v1.5.0");
    reject([&] { (void)workspace::dist::fetch(ws, online); }, "identity mismatch");
    expect(read(lock) == saved, "existing lock changed after a failed upgrade");
    publish(file, view("⟨libraries: []⟩"));
    ws = discover(temp.directory);
    reject([&] { (void)installed(ws); }, "complete dependency graph");
    expect(workspace::dist::fetch(ws, {}).changed && installed(ws).pins.empty(),
           "removed release stayed available");
}
void locked_preflight() {
    Sandbox temp;
    const auto spec =
        std::string(R"(⟨libraries: [⟨name: "acme/openapi", release: ")") + url +
        R"("⟩ ⋄ ⟨name: "acme/totals", release: "https://github.com/acme/totals/releases/download/v1.5/math.hlib"⟩]⟩)";
    publish(temp.directory / "workspace.hap", view(spec));
    const auto ws = discover(temp.directory);
    auto previous = ws.libraries;
    previous.erase("acme/totals");
    previous.at(openapi.name).sha256 = hex(sha256(encode(sample(openapi))));
    const auto lock = temp.directory / "workspace.lock";
    publish(lock, view(lock_text(previous)));
    unsigned hits = 0;
    const Restore restore{true, [&](const Pin& pin) {
                              ++hits;
                              return encode(sample(pin));
                          }};
    reject([&] { (void)workspace::dist::fetch(ws, restore); }, "acme/totals");
    expect(hits == 0 && read(lock) == bytes(lock_text(previous)) && !fs::exists(temp.directory / ".hapanta"),
           "a stale direct pin performed I/O before lock validation");
}
void command_snapshot() {
    Sandbox temp;
    const auto manifest = temp.directory / "package.hap";
    const auto prices = temp.directory / "prices.hap";
    const auto left = temp.directory / "left.hap", right = temp.directory / "right.hap";
    publish(temp.directory / "workspace.hap", view("⟨members: []⟩"));
    publish(manifest, view(R"(⟨name: "shop/account"⟩)"));
    publish(prices, view("Double n ⇐ n + n\nTriple n ⇐ 3 × n\n"));
    publish(left, view("x ← here.prices.Double 2\n"));
    publish(right, view("y ← here.prices.Triple 2\n"));

    workspace::BuildSession build(temp.directory);
    const auto a = workspace::resolve(left, {}, &build);
    expect(a.size() == 2 && a.front().body.size() == 1 && a.front().body.front().name == "Double",
           "first target did not prune the shared module");
    // Editing an already loaded dependency between targets must neither
    // change the active build nor leak the first target's pruned syntax.
    publish(manifest, view(R"(⟨name: "shop/updated"⟩)"));
    publish(prices, view("Triple n ⇐ n + n + n\n"));
    const auto b = workspace::resolve(right, {}, &build);
    expect(b.size() == 2 && b.front().body.size() == 1 && b.front().body.front().name == "Triple" &&
               b.front().body.front().at.line == 2 && b.back().module == "shop/account/right",
           "second target did not use independent syntax from the original inputs");
    workspace::BuildSession next(temp.directory);
    const auto c = workspace::resolve(right, {}, &next);
    expect(c.size() == 2 && c.front().body.size() == 1 && c.front().body.front().at.line == 1 &&
               c.back().module == "shop/updated/right",
           "a new build did not observe changed inputs");
}
void batch_visibility() {
    Sandbox temp;
    const auto root = temp.directory;
    const auto app = root / "app", lib = root / "api", extra = root / "unlisted";
    const auto source = app / "entry.hap";
    workspace::Snapshot batch({{root / "workspace.hap", R"(⟨members: "app"‿"api"⟩)"},
                               {app / "package.hap", R"(⟨name: "shop/app", needs: ⟨calc: "shop/api"⟩⟩)"},
                               {lib / "package.hap", R"(⟨name: "shop/api"⟩)"},
                               {extra / "package.hap", R"(⟨name: "shop/other"⟩)"},
                               {source, "Value ← 42\n"}});
    workspace::Query left(batch), right(batch), outside(batch), final(batch);
    (void)left.source(source);
    const auto a = left.packages(app);
    const auto b = right.packages(lib);
    expect(a == b && b->local.packages.size() == 2, "listed members used different workspace graphs");
    expect(right.dependencies().contains(utf8(app / "package.hap")) &&
               right.dependencies().contains(utf8(root / "workspace.hap")) &&
               !right.dependencies().contains(utf8(source)),
           "batch leaked root-specific probes");
    const auto c = outside.packages(extra);
    expect(c != a && c->local.packages.contains("shop/other"), "unlisted entry lost its private view");
    const auto d = final.packages(app);
    expect(!d->local.packages.contains("shop/other") &&
               !final.dependencies().contains(utf8(extra / "package.hap")),
           "unlisted entry became available to a listed member");
}
void concurrent_builds() {
    Sandbox temp;
    using Operation = Guard::Operation;
    {
        Guard building(temp.directory, Operation::build);
        reject([&] { Guard other(temp.directory, Operation::build); }, "workspace build lock");
        // Fetch has its own compare-and-publish protocol and lock.
        Guard restoring(temp.directory, Operation::restore);
        reject([&] { Guard other(temp.directory, Operation::restore); }, "cannot begin lock update");
    }
    // The guard file can survive a process. Only an open handle is busy.
    Guard next(temp.directory, Operation::build);
}
void concurrent_edits() {
    Sandbox temp;
    const auto file = temp.directory / "workspace.hap";
    const auto lock = temp.directory / "workspace.lock";
    const auto spec = std::string(R"(⟨libraries: [⟨name: "acme/openapi", release: ")") + url + R"("⟩]⟩)";
    publish(file, view(spec));
    auto ws = discover(temp.directory);
    const auto data = encode(sample(openapi));
    const auto download = [&](const Pin& pin) {
        publish(file, view("⟨libraries: []⟩"));
        return published(pin, data);
    };
    reject([&] { (void)workspace::dist::fetch(ws, {false, download}); }, "workspace.hap changed");
    expect(!fs::exists(lock), "overwrote a concurrent workspace edit");
    publish(file, view(spec));
    const auto replacement = bytes(lock_text({}));
    const auto refresh = [&](const Pin& pin) {
        publish(lock, replacement);
        return published(pin, data);
    };
    reject([&] { (void)workspace::dist::fetch(ws, {false, refresh}); }, "workspace.lock changed");
    expect(read(lock) == replacement, "overwrote a concurrent lock edit");
}
} // namespace

int main() try {
    github();
    graph();
    locked_preflight();
    command_snapshot();
    batch_visibility();
    concurrent_builds();
    concurrent_edits();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
