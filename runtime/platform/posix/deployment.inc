// File modes and atomic directory publication for Linux and macOS.
constexpr auto suffix = "";
std::string variable(const char* key) {
    auto value = std::getenv(key);
    return value ? value : "";
}
std::string programs() {
    auto home = variable("HOME");
    require(!home.empty() && home.front() == '/', "missing home directory");
    return home + "/.local/share";
}
fs::path temporary(const fs::path& parent) {
    auto pattern = (parent / ".stage-XXXXXXXX").string();
    return mkdtemp(pattern.data()) ? fs::path(pattern) : fs::path{};
}
bool ordinary_directory(const fs::path& path) {
    struct stat s{};
    return lstat(path.c_str(), &s) == 0 && S_ISDIR(s.st_mode);
}
bool write_all(int fd, std::string_view data) {
    while (!data.empty()) {
        auto n = write(fd, data.data(), data.size());
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return false;
        data.remove_prefix(static_cast<size_t>(n));
    }
    return true;
}
bool place(const fs::path& path, std::string_view data, bool executable) {
    int fd =
        ::open(path.c_str(), O_WRONLY | O_CLOEXEC | O_CREAT | O_EXCL | O_NOFOLLOW, executable ? 0755 : 0644);
    if (fd < 0)
        return false;
    bool ok = write_all(fd, data);
    return close(fd) == 0 && ok;
}
bool publish(const fs::path& from, const fs::path& to) {
#ifdef __APPLE__
    return renamex_np(from.c_str(), to.c_str(), RENAME_EXCL) == 0;
#else
    return renameat2(AT_FDCWD, from.c_str(), AT_FDCWD, to.c_str(), RENAME_NOREPLACE) == 0;
#endif
}
bool add_path(const fs::path& dir) {
    if (dir.string().find_first_of(":\r\n") != std::string::npos)
        return false;
    fs::path home = variable("HOME");
    auto shell = fs::path(variable("SHELL")).filename();
    std::string profile = ".profile";
    if (shell == "zsh") {
        profile = ".zshrc";
        if (!variable("ZDOTDIR").empty())
            home = variable("ZDOTDIR");
    } else if (shell == "bash") {
#ifdef __APPLE__
        profile = ".bash_profile";
#else
        profile = ".bashrc";
#endif
    } else if (!shell.empty() && shell != "sh" && shell != "dash")
        return false;
    if (!home.is_absolute())
        return false;
    std::string quoted = "'";
    for (char c : dir.string())
        quoted += c == '\'' ? "'\\''" : std::string(1, c);
    quoted += "'";
    auto line = "\n# Hapanta\ncase \":$PATH:\" in *:" + quoted + ":*) ;; *) export PATH=" + quoted +
                ":\"$PATH\" ;; esac\n";
    auto file = home / profile;
    int fd = ::open(file.c_str(), O_RDWR | O_APPEND | O_CREAT | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK, 0644);
    if (fd < 0)
        return false;
    struct stat s{};
    bool ok = fstat(fd, &s) == 0 && S_ISREG(s.st_mode) && s.st_size >= 0 && s.st_size <= 4194304;
    if (ok) {
        std::string contents(static_cast<size_t>(s.st_size), '\0');
        ok = read(fd, contents.data(), contents.size()) == s.st_size &&
             (contents.find(line) != contents.npos || write_all(fd, line));
    }
    return close(fd) == 0 && ok;
}
