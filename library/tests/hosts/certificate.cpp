// Opt-in Windows integration tests exercise the CurrentUser certificate lookup.
#include "standard/network/development_tls.hpp"
#include <cstdio>
#include <filesystem>
#include <memory>
#include <process.h>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
struct Identity {
    hap::rt::lib::net::DevelopmentKey key;
    HCERTSTORE store{};
    PCCERT_CONTEXT installed{};
    std::filesystem::path file;
    bool created{};

    bool cleanup() {
        bool ok = true;
        if (std::exchange(created, false) && !DeleteFileW(file.c_str())) {
            std::fputs("Cannot remove temporary certificate file\n", stderr);
            ok = false;
        }
        if (installed && !CertDeleteCertificateFromStore(std::exchange(installed, nullptr))) {
            std::fputs("Cannot remove temporary certificate from CurrentUser\\My\n", stderr);
            ok = false;
        }
        if (store)
            CertCloseStore(std::exchange(store, nullptr), 0);
        return ok;
    }

    ~Identity() { cleanup(); }

    std::wstring install() {
        std::unique_ptr<const CERT_CONTEXT, decltype(&CertFreeCertificateContext)> cert(
            key.localhost_certificate(2), CertFreeCertificateContext);
        BYTE hash[20];
        DWORD size = sizeof(hash);
        if (!CertGetCertificateContextProperty(cert.get(), CERT_SHA1_HASH_PROP_ID, hash, &size) ||
            size != sizeof(hash))
            throw std::runtime_error("Cannot read the localhost thumbprint");
        std::wstring thumbprint;
        constexpr auto digits = L"0123456789ABCDEF";
        for (auto byte : hash) {
            thumbprint += digits[byte >> 4];
            thumbprint += digits[byte & 15];
        }
        file = std::filesystem::temp_directory_path() / (L"hapanta-" + thumbprint + L".cer");
        HANDLE output = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
        if (output == INVALID_HANDLE_VALUE)
            throw std::runtime_error("Cannot create the temporary certificate file");
        created = true;
        DWORD written{};
        const auto ok = WriteFile(output, cert->pbCertEncoded, cert->cbCertEncoded, &written, nullptr);
        CloseHandle(output);
        if (!ok || written != cert->cbCertEncoded)
            throw std::runtime_error("Cannot write the temporary certificate file");

        // Only remove the context returned for this new key. Never add a trust root.
        store = CertOpenSystemStoreW(0, L"MY");
        if (!store || !CertAddCertificateContextToStore(store, cert.get(), CERT_STORE_ADD_NEW, &installed))
            throw std::runtime_error("Cannot register the temporary localhost certificate");
        return thumbprint;
    }
};
} // namespace

int wmain(int argc, wchar_t** argv) try {
    if (argc < 3 || std::wstring_view(argv[2]) != L"test")
        return 1;
    Identity identity;
    auto thumbprint = identity.install();
    // _wspawnv joins arguments with spaces. Quote the paths passed by CTest.
    std::vector<std::wstring> args(argv + 1, argv + argc);
    args.push_back(thumbprint);
    args.push_back(identity.file.wstring());
    std::vector<const wchar_t*> command;
    for (auto& arg : args) {
        arg = L"\"" + arg + L"\"";
        command.push_back(arg.c_str());
    }
    command.push_back(nullptr);
    auto status = _wspawnv(_P_WAIT, argv[1], command.data());
    if (status == -1)
        std::perror("Cannot start the Hapanta integration test");
    return identity.cleanup() ? static_cast<int>(status) : 1;
} catch (const std::exception& error) {
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
