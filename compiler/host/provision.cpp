#include "receipt.hpp"
#include <iostream>
#include <string_view>

namespace fs = std::filesystem;
using namespace hap::receipt;
int wmain(int argc, wchar_t** argv) try {
    if (argc == 2 && std::wstring_view(argv[1]) == L"--version") {
        std::cout << "Hapanta " HAPANTA_VERSION "\n";
        return 0;
    }
    if (argc != 2)
        throw std::invalid_argument("expected the local toolchain output directory");
    const auto dir = fs::path(argv[1]);
    const auto file = dir / L"hapanta.local";
    if (local(read(file)))
        return 0;
    const auto token = issue();
    auto stage = dir / (L"hapanta.local." + std::to_wstring(GetCurrentProcessId()));
    const auto f =
        CreateFileW(stage.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        throw std::runtime_error("cannot create temporary receipt");
    DWORD n = 0;
    const auto ok = WriteFile(f, token.data(), static_cast<DWORD>(token.size()), &n, nullptr);
    if (!CloseHandle(f) || !ok || n != token.size() || !local(read(stage)) ||
        !MoveFileExW(stage.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(stage.c_str());
        throw std::runtime_error("cannot verify and publish the local Windows receipt");
    }
    return 0;
} catch (const std::exception& e) {
    std::cerr << "provision: " << e.what() << '\n';
    return 1;
}
