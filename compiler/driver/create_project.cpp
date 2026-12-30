#include "driver/project.hpp"
#include "driver/process.hpp"

#include <algorithm>
#include <stdexcept>

namespace hap::driver {
namespace fs = std::filesystem;

// The generator reads its source files as bundled resources. Only the
// requested output parent is writable, even outside the current directory.
void ProjectCommand::starter(int argc, wchar_t** argv) {
    const auto root = tools() / "tools" / "starters";
    require_local_project_path(root);
    args = {argv[0], L"run", (root / "main.hap").wstring(), L"--grant", L"argv", L"--grant", L"stdout"};
    if (argc != 4) {
        args.emplace_back(L"--");
        args.insert(args.end(), argv + 2, argv + argc);
        return;
    }
    auto target = fs::absolute(argv[3]).lexically_normal();
    if (target.filename().empty())
        target = target.parent_path();
    if (fs::exists(target))
        throw std::invalid_argument("destination already exists");
    auto bundle = [&](const fs::path& folder, std::wstring prefix) {
        require_local_project_path(folder);
        for (auto& item : fs::recursive_directory_iterator(folder)) {
            require_local_project_path(item.path());
            if (!item.is_regular_file())
                continue;
            // Record field names can contain slashes but cannot contain periods.
            auto key = item.path().lexically_relative(folder).generic_wstring();
            std::replace(key.begin(), key.end(), L'.', L'#');
            args.insert(args.end(), {L"--resource", prefix + key + L"=" + item.path().wstring()});
        }
    };
    const auto templates = root / "templates";
    require_local_project_path(templates);
    for (auto& dir : fs::directory_iterator(templates))
        if (dir.is_directory() && dir.path().filename() == argv[2])
            bundle(dir.path(), L"");
    bundle(root / "operations", L"operations/");
    const auto notices = tools() / "standard" / "NOTICE.txt";
    require_local_project_path(notices);
    args.insert(args.end(), {L"--resource", L"HAPANTA-NOTICES#txt=" + notices.wstring()});
    args.insert(args.end(), {L"--grant", L"files=manage:" + target.parent_path().wstring(),
                             L"--", argv[2], target.filename().wstring()});
}
} // namespace hap::driver
