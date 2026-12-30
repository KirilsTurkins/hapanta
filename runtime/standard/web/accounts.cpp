#include "standard/web/identity.hpp"
#include "common/development.hpp"
#include "common/unicode.hpp"

#include <fstream>
#include <set>

namespace hap::rt::lib::auth {
namespace {
// The launcher verifies this grant before application code can run.
// Recheck the entire file on lookup, including grants for other users.
// The only accepted shape is two arrays of fixed, nonempty string records.
void check(bool valid) {
    if (!valid)
        throw net::Error("identityUnavailable");
}

class Profile {
    std::string_view data;
    size_t i = 0;
    size_t items = 3; // Root object and its two arrays.
    std::set<std::string> users;
    std::set<std::pair<std::string, std::string>> subjects, grants;
    std::shared_ptr<Principal> selected = std::make_shared<Principal>();

    unsigned char peek() const {
        return i == data.size() ? 0 : data[i];
    }
    void whitespace() {
        while (peek() == ' ' || peek() == '\r' || peek() == '\t' || peek() == '\n')
            ++i;
    }
    bool take(unsigned char c) {
        whitespace();
        if (peek() != c)
            return false;
        ++i;
        return true;
    }
    unsigned char next() {
        check(i < data.size());
        return data[i++];
    }
    unsigned code_unit() {
        unsigned v = 0;
        for (unsigned j = 0; j < 4; ++j) {
            const auto ch = next();
            unsigned digit = ch >= '0' && ch <= '9'   ? ch - '0'
                             : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10
                             : ch >= 'A' && ch <= 'F' ? ch - 'A' + 10
                                                      : 16;
            check(digit <= 15);
            v = v * 16 + digit;
        }
        return v;
    }
    std::string quoted() {
        check(take('"'));
        std::string value;
        while (true) {
            auto c = next();
            check(c >= 32);
            if (c == '"')
                break;
            if (c >= 128) {
                size_t first = i - 1;
                --i;
                check(scalar_at(data, i) >= 0);
                value.append(data.substr(first, i - first));
                continue;
            }
            if (c != '\\') {
                value += c;
                continue;
            }
            c = next();
            switch (c) {
            case '"':
            case '\\':
            case '/':
                value += c;
                break;
            case 'n':
                value += '\n';
                break;
            case 't':
                value += '\t';
                break;
            case 'r':
                value += '\r';
                break;
            case 'b':
                value += '\b';
                break;
            case 'f':
                value += '\f';
                break;
            case 'u': {
                auto v = code_unit();
                if (v >= 0xd800 && v < 0xdc00) {
                    check(next() == '\\' && next() == 'u');
                    auto low = code_unit();
                    check(low >= 0xdc00 && low <= 0xdfff);
                    v = 0x10000 + ((v - 0xd800) << 10) + (low - 0xdc00);
                }
                check(valid_scalar(v));
                value += scalar_string(v);
                break;
            }
            default:
                throw net::Error("identityUnavailable");
            }
        }
        return value;
    }

    void rows(bool accounts, const std::string& wanted) {
        check(take('['));
        if (take(']'))
            return;
        do {
            // Fixed arities also bound the parser depth independently of input.
            items += accounts ? 4 : 3;
            check(items <= 100000 && take('{'));
            std::string sid, tenant, subject, right;
            do {
                auto key = quoted();
                auto slot = key == "sid"                   ? &sid
                            : accounts && key == "tenant"  ? &tenant
                            : accounts && key == "subject" ? &subject
                            : !accounts && key == "right"  ? &right
                                                           : nullptr;
                check(slot && slot->empty() && take(':'));
                *slot = quoted();
                check(!slot->empty());
            } while (take(','));
            check(take('}') && !sid.empty());
            if (accounts) {
                check(!tenant.empty() && !subject.empty() && users.emplace(sid).second &&
                      subjects.emplace(tenant, subject).second);
                if (sid == wanted) {
                    selected->sid = sid;
                    selected->tenant = std::move(tenant);
                    selected->subject = std::move(subject);
                    selected->signed_in = true;
                }
            } else {
                check(!right.empty() && grants.emplace(sid, right).second);
                if (sid == wanted)
                    selected->permissions.push_back(text(right));
            }
        } while (take(','));
        check(take(']'));
    }

  public:
    explicit Profile(std::string_view input) : data(input) {}
    std::shared_ptr<Principal> read(const std::string& wanted) {
        check(take('{'));
        bool accounts = false, rights = false;
        do {
            auto key = quoted();
            const bool account = key == "accounts";
            check((account || key == "rights") && take(':'));
            bool& seen = account ? accounts : rights;
            check(!seen);
            seen = true;
            rows(account, wanted);
        } while (take(','));
        check(accounts && rights && take('}'));
        whitespace();
        check(i == data.size());
        for (const auto& grant : grants)
            check(users.contains(grant.first));
        return selected->signed_in ? selected : nullptr;
    }
};
} // namespace

std::shared_ptr<Principal> account_user(const std::string& path, const std::string& sid) {
    std::ifstream input(development::file_path(path), std::ios::binary | std::ios::ate);
    auto n = static_cast<std::streamoff>(input.tellg());
    if (n <= 0 || n > (1 << 20))
        throw net::Error("identityUnavailable");
    std::string data(static_cast<size_t>(n), '\0');
    if (!input.seekg(0).read(data.data(), n))
        throw net::Error("identityUnavailable");
    return Profile(data).read(sid);
}
} // namespace hap::rt::lib::auth
