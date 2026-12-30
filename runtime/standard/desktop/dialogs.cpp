#include "standard/security/grant.hpp"
#include "standard/data/exports.hpp"
#include "standard/desktop/interaction.hpp"
#include "standard/system/path.hpp"
#ifdef _WIN32
#include "standard/desktop/windows.hpp"

#include <shobjidl.h>
#include <wrl/client.h>
#include <cstring>
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "uuid.lib")
#else
#include "standard/desktop/host_services.hpp"
#include "standard/data/unicode.hpp"
#include "platform/posix/root.hpp"
#endif

namespace hap::rt::lib {
namespace {
struct Picker final : Opaque {};
struct Clipboard final : Opaque {};
#ifdef _WIN32
using Microsoft::WRL::ComPtr;
HWND activated() {
    auto input = ui::interaction;
    if (!input || Monotonic::now() >= input->deadline || input->used.exchange(true))
        return nullptr;
    auto handle = static_cast<HWND>(input->window);
    DWORD owner = 0;
    return handle && GetWindowThreadProcessId(handle, &owner) && owner == GetCurrentProcessId() ? handle
                                                                                                : nullptr;
}
struct Apartment {
    HRESULT code = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    ~Apartment() {
        if (SUCCEEDED(code))
            CoUninitialize();
    }
};
V choose(const V& arg, const V& options, bool save, Site) {
    (void)handle<Picker>(arg);
    auto parent = activated();
    if (!parent)
        return outcome("denied");
    Apartment ready;
    ComPtr<IFileDialog> dialog;
    if (FAILED(ready.code) || FAILED(CoCreateInstance(save ? CLSID_FileSaveDialog : CLSID_FileOpenDialog,
                                                      nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))))
        return outcome("unavailable");
    DWORD flags{};
    if (FAILED(dialog->GetOptions(&flags)) ||
        FAILED(dialog->SetOptions(flags | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR | FOS_DONTADDTORECENT |
                                  FOS_PATHMUSTEXIST | FOS_NODEREFERENCELINKS |
                                  (save ? FOS_OVERWRITEPROMPT : FOS_FILEMUSTEXIST))))
        return outcome("unavailable");
    if (has(options, "title")) {
        auto title = wide(string(field(options, "title")));
        if (title.size() > 256 || FAILED(dialog->SetTitle(title.c_str())))
            return outcome("invalid");
    }
    if (save && has(options, "name")) {
        auto name = wide(string(field(options, "name")));
        if (name.empty() || name.size() > 255 || name.find_first_of(L"\\/:?*\"<>|") != name.npos ||
            FAILED(dialog->SetFileName(name.c_str())))
            return outcome("invalid");
    }
    auto status = dialog->Show(parent);
    if (status == HRESULT_FROM_WIN32(ERROR_CANCELLED))
        return outcome("cancelled");
    ComPtr<IShellItem> item;
    PWSTR path{};
    if (FAILED(status) || FAILED(dialog->GetResult(&item)) ||
        FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)))
        return outcome("unavailable");
    std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> owned(path, CoTaskMemFree);
    try {
        return tag("picked", selected_file(path, save));
    } catch (const std::invalid_argument&) {
        return outcome("unavailable");
    }
}
struct Open {
    bool active;
    explicit Open(HWND window) : active(OpenClipboard(window) != 0) {}
    ~Open() {
        if (active)
            CloseClipboard();
    }
};
struct Lock {
    HGLOBAL data;
    void* memory;
    explicit Lock(HGLOBAL h) : data(h), memory(GlobalLock(h)) {}
    ~Lock() {
        if (memory)
            GlobalUnlock(data);
    }
};
#else
using namespace ui::display;
std::shared_ptr<Channel> activated() {
    auto input = ui::interaction;
    if (!input || Monotonic::now() >= input->deadline || input->used.exchange(true))
        return {};
    return input->services.lock();
}

