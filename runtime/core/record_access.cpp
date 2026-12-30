#include "core/record_access.hpp"
#include "common/names.hpp"

namespace hap::rt {
namespace {
const std::string& field_name(const V& x) {
    const auto& name = string(x);
    if (!names::field(name))
        throw std::invalid_argument("invalid field name");
    return name;
}
void check_path(std::string_view path) {
    if (path.empty() || path.front() == '.' || path.back() == '.' || path.find("..") != path.npos ||
        path.find('\0') != path.npos)
        throw std::invalid_argument("invalid field path");
}
// Follow immutable members in place. A pointer distinguishes an absent
// field from a present unit, an untyped empty array or a wildcard form.
P find(P x, std::string_view path) {
    for (;;) {
        if (!x->scalar() || x->kind != Kind::record)
            return nullptr;
        const auto dot = path.find('.');
        const auto& fields = x->get<Fields>();
        const auto pos = fields.find(path.substr(0, dot));
        if (pos == fields.end())
            return nullptr;
        x = &pos->second;
        if (dot == path.npos)
            return x;
        path.remove_prefix(dot + 1);
    }
}
P probe(P selector, P x) {
    if (selector->kind != Kind::text)
        return find(x, field_path(*selector));
    const auto& path = string(*selector);
    check_path(path);
    return find(x, path);
}
void scalar_record(const V& x) {
    if (!x.scalar() || (x.kind != Kind::record && x.kind != Kind::unit))
        throw std::invalid_argument("expected one record");
}
} // namespace

std::string field_path(const V& x) {
    if (x.kind == Kind::text) {
        const auto& path = string(x);
        check_path(path);
        return path;
    }
    if (x.kind != Kind::view || !x.scalar() || x.form)
        throw std::invalid_argument("expected a direct field view");
    std::string path;
    for (const auto& step : x.get<Cells>()) {
        if (has(step, "index"))
            throw std::invalid_argument("indexed selections cannot bind a field");
        if (!path.empty())
            path += '.';
        path += string(field(step, "name"));
    }
    if (path.empty())
        throw std::invalid_argument("expected a nonempty field path");
    return path;
}
V selected_field(const V& data, std::string_view path) {
    const auto found = find(&data, path);
    return found ? *found : V{};
}
V overlay(const V& left, const V& right) {
    scalar_record(left);
    scalar_record(right);
    if (right.kind == Kind::unit)
        return left;
    if (left.kind == Kind::unit)
        return right;
    auto fields = right.get<Fields>();
    const auto& first = left.get<Fields>();
    fields.insert(first.begin(), first.end());
    return complete_record(record(std::move(fields)));
}
V select_fields(const V& data, const V& names, bool keep) {
    scalar_record(data);
    if (names.form || names.shape.size() > 1 ||
        (names.kind != Kind::text && !(names.kind == Kind::any && !names.size())))
        throw std::invalid_argument("expected a text field name or vector of names");
    if (data.kind == Kind::unit)
        return data;
    const auto& original = data.get<Fields>();
    Fields fields;
    if (!keep)
        fields = original;
    if (names.size())
        for (const auto& key : names.get<Strings>()) {
            if (keep) {
                if (const auto it = original.find(key); it != original.end())
                    fields.insert(*it);
            } else
                fields.erase(key);
        }
    return complete_record(record(std::move(fields)));
}

HAP_ENTRY P hp_named_field(P fields, P data, P key, Site site) {
    return result(site, [&] {
        const auto& name = field_name(*key);
        auto items = fields ? fields->get<Fields>() : Fields{};
        if (!items.emplace(name, *data).second)
            throw std::invalid_argument("duplicate field " + name);
        return record(std::move(items));
    });
}
HAP_ENTRY P hp_dynamic_focus(P path, P key, P, Site site) {
    return result(site, [&] {
        field_name(*key);
        auto next = path->get<Cells>();
        next.push_back(tag("name", *key));
        return stored(Kind::view, std::move(next));
    });
}
HAP_ENTRY P hp_dynamic_field(P data, P key, P, Site site) {
    return result(site, [&] { return field(*data, field_name(*key)); });
}
HAP_ENTRY P hp_field_names(P, P data, P, Site site) {
    return result(site, [&] {
        Strings keys;
        if (data->kind == Kind::view && data->scalar() && !data->form) {
            for (const auto& step : data->get<Cells>()) {
                if (has(step, "index")) {
                    keys.clear();
                    break;
                }
                keys.push_back(string(field(step, "name")));
            }
        } else if (data->kind != Kind::unit) {
            if (data->kind != Kind::record)
                throw std::invalid_argument("expected one record");
            auto row = data->scalar() ? *data : element_form(*data);
            const auto& fields = row.get<Fields>();
            keys.reserve(fields.size());
            for (const auto& item : fields)
                keys.push_back(item.first);
        }
        auto shape = vector_shape(keys.size());
        return stored(Kind::text, std::move(keys), std::move(shape));
    });
}
HAP_ENTRY P hp_probe(P selector, P data, P, Site site) {
    return result(site, [&] {
        const auto found = probe(selector, data);
        return record({{"exists", flag(found != nullptr)}, {"value", found ? *found : unit()}});
    });
}
HAP_ENTRY P hp_probe_exists(P selector, P data, P, Site site) {
    return result(site, [&] { return flag(probe(selector, data) != nullptr); });
}
HAP_ENTRY P hp_probe_value(P selector, P data, P, Site site) {
    return result(site, [&] {
        const auto found = probe(selector, data);
        return found ? *found : unit();
    });
}
} // namespace hap::rt
