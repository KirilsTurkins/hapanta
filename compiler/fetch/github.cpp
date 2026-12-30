#include "fetch/github.hpp"
#include "workspace/archive.hpp"
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Collections.h>

#include <cmath>

namespace hap::fetch {
namespace {
using workspace::dist::Asset;
using workspace::dist::Pin;
using namespace winrt::Windows::Data::Json;
struct Metadata {
    std::string sha256;
    size_t size{};
    std::string asset_path;
};
struct Apartment {
    Apartment() {
        winrt::init_apartment();
    }
    ~Apartment() {
        winrt::clear_factory_cache();
        winrt::uninit_apartment();
    }
};

Metadata metadata(artifact::View bytes, const Asset& asset, const Pin& pin, bool authenticated) try {
    // The projected JSON parser caches its activation factory. Keep its
    // apartment alive across every release in a transitive fetch.
    thread_local Apartment apartment;
    const auto text = std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    const auto release = JsonObject::Parse(winrt::to_hstring(text));
    if (release.GetNamedBoolean(L"draft") || !release.GetNamedBoolean(L"immutable", false))
        throw std::invalid_argument("GitHub release must be published and immutable: " + pin.release);
    if (winrt::to_string(release.GetNamedString(L"tag_name")) != asset.tag)
        throw std::invalid_argument("GitHub release tag does not match the library URL");
    Metadata result;
    for (const auto& value : release.GetNamedArray(L"assets")) {
        const auto item = value.GetObject();
        if (winrt::to_string(item.GetNamedString(L"name")) != asset.file)
            continue;
        if (!result.sha256.empty() || item.GetNamedString(L"state") != L"uploaded" ||
            winrt::to_string(item.GetNamedString(L"browser_download_url")) != pin.release)
            throw std::invalid_argument("GitHub release asset is ambiguous or has a different URL");
        const auto size = item.GetNamedNumber(L"size");
        if (!(size >= 1 && size <= workspace::dist::max_archive && std::floor(size) == size))
            throw std::invalid_argument("GitHub library must be between 1 byte and 64 MiB");
        const auto digest = winrt::to_string(item.GetNamedString(L"digest", L""));
        if (!digest.starts_with("sha256:") || !workspace::dist::digest(std::string_view(digest).substr(7)))
            throw std::invalid_argument("GitHub did not provide a SHA-256 digest for " + asset.file);
        result.sha256 = digest.substr(7);
        result.size = static_cast<size_t>(size);
        if (authenticated) {
            // Derive a same-origin API path. Do not send authorization to a
            // URL supplied by metadata, even one that looks like an API URL.
            const auto id = item.GetNamedNumber(L"id", 0.0);
            if (!(id >= 1 && id <= 9007199254740991.0 && std::floor(id) == id))
                throw std::invalid_argument("invalid GitHub release asset ID");
            result.asset_path = "/repos/" + asset.repository + "/releases/assets/" +
                                std::to_string(static_cast<uint64_t>(id));
        }
    }
    if (result.sha256.empty())
        throw std::invalid_argument("no asset named " + asset.file + " on " + asset.repository + " " +
                                    asset.tag);
    if (!pin.sha256.empty() && pin.sha256 != result.sha256)
        throw std::invalid_argument("GitHub SHA-256 disagrees with the pin for " + pin.name);
    return result;
} catch (const winrt::hresult_error&) {
    throw std::invalid_argument("invalid GitHub release metadata for " + pin.name);
}

void status(unsigned code, const Pin& pin) {
    if (code == 200)
        return;
    auto reason = "GitHub HTTP " + std::to_string(code) + " fetching " + pin.release;
    if (code == 401 || code == 404)
        reason += ". Check the release URL and repository access. Use --github-auth for private releases";
    if (code == 403 || code == 429)
        reason += ". Check repository access and the GitHub API rate limit";
    throw std::runtime_error(reason);
}

std::pair<std::string, std::string> redirect(std::string_view location) {
    constexpr std::string_view scheme = "https://";
    if (location.starts_with(scheme) && location.size() <= 16384 &&
        location.find_first_of("\\#") == location.npos &&
        std::ranges::all_of(location, [](unsigned char ch) { return ch > 32 && ch < 127; })) {
        location.remove_prefix(scheme.size());
        const auto slash = location.find('/');
        const auto host = location.substr(0, slash);
        if (slash != location.npos &&
            (host == "release-assets.githubusercontent.com" || host == "objects.githubusercontent.com" ||
             host == "github-releases.githubusercontent.com"))
            return {std::string(host), std::string(location.substr(slash))};
    }
    // Never print a signed redirect target into a build log.
    throw std::invalid_argument("refusing a release redirect outside GitHub's HTTPS asset hosts");
}
} // namespace

artifact::Bytes github(const Pin& pin, const Transport& send, bool authenticated) {
    workspace::dist::validate(pin, false);
    const auto target = workspace::dist::asset(pin.release);
    const auto path = "/repos/" + target.repository + "/releases/tags/" + target.tag;
    constexpr size_t metadata_limit = 4 * 1024 * 1024;
    const auto api = send({"api.github.com", path, metadata_limit, Resource::metadata, authenticated});
    status(api.status, pin);
    if (api.bytes.empty() || api.bytes.size() > metadata_limit)
        throw std::invalid_argument("invalid GitHub metadata size");
    const auto expected = metadata(api.bytes, target, pin, authenticated);

    auto response =
        authenticated
            ? send({"api.github.com", expected.asset_path, expected.size, Resource::archive, true})
            : send({"github.com",
                    std::string_view(pin.release).substr(std::string_view("https://github.com").size()),
                    expected.size});
    for (unsigned count = 0;
         count < 4 && (response.status == 301 || response.status == 302 || response.status == 303 ||
                       response.status == 307 || response.status == 308);
         ++count) {
        const auto [host, resource] = redirect(response.location);
        response = send({host, resource, expected.size});
    }
    status(response.status, pin);
    if (response.bytes.size() != expected.size ||
        artifact::hex(artifact::sha256(response.bytes)) != expected.sha256)
        throw std::invalid_argument("GitHub release size or SHA-256 mismatch for " + pin.name);
    return std::move(response.bytes);
}
} // namespace hap::fetch
