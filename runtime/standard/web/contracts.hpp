#pragma once
#include "standard/web/identity.hpp"

namespace hap::rt::lib::http {
inline bool capture(std::string_view segment) {
    return segment.front() == '{';
}
inline std::string parameter(std::string_view segment) {
    return std::string(segment.substr(1, segment.size() - 2));
}

// A literal and a capture may share a prefix. Reject paths which could both
// reach a terminal for the same method. Each node is visited at most once.
struct Routes {
    using Matches = std::map<std::string, size_t>;
    struct Node {
        std::map<std::string, Node, std::less<>> next;
        Matches methods;
    };
    Node root;
    size_t count = 0;
    Matches find(const Strings& path, bool pattern = false) const;
    void insert(const Strings& path, const std::string& method, size_t id);
};
// The source planner supplies checked fields and signatures. Keep the
// live route index, credential filter and authority in the listener.
struct Operation {
    std::string method, pattern, name;
    Strings path;
    V params, query, headers, body, cases;
    auth::Policy policy;
    Operation(const V& verified, const V& declaration);
    V bind_path(const V& driver, const Strings& pieces, Site site) const;
    bool full() const { return cases.kind != Kind::unit; }
};
void validate_media(const std::string& media);
enum class Source { parameters, headers, submission };
V bind_fields(const V& driver, const V& schema, Pairs pairs, Site site, Source source = Source::parameters);
Response response(const V& reply);
void configuration(bool valid, const char* why);
} // namespace hap::rt::lib::http
