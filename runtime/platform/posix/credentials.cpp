#include "standard/security/security.hpp"
#include "standard/security/crypto.hpp"
#include <cerrno>
#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <Security/Security.h>
#else
#include <linux/keyctl.h>
#include <sys/random.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace hap::rt::lib {
bool random_bytes(std::span<unsigned char> data) {
#ifdef __APPLE__
    return data.empty() || SecRandomCopyBytes(kSecRandomDefault, data.size(), data.data()) == errSecSuccess;
#else
    while (!data.empty()) {
        auto n = getrandom(data.data(), std::min<size_t>(data.size(), 65536), 0);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return false;
        data = data.subspan(static_cast<size_t>(n));
    }
    return true;
#endif
}
// Never search by prefix or fall back to a file or environment variable.
std::shared_ptr<Secret> credential(const std::string& target) {
    if (target.empty() || target.size() > 4095 || target.find('\0') != target.npos)
        return nullptr;
    auto secret = std::make_shared<Secret>();
#ifdef __APPLE__
    CFStringRef name =
        CFStringCreateWithBytes(nullptr, reinterpret_cast<const UInt8*>(target.data()),
                                static_cast<CFIndex>(target.size()), kCFStringEncodingUTF8, false);
    if (!name)
        return nullptr;
    const void* keys[] = {kSecClass, kSecAttrService, kSecAttrAccount, kSecMatchLimit, kSecReturnData};
    const void* values[] = {kSecClassGenericPassword, CFSTR("Hapanta"), name, kSecMatchLimitOne,
                            kCFBooleanTrue};
    CFDictionaryRef request = CFDictionaryCreate(nullptr, keys, values, 5, &kCFTypeDictionaryKeyCallBacks,
                                                 &kCFTypeDictionaryValueCallBacks);
    CFRelease(name);
    if (!request)
        return nullptr;
    CFTypeRef data = nullptr;
    auto result = SecItemCopyMatching(request, &data);
    CFRelease(request);
    if (result != errSecSuccess || !data)
        return nullptr;
    struct Release {
        CFTypeRef data;
        ~Release() {
            CFRelease(data);
        }
    } release{data};
    if (CFGetTypeID(data) != CFDataGetTypeID())
        return nullptr;
    auto value = static_cast<CFDataRef>(data);
    auto n = CFDataGetLength(value);
    if (n <= 0 || n > 65536)
        return nullptr;
    auto start = CFDataGetBytePtr(value);
    secret->data.assign(start, start + n);
#else
    // Restrict lookup to type user in this session's keyring. Key
    // permissions, revocation and expiry remain under kernel control.
    long id = syscall(SYS_keyctl, KEYCTL_SEARCH, KEY_SPEC_SESSION_KEYRING, "user", target.c_str(), 0);
    if (id <= 0)
        return nullptr;
    long n = syscall(SYS_keyctl, KEYCTL_READ, id, nullptr, 0, 0);
    if (n <= 0 || n > 65536)
        return nullptr;
    secret->data.resize(static_cast<size_t>(n));
    if (syscall(SYS_keyctl, KEYCTL_READ, id, secret->data.data(), n, 0) != n)
        return nullptr;
#endif
    return secret;
}
} // namespace hap::rt::lib
