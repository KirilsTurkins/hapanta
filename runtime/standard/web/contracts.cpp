#include "standard/web/contracts.hpp"
#include "standard/data/sequence.hpp"
#include "standard/data/unicode.hpp"

namespace hap::rt::lib::http {
void configuration(bool valid, const char* why) {
    if (!valid)
        throw std::invalid_argument(why);
}
void validate_media(const std::string& media) {
    auto slash = media.find('/');
    configuration(media.size() <= 255 && slash != media.npos && token(media.substr(0, slash)) &&
                      token(media.substr(slash + 1)) && media.find('*') == media.npos &&
                      media == lower_ascii(media),
                  "expected an explicit lowercase media type");
}
namespace {
std::set<std::string> captures(const V& plan) {
    auto names = string_vector(field(field(plan, "template"), "names"));
    return {names.begin(), names.end()};
}
} // namespace
Operation::Operation(const V& plan, const V& data)
    : method(string(field(data, "method"))), pattern(string(field(data, "path"))),
      name(string(field(data, "name"))),
      path(string_vector(field(field(plan, "template"), "parts"))),
      params(field(data, "params")), query(field(data, "query")),
      headers(field(data, "headers")), body(field(data, "body")),
      cases(field(plan, "cases")), policy(field(data, "access"), captures(plan)) {}

V bind_fields(const V& driver, const V& schema, Pairs pairs, Site site, Source source) {
    bool headers = source == Source::headers;
    if (schema.kind == Kind::unit) {
        expect(headers || pairs.empty());
        return unit();
    }
    // Never pass credentials or other undeclared transport fields into
    // the binder. Its input consists only of ordered, decoded text pairs.
    if (headers)
        std::erase_if(pairs, [&](auto& p) { return !has(schema, p.first); });
    auto args = record({{"target", schema}, {"pairs", Headers{std::move(pairs)}.as_value()},
                        {"submission", flag(source == Source::submission)}});
    auto fields = apply(field(driver, "bind"), args, site);
    expect(has(fields, "valid"));
    return field(fields, "valid");
}
V Operation::bind_path(const V& driver, const Strings& pieces, Site site) const {
    Pairs pairs;
    expect(path.size() == pieces.size());
    for (size_t i = 0; i < path.size(); ++i)
        if (capture(path[i]))
            pairs.emplace_back(parameter(path[i]), pieces[i]);
    return bind_fields(driver, params, std::move(pairs), site);
}
} // namespace hap::rt::lib::http
