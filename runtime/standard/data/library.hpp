#pragma once

#include "array/array.hpp"
#include <algorithm>
#include <optional>
#include <string_view>

namespace hap::rt::lib {
// The descriptor table determines the ABI and whether to defer a call.
// It does not dispatch at run time. Each member has a distinct COFF symbol.
enum class Mode { verb1, verb2, request1, request2, constant, form };

inline void require(bool test, const std::string& reason) {
    if (!test)
        throw std::invalid_argument(reason);
}
inline void vector_data(const V& x, std::string_view what = "vector") {
    if (x.form || x.shape.size() != 1)
        throw std::invalid_argument("expected " + std::string(what));
}
inline void positional(const V& x) {
    vector_data(x);
    require(x.shape[0].name.empty(), "expected a positional vector");
}
inline V option(const V& x, const std::string& key, V fallback = {}) {
    return has(x, key) ? field(x, key) : fallback;
}
inline V outcome(std::string key) {
    return tag(std::move(key), unit());
}
inline V invalid() {
    return outcome("invalid");
}
inline V int_value(Integer x) {
    return stored(Kind::integer, Numbers{Exact(std::move(x))});
}
inline Integer whole(const V& x) {
    require(x.scalar() && x.kind == Kind::integer && !x.form, "expected an exact integer");
    return x.get<Numbers>().front().n;
}
inline V texts(Strings words, Kind kind = Kind::text) {
    auto shape = vector_shape(words.size());
    return stored(kind, std::move(words), std::move(shape));
}
inline V bytes(std::string_view s) {
    return byte_vector(s);
}
inline std::string_view octet_view(const V& x) {
    positional(x);
    return byte_view(x);
}
std::string_view octet_view(V&&) = delete;
inline std::string octets(const V& x) {
    return std::string(octet_view(x));
}
inline V list(const Cells& values, V empty = {}) {
    return assemble(values, vector_shape(values.size()), std::move(empty));
}
inline V unbox(const V& x) {
    return x.kind == Kind::box && x.scalar() ? open(x) : x;
}
inline Cells items(const V& x) {
    vector_data(x);
    Cells out;
    out.reserve(x.size());
    for (size_t i = 0; i < x.size(); ++i)
        out.push_back(unbox(cell(x, i)));
    return out;
}
inline Cells sequence(const V& x) {
    return x.scalar() ? Cells{unbox(x)} : items(x);
}
inline V boxed(const Cells& values) {
    Cells out;
    out.reserve(values.size());
    for (auto& v : values)
        out.push_back(box(v));
    return list(out, form(Kind::box));
}
template <class T> V resource(std::shared_ptr<T> item) {
    return stored(Kind::opaque, Resource(std::move(item)));
}
template <class T> std::shared_ptr<T> handle(const V& x) {
    auto ref = x.kind == Kind::opaque && x.scalar() && !x.form
                   ? std::dynamic_pointer_cast<T>(x.get<Resource>())
                   : nullptr;
    if (!ref)
        throw std::invalid_argument("incompatible resource or capability");
    return ref;
}
template <class T> V opaque(T value) {
    return resource(std::make_shared<T>(std::move(value)));
}
inline V apply(const V& fn, const V& right, Site site) {
    Scope scope;
    return invoke(fn, nullptr, &right, site);
}
inline V apply(const V& fn, const V& left, const V& right, Site site) {
    Scope scope;
    return invoke(fn, &left, &right, site);
}
inline V await_reply(const V& reply, Site site) {
    Scope scope;
    return reply.kind == Kind::request ? perform(reply, site) : reply;
}
inline V run(const V& fn, const V& right, Site site) {
    return await_reply(apply(fn, right, site), site);
}
inline V run(const V& fn, const V& left, const V& right, Site site) {
    return await_reply(apply(fn, left, right, site), site);
}
using Body = V (*)(const V&, const V&, Site);
using Preflight = void (*)(const V&, const V&, Site);
// Imported OS operations and C++ providers share the same deferred-effect
// and transaction boundary. Captures own their values across arena resets.
template <Preflight check = nullptr, class Work>
V deferred(P left, P right, std::string_view module, Work work) {
    require(!(left && left->form) && !right->form, "a form query cannot perform a request");
    auto task = std::make_shared<Callable>();
    if constexpr (check != nullptr) {
        task->prepare = [a = left ? *left : V{}, b = *right](Site site) { check(a, b, site); };
    }
    task->operation = [a = left ? *left : V{}, b = *right, module, work](P, P, Site site) {
        Scope frame;
        if (write_scope && module != "stream") {
            if (a.kind != Kind::opaque || !a.scalar())
                throw ExternalEffect{};
            check_effect(a.get<Resource>());
        }
        return at(site, [&] { return work(a, b, site); });
    };
    return stored(Kind::request, std::move(task));
}

template <Mode mode, Body body, Preflight check = nullptr>
P entry(P left, P right, Site location, [[maybe_unused]] std::string_view module) {
    return result(location, [&] {
        Scope scope;
        constexpr bool data = mode == Mode::constant || mode == Mode::form;
        constexpr bool pair = mode == Mode::verb2 || mode == Mode::request2;
        require((left != nullptr) == pair && (right == nullptr) == data, "incorrect standard call valence");
        if constexpr (mode == Mode::request1 || mode == Mode::request2) {
            return deferred<check>(left, right, module, body);
        } else {
            const V none;
            return body(left ? *left : none, right ? *right : none, location);
        }
    });
}
#define HAP_STD(m, n) HAP_RUNNER(m, n, nullptr)
#define HAP_RUNNER(m, n, check)                                                                              \
    static V m##_##n(const V&, const V&, Site);                                                              \
    HAP_ENTRY P hp_std_##m##_##n(P left, P right, P, Site where) {                                          \
        return entry<mode_##m##_##n, m##_##n, check>(left, right, where, #m);                                \
    }                                                                                                        \
    static V m##_##n([[maybe_unused]] const V& a, [[maybe_unused]] const V& b, [[maybe_unused]] Site site)

} // namespace hap::rt::lib
