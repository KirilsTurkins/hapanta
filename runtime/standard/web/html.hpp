#pragma once
#include "standard/desktop/views.hpp"

namespace hap::rt::lib::html {
struct Action {
    std::string target, token;
    Fields form;
};
struct Layout {
    std::map<std::string, Action> actions;
    Fields drafts;
    std::map<std::string, std::string> issues;
    V document(const V& view, const std::string& title, const std::string& lang, Site site);
};
V coordinates(const ui::Plot& plot);
} // namespace hap::rt::lib::html
