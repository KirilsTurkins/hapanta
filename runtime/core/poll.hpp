#pragma once

namespace hap::rt {
// Native loops that cross a request boundary poll their surrounding
// task without depending on the standard scheduler or the host ABI.
inline thread_local void (*poll_tasks)() = nullptr;
} // namespace hap::rt