// A selected file carries its own pinned directory descriptor. The only
// admissible path is unit, which Location resolves to this one leaf.
V selected(const std::string& path, bool save) {
    using namespace rooted;
    auto slash = path.find_last_of('/');
    if (!path.starts_with('/') || path.find('\0') != path.npos || slash == path.size() - 1 ||
        invalid_utf8(path) != path.npos)
        return outcome("unavailable");
    auto leaf = path.substr(slash + 1);
    if (leaf == "." || leaf == "..")
        return outcome("unavailable");
    auto root = std::make_shared<Root>();
    root->read = !save;
    root->replace = save;
    root->selected = leaf;
    auto parent = path.substr(0, std::max<size_t>(1, slash));
    root->directory = Descriptor(::open(parent.c_str(), directory_flags | O_NOFOLLOW | O_CLOEXEC));
    if (!root->directory)
        return outcome("unavailable");
    Location where(*root, unit());
    if (save ? !where.replaceable() : !where.regular(O_RDONLY))
        return outcome("unavailable");
    return tag("picked", record({{"file", resource(root)}, {"path", unit()}, {"name", text(leaf)}}));
}
V choose(const V& arg, const V& spec, bool save, Site site) {
    (void)handle<Picker>(arg);
    auto display = activated();
    if (!display)
        return outcome("denied");
    Request request{save ? Request::save : Request::open, {}, {}};
    if (has(spec, "title"))
        request.title = string(field(spec, "title"));
    if (save && has(spec, "name"))
        request.value = string(field(spec, "name"));
    if (request.title.find('\0') != request.title.npos || request.value.find('\0') != request.value.npos)
        return outcome("invalid");
    auto reply = display->ask(std::move(request));
    if (reply.tag == "uri") {
        if (invalid_utf8(reply.value) != reply.value.npos)
            return outcome("unavailable");
        auto path = apply(field(spec, "resolve"), text(reply.value), site);
        if (!has(path, "decoded"))
            return outcome("unavailable");
        return selected(string(field(path, "decoded")), save);
    }
    if (reply.tag == "path")
        return selected(reply.value, save);
    return outcome(reply.tag);
}
#endif
size_t budget(const V& spec) {
    auto requested = count(field(spec, "limit"));
    require(requested > 0 && requested <= (1u << 20), "expected clipboard byte limit up to 1 MiB");
    return requested;
}
} // namespace
HAP_GRANT(picker) {
    bare(value);
    return resource(std::make_shared<Picker>());
}
HAP_GRANT(clipboard) {
    bare(value);
    return resource(std::make_shared<Clipboard>());
}
HAP_STD(desktop,PickFile) {
    return choose(a, b, false, site);
}
HAP_STD(desktop,SaveFile) {
    return choose(a, b, true, site);
}
HAP_STD(desktop,ReadClipboard) {
    (void)handle<Clipboard>(a);
    auto parent = activated();
    if (!parent)
        return outcome("denied");
    auto limit = budget(b);
    if (string(field(b, "media")) != "text/plain")
        return outcome("unsupported");
#ifdef _WIN32
    Open opened(parent);
    if (!opened.active)
        return outcome("unavailable");
    auto data = GetClipboardData(CF_UNICODETEXT);
    if (!data)
        return outcome("empty");
    auto maximum = std::min<size_t>(limit + 1, GlobalSize(data) / sizeof(wchar_t));
    Lock lock(data);
    if (!lock.memory)
        return outcome("unavailable");
    auto start = static_cast<const wchar_t*>(lock.memory);
    auto end = std::find(start, start + maximum, L'\0');
    if (end == start + maximum)
        return tag("limit", natural(limit));
    try {
        auto value = narrow(std::wstring_view(start, static_cast<size_t>(end - start)));
        if (value.size() > limit)
            return tag("limit", natural(limit));
        return tag("read", text(std::move(value)));
    } catch (const std::invalid_argument&) {
        return outcome("invalidText");
    }
#else
    auto result = parent->ask({Request::read, {}, {}, limit});
    if (result.tag == "limit" || result.value.size() > limit)
        return tag("limit", natural(limit));
    if (result.tag != "read")
        return outcome(result.tag);
    if (invalid_utf8(result.value) != result.value.npos || result.value.find('\0') != result.value.npos)
        return outcome("invalidText");
    return tag("read", text(std::move(result.value)));
#endif
}
HAP_STD(desktop,WriteClipboard) {
    (void)handle<Clipboard>(a);
    auto parent = activated();
    if (!parent)
        return outcome("denied");
    auto limit = budget(b);
    if (string(field(b, "media")) != "text/plain")
        return outcome("unsupported");
    auto value = string(field(b, "text"));
    if (value.size() > limit)
        return tag("limit", natural(limit));
    if (value.find('\0') != value.npos)
        return outcome("invalidText");
#ifdef _WIN32
    auto data = wide(value);
    auto n = (data.size() + 1) * sizeof(wchar_t);
    auto block = GlobalAlloc(GMEM_MOVEABLE, n);
    if (!block)
        return outcome("unavailable");
    {
        Lock lock(block);
        if (!lock.memory) {
            GlobalFree(block);
            return outcome("unavailable");
        }
        std::memcpy(lock.memory, data.c_str(), n);
    }
    Open opened(parent);
    if (!opened.active || !EmptyClipboard() || !SetClipboardData(CF_UNICODETEXT, block)) {
        GlobalFree(block);
        return outcome("unavailable");
    }
#else
    auto result = parent->ask({Request::write, {}, value, limit});
    if (result.tag != "written")
        return outcome(result.tag);
#endif
    return tag("written", natural(value.size()));
}
} // namespace hap::rt::lib
