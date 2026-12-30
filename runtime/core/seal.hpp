#pragma once

#include "core/value.hpp"

namespace hap::rt {
// Internal traversal of immutable payloads for publication checks.
P sealed_data(const V& v);
// The returned representation is borrowed from the authenticated
// key or value. Both owners must outlive the caller's read.
const V& open_sealed(const V& key, const V& data);
V opaque_element(const V& v);
V nominal_form(const char* name);
const V& revision_form();
std::string opaque_name(const V& v);
} // namespace hap::rt
