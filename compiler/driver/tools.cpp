#include "driver/process.hpp"
#include "syntax/source.hpp"

#include <algorithm>
#include <iostream>

namespace hap::driver {
namespace fs = std::filesystem;
namespace {
// Source tools have a files grant rooted at their working directory. Launch
// external operands from their parent, retaining the spelling for diagnostics.
int run_source_tool(const fs::path& tool, const std::vector<std::wstring>& args) {
    auto first = args.begin();
    while (first != args.end() && first->size() > 1 && first->front() == L'-' && *first != L"--") {
        if (*first == L"--at")
            return execute(tool, {L"--at"});
        ++first;
    }
    const std::vector<std::wstring> options(args.begin(), first);
    if (first != args.end() && *first == L"--")
        ++first;
    auto external = [](const fs::path& p) {
        return p.has_root_path() || std::find(p.begin(), p.end(), L"..") != p.end();
    };
    if (std::none_of(first, args.end(), external))
        return execute(tool, args);
    int status = 0;
    for (auto it = first; it != args.end(); ++it) {
        auto call = options;
        fs::path cwd;
        if (external(*it)) {
            auto path = fs::absolute(*it).lexically_normal();
            if (!path.has_filename() && path != path.root_path())
                path = path.parent_path();
            cwd = path.parent_path();
            std::error_code error;
            if (!fs::is_directory(cwd, error)) {
                std::cerr << "cannot inspect " << utf8(*it) << '\n';
                return 2;
            }
            call.insert(call.end(), {L"--at", *it, path.has_filename() ? path.filename().wstring() : L"."});
        } else {
            call.insert(call.end(), {L"--", *it});
        }
        const auto work = cwd.wstring();
        status = std::max(status, execute(tool, call, work.empty() ? nullptr : work.c_str()));
        if (status > 1)
            break;
    }
    return status;
}
} // namespace
int run_tool(std::wstring_view name, const std::vector<std::wstring>& arguments) {
    auto path = tools() / (L"hapanta-" + std::wstring(name));
#ifdef _WIN32
    path += ".exe";
#endif
    if (!fs::is_regular_file(path))
        throw std::runtime_error(utf8(path.filename()) + " is missing. Select " + utf8(name) +
                                 " in the installer or follow tools/builder/README.md in a Hapanta checkout.");
    if (name == L"fmt" || name == L"lint")
        return run_source_tool(path, arguments);
    return execute(path, arguments);
}
} // namespace hap::driver
