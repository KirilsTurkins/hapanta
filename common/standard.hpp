#pragma once

#include <map>
#include <span>
#include <cstddef>
#include <string>
#include <string_view>

namespace hap::standard {
enum class Signature { constant, form, verb1, verb2, request1, request2 };
struct Member {
    std::string_view target;
    Signature signature;
    std::string_view stage, owner, access, stem;
    bool data() const {
        return signature == Signature::constant || signature == Signature::form;
    }
    bool dyad() const {
        return signature == Signature::verb2 || signature == Signature::request2;
    }
    bool request() const {
        return signature == Signature::request1 || signature == Signature::request2;
    }
};

using Catalog = std::map<std::string_view, Member>;
const Catalog& catalog();
const Member* provider(std::string_view name);

// Public lookup uses the exact spelling from the source program. A
// file stem identifies a module within the installed implementation and
// is never an alternative import spelling.
struct Module {
    std::string_view name, stem, owner;
    size_t members = 0;
};
using Modules = std::map<std::string_view, Module>;
const Modules& modules();
// Immediate public paths, including namespaces which have no source module.
std::span<const std::string_view> children(std::string_view name);
std::string path_hint(std::string_view name);
const Module* module(std::string_view name);
const Module* source_module(std::string_view stem);
// Resolve the private native.<file>.<name> spelling inside library bodies.
std::string adapter_name(std::string_view native);

inline const Member* lookup(std::string_view name) {
    if (!name.starts_with("std."))
        return nullptr;
    auto it = catalog().find(name);
    return it == catalog().end() ? nullptr : &it->second;
}
} // namespace hap::standard
