#include "standard/web/identity.hpp"
#include "standard/data/unicode.hpp"
#include "standard/security/security.hpp"
#include "standard/security/crypto.hpp"
#include "standard/data/codec.hpp"
#ifdef _WIN32
#include <sddl.h>
#pragma comment(lib, "advapi32.lib")
#elif defined(__APPLE__)
#include <OpenDirectory/OpenDirectory.h>
#else
#include <filesystem>
#include <pwd.h>
#endif
namespace hap::rt::lib::auth {
namespace {
using namespace std::chrono;
constexpr std::string_view login = "/_hapanta/sign-in", logout = "/_hapanta/sign-out";
#ifdef __APPLE__
template <class T> struct ScopedCF {
    T value;
    ~ScopedCF() {
        if (value)
            CFRelease(value);
    }
};
CFStringRef cf_string(std::string_view input) {
    return CFStringCreateWithBytes(nullptr, reinterpret_cast<const UInt8*>(input.data()), input.size(),
                                   kCFStringEncodingUTF8, false);
}
#endif
std::shared_ptr<Principal> verify_user(const std::string& profile, const std::string& username,
                                       const std::string& password) {
    if (username.empty() || username.size() > 256 || password.empty() || password.size() > 1024 ||
        username.find_first_of("\\/@") != username.npos || username.find('\0') != username.npos ||
        password.find('\0') != password.npos)
        return {};
#ifdef _WIN32
    // The local Windows security provider validates the password. The
    // profile links an account SID to exactly one application identity.
    auto name = wide(username);
    auto secret = wide(password);
    NativeHandle token;
    auto ok = LogonUserW(name.c_str(), L".", secret.c_str(), LOGON32_LOGON_NETWORK, LOGON32_PROVIDER_DEFAULT,
                         &token.value);
    crypto::erase(secret.data(), secret.size() * sizeof(wchar_t));
    if (!ok)
        return {};
    DWORD n = 0;
    GetTokenInformation(token.value, TokenUser, nullptr, 0, &n);
    if (!n || n > (1u << 16))
        return {};
    std::vector<unsigned char> data(n);
    if (!GetTokenInformation(token.value, TokenUser, data.data(), n, &n))
        return {};
    auto user = reinterpret_cast<TOKEN_USER*>(data.data());
    LPWSTR raw{};
    if (!ConvertSidToStringSidW(user->User.Sid, &raw))
        return {};
    auto sid = narrow(raw);
    LocalFree(raw);
    return account_user(profile, sid);
#elif defined(__APPLE__)
    ScopedCF<ODNodeRef> node{
        ODNodeCreateWithNodeType(nullptr, kODSessionDefault, kODNodeTypeLocalNodes, nullptr)};
    ScopedCF<CFStringRef> name{cf_string(username)}, secret{cf_string(password)};
    if (!node.value || !name.value || !secret.value)
        return {};
    ScopedCF<ODRecordRef> record{
        ODNodeCopyRecord(node.value, kODRecordTypeUsers, name.value, kODAttributeTypeUniqueID, nullptr)};
    if (!record.value || !ODRecordVerifyPassword(record.value, secret.value, nullptr))
        return {};
    ScopedCF<CFArrayRef> values{ODRecordCopyValues(record.value, kODAttributeTypeUniqueID, nullptr)};
    if (!values.value || CFArrayGetCount(values.value) != 1)
        return {};
    auto id = CFArrayGetValueAtIndex(values.value, 0);
    char digits[24]{};
    if (!id || CFGetTypeID(id) != CFStringGetTypeID() ||
        !CFStringGetCString(static_cast<CFStringRef>(id), digits, sizeof(digits), kCFStringEncodingASCII) ||
        !*digits || std::string_view(digits).find_first_not_of("0123456789") != std::string_view::npos)
        return {};
    return account_user(profile, std::string("uid:") + digits);
#else
    // Linux has no kernel call for local logon. Bind an application key
    // to the canonical profile and UID. Never read a system password.
    passwd info{}, *found = nullptr;
    std::vector<char> storage(16384);
    int status;
    while ((status = getpwnam_r(username.c_str(), &info, storage.data(), storage.size(), &found)) == ERANGE &&
           storage.size() < (1u << 20))
        storage.resize(storage.size() * 2);
    if (status || !found)
        return {};
    auto sid = "uid:" + std::to_string(info.pw_uid);
    std::error_code error;
    auto location = std::filesystem::canonical(profile, error);
    if (error)
        return {};
    auto key = credential("Hapanta/sign-in/" + digest(location.native()) + "/" + sid);
    if (!key || key->data.size() < 32 ||
        !fixed_equal(password, {reinterpret_cast<const char*>(key->data.data()), key->data.size()}))
        return {};
    return account_user(profile, sid);
#endif
}
http::Response form(Binding& binding, bool signing_in) {
    auto result = http::error(200);
    result.headers.add("content-type", "text/html; charset=utf-8");
    result.headers.add("content-security-policy",
                       "default-src 'none'; form-action 'self'; base-uri 'none'; frame-ancestors 'none'");
    auto target = std::string(signing_in ? login : logout);
    auto token = binding.token(target);
    std::string label = signing_in ? "Sign in" : "Sign out";
    result.body = "<!doctype html><html lang=\"en\"><meta charset=\"utf-8\">"
                  "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\"><title>" +
                  label + "</title><main><h1>" + label + "</h1><form method=\"post\" action=\"" + target +
                  "\">"
                  "<input type=\"hidden\" name=\"_csrf\" value=\"" +
                  token + "\">";
    if (signing_in && !binding.authority->instance.empty()) {
        auto code = binding.authority->challenge("browser " + token);
        result.body += "<input type=\"hidden\" name=\"_approval\" value=\"" + code +
                       "\">"
                       "<p>Open a terminal in the project directory. Approve only your own sign-in. "
                       "This code expires in two minutes.</p><pre>hapanta account approve . " +
                       code +
                       "</pre>"
                       "<p>After approving, return here and press Sign in.</p>";
    } else if (signing_in)
        result.body +=
            "<p><label>Local account "
            "<input required name=\"user\" autocomplete=\"username\"></label></p>"
#ifdef __linux__
            "<p><label>Application key (do not enter your system password) "
#else
            "<p><label>Password "
#endif
            "<input required type=\"password\" name=\"password\" autocomplete=\"current-password\"></label></p>";
    result.body += "<button type=\"submit\">" + label + "</button></form></main></html>";
    return result;
}
struct Submission {
    std::string& data;
    http::Pairs fields;
    explicit Submission(std::string& body) : data(body) {}
    ~Submission() {
        crypto::erase(data.data(), data.size());
        for (auto& pair : fields)
            crypto::erase(pair.second.data(), pair.second.size());
    }
    const std::string& get(std::string_view key) {
        const std::string* value = nullptr;
        for (auto& pair : fields)
            if (pair.first == key) {
                http::expect(!value);
                value = &pair.second;
            }
        http::expect(value != nullptr);
        return *value;
    }
};
} // namespace
std::optional<http::Response> account(http::Delivery& request, const std::shared_ptr<Binding>& binding,
                                      Site site) {
    auto& head = request.request;
    if (head.path == "/_hapanta/peer" && binding->authority && !binding->authority->instance.empty()) {
        http::expect(head.method == "GET" && !head.headers.contains("origin") &&
                         !head.headers.contains("cookie"),
                     403);
        auto purpose = head.headers.one("x-hapanta-local-request");
        http::expect(!purpose.empty() && purpose.size() <= 8192);
        auto response = http::error(204);
        response.headers.add("x-hapanta-local-code", binding->authority->challenge("peer " + purpose));
        return response;
    }
    if (head.path != login && head.path != logout)
        return {};
    auto authority = binding->authority;
    if (!authority || authority->fixture || !request.origin.starts_with("https://"))
        return http::error(404);
    auto signing_in = head.path == login;
    if (head.method == "GET")
        return form(*binding, signing_in);
    http::expect(head.method == "POST", 405);
    http::expect(head.headers.one("origin") == request.origin, 403);
    http::expect(lower_ascii(head.headers.one("content-type")) == "application/x-www-form-urlencoded", 415);
    request.read(8192, site);
    Submission posted(head.body);
    posted.fields = http::parameters(posted.data, true);
    http::expect(binding->verify(head.path, posted.get("_csrf")), 403);
    if (signing_in) {
        {
            std::lock_guard lock(authority->guard);
            if (Monotonic::now() >= authority->throttle) {
                authority->attempts = 0;
                authority->throttle = Monotonic::now() + minutes(1);
            }
            if (++authority->attempts > 10)
                return http::error(429);
        }
        auto user =
            authority->instance.empty()
                ? verify_user(authority->profile, posted.get("user"), posted.get("password"))
                : authority->consume_approval(posted.get("_approval"), "browser " + posted.get("_csrf"));
        if (!user)
            return http::error(401);
        auto proof = std::make_shared<Proof>();
        proof->binding = binding;
        proof->principal = user;
        proof->expires = Monotonic::now() + seconds(10);
        if (!has(sign_in(authority, resource(proof)), "session"))
            return http::error(503);
    } else {
        if (!authority->revoke(binding->id))
            return http::error(503);
        binding->id.clear();
        binding->changed = true;
    }
    auto result = http::error(303);
    result.headers.add("location", "/");
    return result;
}
} // namespace hap::rt::lib::auth
