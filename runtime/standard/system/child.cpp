#include "standard/system/child.hpp"

namespace hap::rt::lib {
namespace {
std::wstring quote(std::wstring_view arg) {
    require(arg.find(L'\0') == arg.npos, "NUL in process argument");
    std::wstring out = L"\"";
    size_t slash = 0;
    for (auto c : arg) {
        if (c == L'\\') {
            ++slash;
            continue;
        }
        out.append(c == L'"' ? 2 * slash + 1 : slash, L'\\');
        out += c;
        slash = 0;
    }
    out.append(2 * slash, L'\\');
    return out + L'"';
}

struct Attributes {
    std::vector<unsigned char> storage;
    LPPROC_THREAD_ATTRIBUTE_LIST value{};
    Attributes() {
        SIZE_T size{};
        InitializeProcThreadAttributeList(nullptr, 2, 0, &size);
        storage.resize(size);
        value = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
        require(InitializeProcThreadAttributeList(value, 2, 0, &size), "process setup failed");
    }
    Attributes(const Attributes&) = delete;
    Attributes& operator=(const Attributes&) = delete;
    ~Attributes() {
        DeleteProcThreadAttributeList(value);
    }
};
} // namespace

ChildProcess launch_child(const std::filesystem::path& executable, const Strings& args,
                          const std::filesystem::path& directory, wchar_t* environment,
                          std::span<HANDLE> handles, DWORD_PTR affinity) {
    require(handles.size() >= 3, "missing child standard handles");
    require(executable.is_absolute(), "child executable must be absolute");
    std::wstring cmd = quote(executable.native());
    for (auto& arg : args)
        cmd += L" " + quote(wide(arg));
    require(cmd.size() < 32767, "process arguments too long");
    NativeHandle group(CreateJobObjectW(nullptr, nullptr));
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION policy{};
    policy.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    require(group && SetInformationJobObject(group.value, JobObjectExtendedLimitInformation, &policy,
                                             sizeof(policy)),
            "cannot establish child lifetime");

    // Attach supervision at creation. There is no interval in which the
    // parent can exit and leave an unassigned, suspended child behind.
    HANDLE jobs[]{group.value};
    Attributes attributes;
    require(UpdateProcThreadAttribute(attributes.value, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles.data(),
                                      handles.size_bytes(), nullptr, nullptr),
            "cannot restrict inherited handles");
    require(UpdateProcThreadAttribute(attributes.value, 0, PROC_THREAD_ATTRIBUTE_JOB_LIST, jobs, sizeof(jobs),
                                      nullptr, nullptr),
            "cannot assign the child lifetime");

    STARTUPINFOEXW info{};
    info.StartupInfo.cb = sizeof(info);
    info.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    info.StartupInfo.hStdInput = handles[0];
    info.StartupInfo.hStdOutput = handles[1];
    info.StartupInfo.hStdError = handles[2];
    info.lpAttributeList = attributes.value;
    PROCESS_INFORMATION process{};
    require(CreateProcessW(executable.c_str(), cmd.data(), nullptr, nullptr, TRUE,
                           EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT |
                               (affinity ? CREATE_SUSPENDED : 0),
                           environment, directory.c_str(), &info.StartupInfo, &process),
            "child launch failed");
    NativeHandle thread(process.hThread);
    NativeHandle child(process.hProcess);
    if (affinity) {
        // Establish placement before any user code runs. Closing the job
        // also reaps a suspended child if setup fails.
        require(SetProcessAffinityMask(child.value, affinity) != FALSE, "child affinity unavailable");
        require(ResumeThread(thread.value) != DWORD(-1), "failed to start child");
    }
    return {std::move(child), std::move(group)};
}
} // namespace hap::rt::lib
