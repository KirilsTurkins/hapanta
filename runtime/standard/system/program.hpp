#pragma once
#include "standard/data/library.hpp"
#include <filesystem>

namespace hap::rt::lib {
// The launch directory belongs to the grant, never to an untrusted request.
// A single grant keeps the historic absolute-path spelling. A named grant
// admits a fixed set of programs with individually chosen working directories.
struct Program final : Opaque {
    std::filesystem::path file, directory;
};

template<class Resolve>
V program_grant(const std::string& value, Resolve resolve) {
    auto entry = [&](const std::string& file, const std::string& directory) {
        auto program = std::make_shared<Program>();
        program->file = resolve(file);
        program->directory = directory.empty() ? program->file.parent_path() :
                                                 std::filesystem::path(std::u8string(directory.begin(), directory.end()));
        require(program->directory.is_absolute() && std::filesystem::is_directory(program->directory),
                "spawn requires an absolute working directory");
        return resource(program);
    };
    require(value.find('\0') == value.npos, "NUL in program grant");
    if (!value.starts_with("set|"))
        return entry(value, "");
    Fields programs;
    size_t i = 4;
    auto part = [&]() {
        require(i <= value.size(), "incomplete named program grant");
        auto end = value.find('|', i);
        auto s = value.substr(i, end - i);
        i = end == value.npos ? value.size() + 1 : end + 1;
        return s;
    };
    do {
        auto name = part();
        require(!name.empty() && name.size() <= 64 && name[0] >= 'a' && name[0] <= 'z' &&
                    name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789") == name.npos,
                "invalid program name");
        require(programs.size() < 64 && !programs.contains(name), "too many or duplicate programs");
        auto file = part();
        programs.emplace(std::move(name), entry(file, part()));
    } while (i <= value.size());
    return record(std::move(programs));
}
} // namespace hap::rt::lib
