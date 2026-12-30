#include "hir/module.hpp"

#include <stdexcept>

namespace hap::hir {
void Access::declare(SiteId at, SlotId target, const std::string& name) {
    if (!at.value || !target.value || name.empty())
        throw std::logic_error("missing application declaration identity");
    auto& first = primary.at(at.value);
    if (!first.value)
        first = target;
    else if (first != target)
        additional[at.value].push_back(target);
    if (keys.size() <= target.value)
        keys.resize(size_t(target.value) + 1);
    auto& local = keys[target.value].local;
    if (!local.empty() && local != name)
        throw std::logic_error("inconsistent overload group identity");
    local = name;
}

SlotId Access::declaration(SiteId at, std::string_view name) const {
    const auto first = primary.at(at.value);
    if (first.value && keys.at(first.value).local == name)
        return first;
    if (auto it = additional.find(at.value); it != additional.end())
        for (auto id : it->second)
            if (keys.at(id.value).local == name)
                return id;
    throw std::logic_error("missing checked declaration at site " + std::to_string(at.value));
}

void Access::record(SiteId at, SlotId target, const std::string& key) {
    if (!at.value || !target.value)
        throw std::logic_error("missing application binding identity");
    if (keys.size() <= target.value)
        keys.resize(size_t(target.value) + 1);
    const bool external = key.find('.') != key.npos;
    auto& names = keys[target.value];
    auto& name = external ? names.qualified : names.local;
    if (!name.empty() && name != key)
        throw std::logic_error("ambiguous binding key");
    name = key;
    auto& read = reads.at(at.value);
    if (read.target.value && read.target != target)
        throw std::logic_error("ambiguous application read");
    read = {target, external};
}
const Access::Read* Access::lookup(SiteId at) const {
    if (!at.value)
        return nullptr;
    const auto& read = reads.at(at.value);
    if (!read.target.value)
        return nullptr;
    return &read;
}
const std::string& Access::key(const Read& read) const {
    const auto& names = keys.at(read.target.value);
    return read.imported ? names.qualified : names.local;
}

} // namespace hap::hir
