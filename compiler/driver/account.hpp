#pragma once
#include <memory>
#include <string>
#include <vector>

namespace hap::driver {
struct AccountCommand {
    AccountCommand(int argc, wchar_t** argv);
    std::vector<wchar_t*> pointers;

  private:
    struct Release {
        void operator()(void*) const;
    };
    std::unique_ptr<void, Release> lock;
    std::vector<std::wstring> args;
};
} // namespace hap::driver
