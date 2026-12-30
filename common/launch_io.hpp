#pragma once

#include <string_view>

namespace hap::launch_io {
// These are the adapter identifiers carried by the IO request in IR and
// at runtime. Changing the public namespace cannot change their meaning.
inline constexpr std::string_view print = "std_console_Print";
inline constexpr std::string_view read_line = "std_console_ReadLine";
inline constexpr std::string_view arguments = "std_process_Arguments";
inline constexpr bool accepts(std::string_view target) {
    return target == print || target == read_line || target == arguments;
}
} // namespace hap::launch_io
