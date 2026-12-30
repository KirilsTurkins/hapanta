#include "common/text_map.hpp"
#include "core/algorithm.hpp"
#include "core/fixed.hpp"
#include "core/slice.hpp"
#include "core/text_output.hpp"

#include <charconv>
#include <cstring>

namespace hap::rt {
namespace {
bool vector(P data) {
    return !data->form && data->shape.size() == 1 && data->size() && !named(data->shape);
}
bool delimiter(P x) {
    return !x->form && x->scalar() && x->kind == Kind::text;
}

V replay(P mapper, P data, P join, Site sites, P sep) {
    Scope scope;
    auto input = materialize(*data);
    auto mapped = each(*mapper, nullptr, &input, sites);
    const auto site = sites + std::strlen(sites) + 1;
    return at(site, [&] { return invoke(*join, sep, &mapped, site); });
}

V translate(TextMap map, std::span<const uint8_t> in, std::string_view sep) {
    constexpr auto pad = TextMap::width;
    const auto available = std::string{}.max_size() - pad;
    if (in.size() > available / pad || sep.size() > available / in.size() - pad)
        return {};
    return generate_text((pad + sep.size()) * in.size() + pad, [&](uint8_t* dst) {
        size_t used = 0;
        unsigned bad = 0;
        for (size_t i = 0; i < in.size(); ++i) {
            if (i && !sep.empty()) {
                std::memcpy(dst + used, sep.data(), sep.size());
                used += sep.size();
            }
            const auto code = in[i];
            const unsigned length = map.size(code);
            bad |= length;
            std::memcpy(dst + used, map.value(code), pad);
            // The replay marker must never be treated as an output
            // length, even transiently. A bad batch is unobservable.
            used += length == TextMap::replay ? 0 : length;
        }
        return bad == TextMap::replay ? std::string::npos : used;
    });
}

V displayed(P data, std::string_view sep) {
    std::string out;
    auto append = [&](auto value) {
        char buffer[24];
        auto end = std::to_chars(buffer, buffer + sizeof(buffer), value).ptr;
        out.append(buffer, end);
    };
    if (data->kind == Kind::integer) {
        size_t i = 0;
        for (auto& x : elements<Exact>(*data)) {
            if (i++)
                out += sep;
            int64_t n;
            if (x.n.fits_signed(n))
                append(n);
            else
                out += x.str();
        }
    } else if (fixed(data->kind)) {
        with_fixed(data->kind, [&]<class T> {
            size_t i = 0;
            for (auto x : elements<T>(*data)) {
                if (i++)
                    out += sep;
                append(x);
            }
        });
    } else
        return {};
    return text(std::move(out));
}
} // namespace

HAP_ENTRY P hp_text_join(P fn, P sep, P data, Site site) {
    return result(site, [&] {
        if (delimiter(sep) && vector(data) && data->kind == Kind::text) {
            const auto& parts = data->get<Strings>();
            const auto& between = string(*sep);
            std::string out;
            size_t bytes = 0;
            for (size_t i = 0; i < parts.size(); ++i) {
                if (i) {
                    if (between.size() > out.max_size() - bytes)
                        return invoke(*fn, sep, data, site);
                    bytes += between.size();
                }
                if (parts[i].size() > out.max_size() - bytes)
                    return invoke(*fn, sep, data, site);
                bytes += parts[i].size();
            }
            out.reserve(bytes);
            for (size_t i = 0; i < parts.size(); ++i) {
                if (i)
                    out += between;
                out += parts[i];
            }
            return text(std::move(out));
        }
        return invoke(*fn, sep, data, site);
    });
}

HAP_ENTRY P hp_each_text(P, P data, P fn, Site site, const char* table) {
    return result(site, [&] {
        if (vector(data) && data->kind == Kind::u8) {
            TextMap map{table};
            Strings words;
            words.reserve(data->size());
            for (auto x : elements<uint8_t>(*data)) {
                auto n = map.size(x);
                if (n == TextMap::replay)
                    return each(*fn, nullptr, data, site);
                words.emplace_back(map.value(x), n);
            }
            return stored(Kind::text, std::move(words), data->shape);
        }
        return each(*fn, nullptr, data, site);
    });
}

HAP_ENTRY P hp_join_byte_text(P fn, P data, P join, Site sites, P sep, const char* table) {
    return result(sites, [&] {
        if (delimiter(sep) && vector(data) && data->kind == Kind::u8) {
            auto out = translate({table}, elements<uint8_t>(*data), string(*sep));
            if (out.payload)
                return out;
        }
        return replay(fn, data, join, sites, sep);
    });
}

HAP_ENTRY P hp_join_shown(P fn, P data, P join, Site sites, P sep) {
    return result(sites, [&] {
        if (delimiter(sep) && vector(data)) {
            auto out = displayed(data, string(*sep));
            if (out.payload)
                return out;
        }
        return replay(fn, data, join, sites, sep);
    });
}
} // namespace hap::rt
