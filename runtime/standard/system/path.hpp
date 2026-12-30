#pragma once
#include "core/value.hpp"

namespace hap::rt::lib {
V selected_file(const std::wstring& absolute, bool save);
bool valid_segment(std::string_view);
enum class EntryType : uint8_t { other, directory, link, unknown };
V directory_entries(Strings names, Bytes types);
Strings path_parts(const V&);
} // namespace hap::rt::lib
