#pragma once
#include "standard/data/scope.hpp"
#include <variant>

namespace hap::rt::lib {
using Pull = std::function<V(Site)>;
// Byte providers can return a chunk or a successful byte count
// directly. Other values, including all terminal events, stay owned.
using SourceEvent = std::variant<V, std::string>;
using WriteReply = std::variant<V, size_t>;
using NextItem = std::function<SourceEvent(Site)>;
using Writer = std::function<WriteReply(std::string_view, Site)>;
V source(const Borrow& scope, NextItem next);
V sink(const Borrow& scope, Writer write, Pull flush);
V pull(const V& input, Site site);
V write_to(const V& output, std::string_view data, Site site);
V read_error(size_t pos, std::string why);
V write_error(size_t accepted, std::string why);
} // namespace hap::rt::lib
