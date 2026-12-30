#include "standard/web/contracts.hpp"

namespace hap::rt::lib::http {
Routes::Matches Routes::find(const Strings& path, bool pattern) const {
    Matches result;
    auto visit = [&](auto& recurse, const Node& node, size_t level) -> void {
        if (level == path.size()) {
            result.insert(node.methods.begin(), node.methods.end());
            return;
        }
        const auto& segment = path[level];
        if (pattern && capture(segment)) {
            for (auto& pair : node.next)
                recurse(recurse, pair.second, level + 1);
            return;
        }
        if (auto literal = node.next.find(segment); literal != node.next.end())
            recurse(recurse, literal->second, level + 1);
        if (auto any = node.next.find(""); any != node.next.end())
            recurse(recurse, any->second, level + 1);
    };
    visit(visit, root, 0);
    return result;
}
void Routes::insert(const Strings& path, const std::string& method, size_t id) {
    configuration(count < 4096, "more than 4096 routes");
    configuration(!find(path, true).contains(method), "overlapping routes");
    auto* node = &root;
    for (auto& part : path)
        node = &node->next[capture(part) ? "" : part];
    node->methods.emplace(method, id);
    ++count;
}
} // namespace hap::rt::lib::http
