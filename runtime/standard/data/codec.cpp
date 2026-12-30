#include "standard/data/codec.hpp"
#include "core/fixed.hpp"
#include "standard/data/library.hpp"
#include "standard/data/unicode.hpp"
#include <bit>
#include <cmath>
#ifdef _WIN32
#include "standard/desktop/windows.hpp"
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")
#else
#include <hapanta/detail/sha2.hpp>
#endif

namespace hap::rt::lib {
namespace {
constexpr size_t max_bytes = 16u << 20;
constexpr size_t max_cells = 1u << 20;
constexpr char hexes[] = "0123456789abcdef";
std::string hex_text(std::string_view raw) {
    std::string out;
    out.reserve(2 * raw.size());
    for (unsigned char c : raw) {
        out.push_back(hexes[c >> 4]);
        out.push_back(hexes[c & 15]);
    }
    return out;
}
void passive(Kind k) {
    require(k <= Kind::alternative, "only passive data can be stored");
}
template <class T> auto bits(T value) {
    using U = std::conditional_t<sizeof(T) == 4, uint32_t, uint64_t>;
    return std::isnan(value) ? std::numeric_limits<U>::max() : std::bit_cast<U>(value);
}
struct Encoder {
    std::string out = "H1";
    size_t cells = 0;
    void byte(unsigned x) {
        out += static_cast<char>(x);
    }
    void number(uint64_t n) {
        while (n >= 128) {
            byte(128u | static_cast<unsigned>(n & 127));
            n >>= 7;
        }
        byte(static_cast<unsigned>(n));
    }
    void str(std::string_view s) {
        require(s.size() <= max_bytes && out.size() <= max_bytes - s.size(), "storage value too large");
        number(s.size());
        out += s;
    }
    void write(const V& x, size_t depth = 0) {
        require(depth < 96 && ++cells <= max_cells && out.size() <= max_bytes, "storage value too complex");
        passive(x.kind);
        byte(static_cast<unsigned>(x.kind) | (x.form ? 128u : 0u));
        number(x.shape.size());
        for (auto& dim : x.shape) {
            str(dim.name);
            number(dim.length);
            str(dim.variable);
        }
        if (!x.scalar() && !x.form) {
            write(element_form(x), depth + 1);
            require(x.size() <= max_cells - cells, "too many array cells");
            for (size_t i = 0; i < x.size(); ++i)
                write(cell(x, i), depth + 1);
        } else if (x.kind == Kind::record) {
            auto& fields = x.get<Fields>();
            number(fields.size());
            for (auto& [k, v] : fields) {
                str(k);
                write(v, depth + 1);
            }
        } else if (x.kind == Kind::box || x.kind == Kind::alternative) {
            auto& parts = x.get<Cells>();
            number(parts.size());
            for (auto& v : parts)
                write(v, depth + 1);
        } else if (!x.form) {
            if (x.kind == Kind::text)
                str(x.get<Strings>()[0]);
            else if (x.kind == Kind::character)
                str(scalar_string(x.get<Characters>()[0]));
            else if (x.kind == Kind::i32)
                number(std::bit_cast<uint32_t>(x.get<Ints>()[0]));
            else if (x.kind == Kind::f32)
                number(bits(x.get<Singles>()[0]));
            else if (x.kind == Kind::f64)
                number(bits(x.get<Doubles>()[0]));
            else if (x.kind == Kind::flag)
                byte(truth(x));
            else if (fixed(x.kind))
                str(fixed_integer(x).str());
            else if (exact(x.kind)) {
                auto& q = x.get<Numbers>()[0];
                str(q.n.str());
                if (x.kind == Kind::rational)
                    str(q.d.str());
            } else
                require(x.kind == Kind::unit, "unsupported storage scalar");
        }
    }
};
struct Decoder {
    std::string data;
    size_t pos = 0, cells = 0;
    explicit Decoder(std::string_view s) {
        require(s.size() <= 2 * max_bytes && s.size() % 2 == 0, "invalid stored value size");
        data.reserve(s.size() / 2);
        for (size_t i = 0; i < s.size(); i += 2) {
            auto hi = hex_digit(s[i]), lo = hex_digit(s[i + 1]);
            require(hi >= 0 && lo >= 0, "invalid stored encoding");
            data += static_cast<char>(hi * 16 + lo);
        }
        require(data.starts_with("H1"), "unsupported storage version");
        pos = 2;
    }
    unsigned byte() {
        require(pos < data.size(), "truncated stored value");
        return static_cast<unsigned char>(data[pos++]);
    }
    uint64_t number() {
        uint64_t x = 0;
        for (unsigned shift = 0; shift < 64; shift += 7) {
            unsigned c = byte();
            require(shift < 63 || c <= 1, "invalid stored integer");
            x |= uint64_t(c & 127) << shift;
            if (!(c & 128))
                return x;
        }
        throw std::invalid_argument("invalid stored integer");
    }
    std::string str() {
        auto n = number();
        require(n <= data.size() - pos, "invalid stored text length");
        auto s = data.substr(pos, n);
        pos += n;
        require(invalid_utf8(s) == s.npos, "invalid stored text");
        return s;
    }
    V read(size_t depth = 0) {
        require(depth < 96 && ++cells <= max_cells, "storage value too complex");
        auto header = byte();
        auto kind = static_cast<Kind>(header & 127);
        bool typed = (header & 128) != 0;
        passive(kind);
        auto rank = number();
        require(rank <= 128, "invalid stored rank");
        Shape axes;
        for (size_t i = 0; i < rank; ++i)
            axes.push_back({str(), number(), str()});
        validate(axes);
        if (!axes.empty() && !typed) {
            auto proto = read(depth + 1);
            auto count = volume(axes);
            require(count <= max_cells - cells && proto.form && proto.scalar() && proto.kind == kind,
                    "invalid array data");
            auto x = allocate(proto, axes);
            for (size_t i = 0; i < count; ++i) {
                auto item = read(depth + 1);
                require(item.scalar() && !item.form, "invalid array element");
                assign(x, i, item);
            }
            return x;
        }
        V out = form(kind);
        if (kind == Kind::record) {
            auto n = number();
            require(n > 0 && n <= 4096, "invalid record size");
            Fields fields;
            while (n--) {
                auto key = str();
                require(fields.emplace(key, read(depth + 1)).second, "duplicate stored field");
            }
            out = record(std::move(fields));
        } else if (kind == Kind::box || kind == Kind::alternative) {
            auto n = number();
            require(kind == Kind::box ? n == 1 : (typed && n <= 4096), "invalid boxed or alternative value");
            Cells parts;
            while (n--)
                parts.push_back(read(depth + 1));
            out = stored(kind, std::move(parts));
        } else if (!typed) {
            if (kind == Kind::unit)
                return unit();
            if (kind == Kind::flag) {
                auto x = byte();
                require(x < 2, "invalid flag");
                return flag(x != 0);
            }
            if (kind == Kind::text || kind == Kind::character) {
                auto s = str();
                if (kind == Kind::character)
                    return stored(kind, Characters{one_scalar(s)});
                return text(std::move(s));
            }
            if (kind == Kind::f64)
                return stored(kind, Doubles{std::bit_cast<double>(number())});
            if (kind == Kind::f32 || kind == Kind::i32) {
                auto n = number();
                require(n <= UINT32_MAX, "invalid 32-bit value");
                if (kind == Kind::i32)
                    return stored(kind, Ints{std::bit_cast<int32_t>(static_cast<uint32_t>(n))});
                return stored(kind, Singles{std::bit_cast<float>(static_cast<uint32_t>(n))});
            }
            require(fixed(kind) || exact(kind), "invalid stored scalar");
            auto n = Integer::parse(str());
            if (fixed(kind)) {
                const auto width = 8u
                                   << ((static_cast<unsigned>(kind) - static_cast<unsigned>(Kind::i8)) % 4u);
                auto sign = kind < Kind::u8;
                auto limit = power(2, width - unsigned(sign)).n;
                require(n >= (sign ? -limit : Integer{}) && n < limit, "fixed integer outside range");
                return fixed_scalar(kind, n);
            }
            return stored(kind, Numbers{kind == Kind::rational ? Exact(n, Integer::parse(str())) : Exact(n)});
        }
        out.form = typed;
        out.shape = std::move(axes);
        return out;
    }
};
std::string ordinal(uint64_t n) {
    std::string s(16, '0');
    for (size_t i = 16; i-- > 0;) {
        s[i] = hexes[n & 15];
        n >>= 4;
    }
    return s;
}
} // namespace
std::string pack(const V& x) {
    Encoder e;
    e.write(x);
    require(e.out.size() <= max_bytes, "encoded value too large");
    return hex_text(e.out);
}
V unpack(std::string_view s) {
    Decoder d(s);
    auto value = d.read();
    require(d.pos == d.data.size(), "trailing stored data");
    return value;
}
std::string ordered_key(const V& x) {
    require(x.scalar() && !x.form, "expected a scalar index field");
    if (x.kind == Kind::text)
        return hex_text(x.get<Strings>()[0]);
    if (x.kind == Kind::character)
        return hex_text(scalar_string(x.get<Characters>()[0]));
    if (x.kind == Kind::flag)
        return truth(x) ? "1" : "0";
    if (x.kind == Kind::integer || fixed(x.kind)) {
        auto n = fixed(x.kind) ? fixed_integer(x) : x.get<Numbers>()[0].n;
        auto digits = n.abs().str();
        if (!n.neg())
            return "1" + ordinal(digits.size()) + digits;
        for (auto& c : digits)
            c = static_cast<char>('9' - (c - '0'));
        return "0" + ordinal(~digits.size()) + digits;
    }
    if (floating(x.kind)) {
        auto f = x.kind == Kind::f32 ? x.get<Singles>()[0] : x.get<Doubles>()[0];
        require(std::isfinite(f), "nonfinite ordered index");
        auto n = bits(f);
        constexpr auto sign = uint64_t{1} << 63;
        return ordinal(n & sign ? ~n : n ^ sign);
    }
    return pack(x);
}
#ifdef _WIN32
std::string digest(std::string_view s) {
    require(s.size() <= ULONG_MAX, "manifest too large");
    unsigned char data[32];
    auto status = BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0,
                             reinterpret_cast<PUCHAR>(const_cast<char*>(s.data())),
                             static_cast<ULONG>(s.size()), data, sizeof(data));
    require(status >= 0, "system digest unavailable");
    return hex_text({reinterpret_cast<char*>(data), sizeof(data)});
}
#else
std::string digest(std::string_view s) {
    digest_impl::Digest<digest_impl::Sha2<256>> h;
    h.update({reinterpret_cast<const uint8_t*>(s.data()), s.size()});
    auto data = h.finish();
    return hex_text({reinterpret_cast<const char*>(data.data()), data.size()});
}
#endif
} // namespace hap::rt::lib
