#include "tokens.hpp"
#include "credentials.hpp"
#include "../codec/base64.hpp"
#include "../codec/json.hpp"
#include "../domain/failure.hpp"
#include <cstdint>
#include <format>

namespace desk {
namespace {
constexpr std::string_view header = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.";
constexpr std::uint64_t now = 1700000000;
} // namespace

std::string Tokens::issue(const User& user) const {
    auto claims =
        std::format(R"({{"aud":"giga","exp":{},"iat":{},"iss":"desk","role":"{}","sub":"{}","tenant":{}}})",
                    now + 3600, now, user.role, user.id, user.tenant);
    std::string input = std::string(header) + base64::encode(claims);
    return input + "." + base64::encode(mac(signing, input));
}

User Tokens::verify(std::string_view auth) const {
    if (!auth.starts_with("Bearer "))
        throw Failure::denied;
    auth.remove_prefix(7);
    auto dot = auth.rfind('.');
    if (!auth.starts_with(header) || dot <= header.size())
        throw Failure::denied;
    if (!fixedEqual(base64::encode(mac(signing, auth.substr(0, dot))), auth.substr(dot + 1)))
        throw Failure::denied;
    std::string claims = base64::decode(auth.substr(header.size(), dot - header.size()));
    Cursor c(claims, Failure::denied);
    c.take(R"({"aud":"giga","exp":)");
    auto exp = c.number(10, 10);
    c.take(R"(,"iat":)");
    auto iat = c.number(10, 10);
    if (iat > now || now >= exp || exp != iat + 3600)
        throw Failure::denied;
    c.take(R"(,"iss":"desk","role":)");
    auto role = c.quoted();
    if (role != "member" && role != "agent")
        throw Failure::denied;
    c.take(R"(,"sub":)");
    int id = Cursor::identifier(c.quoted(), Failure::denied);
    c.take(R"(,"tenant":)");
    int tenant = c.id();
    c.take("}");
    c.end();
    return {id, tenant, std::string(role)};
}
} // namespace desk
