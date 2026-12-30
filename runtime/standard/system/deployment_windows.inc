// Narrow Windows primitives for the deployment capability.
constexpr auto suffix = ".exe";
std::string programs() {
    std::wstring buf(32768, 0);
    auto n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf.data(), static_cast<DWORD>(buf.size()));
    require(n && n < buf.size(), "missing LOCALAPPDATA");
    buf.resize(n);
    return utf8(fs::path(buf) / "Programs");
}
fs::path temporary(const fs::path& parent) {
    unsigned char bytes[16]{};
    if (BCryptGenRandom(nullptr, bytes, sizeof(bytes), BCRYPT_USE_SYSTEM_PREFERRED_RNG))
        return {};
    std::string name = ".stage-";
    for (auto v : bytes) {
        name += "0123456789abcdef"[v / 16];
        name += "0123456789abcdef"[v % 16];
    }
    auto path = parent / name;
    return CreateDirectoryW(path.c_str(), nullptr) ? path : fs::path{};
}
bool ordinary_directory(const fs::path& path) {
    auto attr = GetFileAttributesW(path.c_str());
    return (attr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) == FILE_ATTRIBUTE_DIRECTORY;
}
bool place(const fs::path& path, std::string_view data, bool) {
    NativeHandle file(
        CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
    DWORD n = 0;
    return file && data.size() <= MAXDWORD &&
           WriteFile(file.value, data.data(), static_cast<DWORD>(data.size()), &n, nullptr) &&
           n == data.size();
}
bool publish(const fs::path& from, const fs::path& to) {
    for (unsigned attempt = 0;; ++attempt) {
        if (MoveFileW(from.c_str(), to.c_str()))
            return true;
        auto error = GetLastError();
        if (attempt == 7 || (error != ERROR_SHARING_VIOLATION && error != ERROR_ACCESS_DENIED))
            return false;
        std::this_thread::sleep_for(20ms * (1 << attempt));
    }
}
bool scan(const std::string& name, std::string_view data) {
    if (data.empty() || data.size() > MAXDWORD)
        return false;
    const auto label = wide(name);
    HAMSICONTEXT amsi{};
    if (AmsiInitialize(L"Hapanta", &amsi) != S_OK)
        return false;
    AMSI_RESULT result{};
    auto hr = AmsiScanBuffer(amsi, const_cast<char*>(data.data()), static_cast<ULONG>(data.size()),
                             label.c_str(), nullptr, &result);
    AmsiUninitialize(amsi);
    return hr == S_OK && !AmsiResultIsMalware(result) &&
           !(result >= AMSI_RESULT_BLOCKED_BY_ADMIN_START && result <= AMSI_RESULT_BLOCKED_BY_ADMIN_END);
}
bool add_path(const fs::path& dir) {
    auto value = dir.wstring();
    if (value.find_first_of(L";%\r\n\"") != value.npos)
        return false;
    struct Key {
        HKEY handle{};
        ~Key() {
            if (handle)
                RegCloseKey(handle);
        }
    } key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Environment", 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &key.handle))
        return false;
    std::wstring old(32767, 0);
    DWORD type = REG_EXPAND_SZ, size = static_cast<DWORD>(old.size() * sizeof(wchar_t));
    auto error =
        RegQueryValueExW(key.handle, L"Path", nullptr, &type, reinterpret_cast<BYTE*>(old.data()), &size);
    if (error == ERROR_FILE_NOT_FOUND) {
        type = REG_EXPAND_SZ;
        old.clear();
    } else {
        if (error || (type != REG_SZ && type != REG_EXPAND_SZ) || size % sizeof(wchar_t))
            return false;
        old.resize(size / sizeof(wchar_t));
        if (!old.empty() && !old.back())
            old.pop_back();
        if (old.find(L'\0') != old.npos)
            return false;
    }
    for (size_t i = 0; i < old.size();) {
        auto end = old.find(L';', i);
        auto part = old.substr(i, end - i);
        if (part.size() >= 2 && part.front() == L'"' && part.back() == L'"')
            part = part.substr(1, part.size() - 2);
        if (CompareStringOrdinal(part.c_str(), -1, value.c_str(), -1, TRUE) == CSTR_EQUAL)
            return true;
        if (end == old.npos)
            break;
        i = end + 1;
    }
    if (!old.empty())
        value += L";" + old;
    if (value.size() >= 32767 ||
        RegSetValueExW(key.handle, L"Path", 0, type, reinterpret_cast<const BYTE*>(value.c_str()),
                       static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t))))
        return false;
    SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, reinterpret_cast<LPARAM>(L"Environment"),
                        SMTO_ABORTIFHUNG, 2000, nullptr);
    return true;
}
