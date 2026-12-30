#pragma once

#include "common/device/windows.hpp"

namespace hap::device::nvidia {
class Driver : public DriverLibrary {
  public:
    Driver() : DriverLibrary(L"nvcuda.dll") {}
    int select() const noexcept {
        const auto init = entry<unsigned>("cuInit");
        const auto count = entry<int*>("cuDeviceGetCount");
        const auto get = entry<int*, int>("cuDeviceGet");
        const auto attribute = entry<int*, int, int>("cuDeviceGetAttribute");
        // The adapter verifies loaded kernel metadata before the first launch.
        if (!entry<int*, int, void*>("cuFuncGetAttribute") ||
            !entry<void*, size_t, size_t*, size_t*>("cuFuncGetParamInfo"))
            return -1;
        int n{};
        if (!init || !count || !get || !attribute || init(0) || count(&n) || n < 1 || n > 256)
            return -1;
        for (int i = 0; i < n; ++i) {
            int id{}, major{}, minor{}, threads{};
            if (!get(&id, i) && !attribute(&major, 75, id) && !attribute(&minor, 76, id) &&
                !attribute(&threads, 1, id) && major == 7 && minor == 5 && threads >= int(block))
                return id;
        }
        return -1;
    }
};

inline const Driver& driver() {
    static const Driver object;
    return object;
}
} // namespace hap::device::nvidia
