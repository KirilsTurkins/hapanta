#include "compression/matches.hpp"

namespace hap::rt::compression {
namespace {
constexpr unsigned inserts[] = {0,  1,  2,  3,   4,   5,   6,   8,    10,   14,   18,    26,      34,
                                50, 66, 98, 130, 194, 322, 578, 1090, 2114, 6210, 22594, 16799810};
constexpr unsigned copies[] = {2,  3,  4,  5,  6,   7,   8,   9,   10,  12,   14,   18,      22,
                               30, 38, 54, 70, 102, 134, 198, 326, 582, 1094, 2118, 16779334};
constexpr unsigned ins_group[] = {0, 0, 0, 0, 8, 8, 0, 16, 8, 16, 16};
constexpr unsigned copy_group[] = {0, 8, 0, 8, 0, 8, 16, 0, 16, 8, 16};
unsigned width(const unsigned* base, unsigned code) {
    return std::bit_width(base[code + 1] - base[code]) - 1;
}
unsigned number(Bits& bits) {
    if (!bits.read(1))
        return 1;
    auto n = bits.read(3);
    return 1 + (1u << n) + bits.read(n);
}
Tree prefix(Bits& bits, unsigned size) {
    auto skip = bits.read(2);
    std::vector<unsigned> lengths(size);
    if (skip == 1) {
        auto count = 1 + bits.read(2);
        unsigned symbols[4]{};
        for (unsigned i = 0; i < count; ++i) {
            auto s = bits.read(std::bit_width(size - 1));
            check(s < size && !lengths[s]);
            lengths[s] = 1;
            symbols[i] = s;
        }
        if (count == 1)
            return Tree::single(symbols[0]);
        if (count == 3)
            lengths[symbols[1]] = lengths[symbols[2]] = 2;
        if (count == 4) {
            if (bits.read(1)) {
                lengths[symbols[1]] = 2;
                lengths[symbols[2]] = lengths[symbols[3]] = 3;
            } else
                for (auto s : symbols)
                    lengths[s] = 2;
        }
        return Tree(lengths);
    }
    constexpr unsigned order[] = {1, 2, 3, 4, 0, 5, 17, 6, 16, 7, 8, 9, 10, 11, 12, 13, 14, 15};
    std::vector<unsigned> codes(18);
    unsigned space = 32, active = 0, single = 0;
    for (unsigned i = skip; i < 18 && space; ++i) {
        auto c = bits.read(2);
        unsigned n = c == 0 ? 0 : c == 1 ? 4 : c == 2 ? 3 : !bits.read(1) ? 2 : bits.read(1) ? 5 : 1;
        if (n) {
            check(space >= (32u >> n));
            space -= 32u >> n;
            ++active;
            single = order[i];
            codes[single] = n;
        }
    }
    check(active != 0);
    Tree tree = active == 1 ? Tree::single(single) : Tree(codes);
    unsigned pos = 0, previous = 8, repeat = 0, last = 0;
    space = 32768;
    while (space) {
        auto s = tree.read(bits);
        unsigned n = s, k = 1;
        if (s < 16) {
            if (s)
                previous = s;
            repeat = 0;
        } else {
            n = s == 16 ? previous : 0;
            auto extra = s - 14;
            auto old = last == s ? repeat : 0;
            repeat = (old ? (old - 2) << extra : 0) + 3 + bits.read(extra);
            k = repeat - old;
        }
        last = s;
        check(k <= size - pos);
        if (n) {
            auto cost = k * (32768u >> n);
            check(cost <= space);
            space -= cost;
            std::fill_n(lengths.begin() + pos, k, n);
        }
        pos += k;
    }
    return Tree(lengths);
}
struct Category {
    unsigned types, previous = 1, current = 0, remaining = 0;
    Tree type, length;
    unsigned run(Bits& bits) const {
        constexpr unsigned counts[] = {1,   5,   9,   13,   17,   25,   33,   41,    49,
                                       65,  81,  97,  113,  145,  177,  209,  241,   305,
                                       369, 497, 753, 1265, 2289, 4337, 8433, 16625, 16793841};
        auto c = length.read(bits);
        return counts[c] + bits.read(width(counts, c));
    }
    explicit Category(Bits& bits) : types(number(bits)) {
        if (types > 1) {
            type = prefix(bits, types + 2);
            length = prefix(bits, 26);
            remaining = run(bits);
        }
    }
    unsigned next(Bits& bits) {
        if (types == 1)
            return 0;
        if (!remaining) {
            auto code = type.read(bits);
            auto value = code == 0 ? previous : code == 1 ? (current + 1) % types : code - 2;
            previous = current;
            current = value;
            remaining = run(bits);
        }
        --remaining;
        return current;
    }
};
struct Context {
    unsigned count;
    std::vector<unsigned> map;
    std::vector<Tree> trees;
    Context(Bits& bits, unsigned n) : count(number(bits)), map(n) {
        if (count == 1)
            return;
        auto rle = bits.read(1) ? 1 + bits.read(4) : 0;
        auto tree = prefix(bits, count + rle);
        for (unsigned i = 0; i < n;) {
            auto s = tree.read(bits);
            if (!s || s > rle)
                map[i++] = s ? s - rle : 0;
            else {
                auto k = (1u << s) + bits.read(s);
                check(k <= n - i);
                i += k;
            }
        }
        if (bits.read(1)) {
            std::vector<unsigned> list(count);
            for (unsigned i = 0; i < count; ++i)
                list[i] = i;
            for (auto& index : map) {
                auto value = list[index];
                std::rotate(list.begin(), list.begin() + index, list.begin() + index + 1);
                index = value;
            }
        }
        std::vector<bool> used(count);
        for (auto index : map)
            used[index] = true;
        check(std::find(used.begin(), used.end(), false) == used.end());
    }
    void load(Bits& bits, unsigned alphabet) {
        for (unsigned i = 0; i < count; ++i)
            trees.push_back(prefix(bits, alphabet));
    }
    unsigned read(Bits& bits, unsigned index) const {
        return trees[map[index]].read(bits);
    }
};
// RFC 7932 section 7.1, literal context classes.
unsigned context(unsigned mode, View data) {
    static constexpr uint8_t lut0[] = {
        0,  0,  0,  0,  0,  0,  0,  0,  0,  4,  4,  0,  0,  4,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
        0,  0,  0,  0,  0,  0,  0,  0,  8,  12, 16, 12, 12, 20, 12, 16, 24, 28, 12, 12, 32, 12, 36, 12,
        44, 44, 44, 44, 44, 44, 44, 44, 44, 44, 32, 32, 24, 40, 28, 12, 12, 48, 52, 52, 52, 48, 52, 52,
        52, 48, 52, 52, 52, 52, 52, 48, 52, 52, 52, 52, 52, 48, 52, 52, 52, 52, 52, 24, 12, 28, 12, 12,
        12, 56, 60, 60, 60, 56, 60, 60, 60, 56, 60, 60, 60, 60, 60, 56, 60, 60, 60, 60, 60, 56, 60, 60,
        60, 60, 60, 24, 12, 28, 12, 0,  0,  1,  0,  1,  0,  1,  0,  1,  0,  1,  0,  1,  0,  1,  0,  1,
        0,  1,  0,  1,  0,  1,  0,  1,  0,  1,  0,  1,  0,  1,  0,  1,  0,  1,  0,  1,  0,  1,  0,  1,
        0,  1,  0,  1,  0,  1,  0,  1,  0,  1,  0,  1,  0,  1,  0,  1,  0,  1,  0,  1,  0,  1,  0,  1,
        2,  3,  2,  3,  2,  3,  2,  3,  2,  3,  2,  3,  2,  3,  2,  3,  2,  3,  2,  3,  2,  3,  2,  3,
        2,  3,  2,  3,  2,  3,  2,  3,  2,  3,  2,  3,  2,  3,  2,  3,  2,  3,  2,  3,  2,  3,  2,  3,
        2,  3,  2,  3,  2,  3,  2,  3,  2,  3,  2,  3,  2,  3,  2,  3};
    static constexpr uint8_t lut1[] = {
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1,
        1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1,
        1, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1, 1, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2};
    static constexpr uint8_t lut2[] = {
        0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
        2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
        3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
        3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
        4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
        4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 7};
    unsigned a = data.empty() ? 0 : octet(data.back());
    unsigned b = data.size() < 2 ? 0 : octet(data[data.size() - 2]);
    if (!mode)
        return a & 63;
    if (mode == 1)
        return a >> 2;
    if (mode == 2)
        return lut0[a] | lut1[b];
    return 8 * lut2[a] + lut2[b];
}
struct Transform {
    View before;
    unsigned op;
    View after;
};
#include "compression/dictionary.inc"
std::string word(unsigned length, size_t id) {
    constexpr unsigned sizes[] = {0, 0, 0, 0, 10, 10, 11, 11, 10, 10, 10, 10, 10,
                                  9, 9, 8, 7, 7,  8,  7,  7,  6,  6,  5,  5};
    check(length >= 4 && length <= 24);
    auto transform = id >> sizes[length];
    check(transform < std::size(transforms));
    auto rule = transforms[transform];
    size_t pos = (id & ((1u << sizes[length]) - 1)) * length;
    for (unsigned i = 4; i < length; ++i)
        pos += i << sizes[i];
    std::string value;
    for (unsigned i = 0; i < length; ++i, ++pos)
        value += words[pos / 32][pos % 32];
    if (rule.op >= 12)
        value.erase(0, rule.op - 11);
    else if (rule.op >= 10) {
        for (size_t i = 0; i < length;) {
            auto c = octet(value[i]);
            auto n = c < 192 ? 1u : c < 224 ? 2u : 3u;
            if (n == 1 && c >= 97 && c <= 122)
                value[i] ^= 32;
            if (n > 1 && i + n <= length)
                value[i + n - 1] ^= n == 2 ? 32 : 5;
            if (rule.op == 10)
                break;
            i += n;
        }
    } else
        value.resize(length - std::min(length, rule.op));
    return std::string(rule.before) + value + std::string(rule.after);
}
struct Distances {
    size_t recent[4] = {4, 11, 15, 16};
    size_t read(Bits& bits, unsigned code, unsigned direct, unsigned postfix) {
        if (code < 4)
            return recent[code];
        if (code < 16) {
            auto delta = 1 + ((code - 4) % 6) / 2;
            auto d = recent[code >= 10];
            check((code & 1) || d > delta);
            return (code & 1) ? d + delta : d - delta;
        }
        code -= 16;
        if (code < direct)
            return code + 1;
        code -= direct;
        auto h = code >> postfix, low = code & ((1u << postfix) - 1), n = 1 + (h >> 1);
        check(n + postfix <= 60);
        uint64_t extra = bits.read(std::min(n, 32u));
        if (n > 32)
            extra |= uint64_t(bits.read(n - 32)) << 32;
        return ((((2ull + (h & 1)) << n) - 4 + extra) << postfix) + low + direct + 1;
    }
    void push(size_t d) {
        for (int i = 3; i > 0; --i)
            recent[i] = recent[i - 1];
        recent[0] = d;
    }
};
void meta(Bits& bits, Output& out, Distances& distances, size_t end, size_t window, View dictionary,
          bool large) {
    Category literal(bits), command(bits), distance(bits);
    auto postfix = bits.read(2);
    auto direct = bits.read(4) << postfix;
    std::vector<unsigned> modes(literal.types);
    for (auto& mode : modes)
        mode = bits.read(2);
    Context literals(bits, 64 * literal.types), offsets(bits, 4 * distance.types);
    literals.load(bits, 256);
    std::vector<Tree> commands;
    for (unsigned i = 0; i < command.types; ++i)
        commands.push_back(prefix(bits, 704));
    offsets.load(bits, 16 + direct + ((large ? 124 : 48) << postfix));
    while (out.data.size() < end) {
        auto cmd = commands[command.next(bits)].read(bits);
        auto ic = ins_group[cmd >> 6] + ((cmd >> 3) & 7), cc = copy_group[cmd >> 6] + (cmd & 7);
        auto insert = inserts[ic] + bits.read(width(inserts, ic));
        auto length = copies[cc] + bits.read(width(copies, cc));
        check(insert <= end - out.data.size());
        for (unsigned i = 0; i < insert; ++i) {
            auto t = literal.next(bits);
            auto index = t * 64 + context(modes[t], out.data);
            out.data += char(literals.read(bits, index));
        }
        if (out.data.size() == end)
            break;
        unsigned code =
            cmd < 128 ? 0 : offsets.read(bits, 4 * distance.next(bits) + std::min(3u, length - 2));
        auto d = distances.read(bits, code, direct, postfix);
        auto history = std::min(window, out.data.size());
        if (d > history + dictionary.size()) {
            auto value = word(length, d - history - dictionary.size() - 1);
            check(value.size() <= end - out.data.size());
            out.append(value);
        } else {
            check(length <= end - out.data.size());
            if (code)
                distances.push(d);
            out.copy(length, d, history, dictionary);
        }
    }
}
} // namespace
std::string unbrotli(View input, View dictionary, size_t limit, bool shared) {
    Reader in{input};
    Bits bits{in};
    unsigned log = 16;
    bool large = false;
    if (bits.read(1)) {
        auto n = bits.read(3);
        if (n)
            log = 17 + n;
        else {
            n = bits.read(3);
            if (n == 1) {
                check(shared && !bits.read(1));
                large = true;
                log = bits.read(6);
                check(log >= 10 && log <= 62);
            } else
                log = n ? 8 + n : 17;
        }
    }
    size_t window = (size_t{1} << log) - 16;
    Output out{{}, limit};
    Distances distances;
    bool last;
    do {
        last = bits.read(1) != 0;
        if (last && bits.read(1))
            break;
        auto n = bits.read(2) + 4;
        if (n == 7) {
            check(!bits.read(1));
            auto bytes = bits.read(2);
            auto skip = bytes ? bits.read(8 * bytes) + 1 : 0;
            check(bytes <= 1 || skip > (1u << (8 * (bytes - 1))));
            bits.align();
            in.take(skip);
            continue;
        }
        auto length = bits.read(4 * n) + 1;
        check(n == 4 || length > (1u << (4 * (n - 1))));
        out.room(length);
        if (!last && bits.read(1)) {
            bits.align();
            out.append(in.take(length));
        } else
            meta(bits, out, distances, out.data.size() + length, window, dictionary, large);
    } while (!last);
    bits.align();
    check(in.data.empty());
    return std::move(out.data);
}
namespace {
unsigned reverse_code(unsigned code, unsigned width) {
    unsigned result = 0;
    for (; width; --width, code >>= 1)
        result = result * 2 + (code & 1);
    return result;
}
// Balance the used alphabet. Small alphabets fit the simple representation.
// Larger ones use a complete four-bit tree over the sixteen code lengths.
struct Alphabet {
    std::vector<unsigned> lengths, codes;
    explicit Alphabet(unsigned n) : lengths(n), codes(n) {}
    void use(unsigned symbol) {
        lengths[symbol] = 1;
    }
    void emit(Writer& out) {
        std::vector<unsigned> used;
        for (unsigned i = 0; i < lengths.size(); ++i)
            if (lengths[i])
                used.push_back(i);
        if (used.empty())
            used.push_back(0);
        auto count = unsigned(used.size());
        unsigned depth = std::bit_width(count - 1), shorter = (1u << depth) - count;
        unsigned code = 0;
        for (unsigned i = 0; i < count; ++i) {
            auto s = used[i];
            auto n = depth - (i < shorter);
            if (i == shorter)
                code *= 2;
            lengths[s] = n;
            codes[s] = reverse_code(code++, n);
        }
        if (count <= 4) {
            out.put(1, 2);
            out.put(count - 1, 2);
            for (auto s : used)
                out.put(s, std::bit_width(unsigned(lengths.size() - 1)));
            if (count == 4)
                out.put(0, 1);
        } else {
            out.put(0, 2);
            for (unsigned i = 0; i < 18; ++i)
                out.put(i == 6 || i == 8 ? 0 : 1, 2);
            for (unsigned i = 0; i <= used.back(); ++i)
                out.put(reverse_code(lengths[i], 4), 4);
        }
    }
    void write(Writer& out, unsigned s) const {
        out.put(codes[s], lengths[s]);
    }
};
struct Command {
    unsigned ic, cc, symbol, offset = 0, extra = 0;
    explicit Command(Match match) {
        ic = unsigned(std::upper_bound(std::begin(inserts), std::end(inserts), match.literals) - inserts - 1);
        cc = unsigned(std::upper_bound(std::begin(copies), std::end(copies), std::max(2u, match.length)) -
                      copies - 1);
        unsigned group = 2;
        while (ins_group[group] != ic / 8 * 8 || copy_group[group] != cc / 8 * 8)
            ++group;
        symbol = group * 64 + (ic % 8) * 8 + cc % 8;
        if (match.distance) {
            auto value = match.distance + 3;
            extra = std::bit_width(value) - 2;
            offset = 16 + 2 * (extra - 1) + ((value >> extra) & 1);
        }
    }
};
void encode_meta(Writer& out, View data, const std::vector<Match>& matches, bool last) {
    auto n = unsigned(data.size());
    auto size = n <= 65536 ? 0u : n <= 1048576 ? 1u : 2u;
    out.put(last, 1);
    if (last)
        out.put(0, 1);
    out.put(size, 2);
    out.put(n - 1, 16 + 4 * size);
    if (!last)
        out.put(0, 1);
    out.put(0, 13); // one block per category, no direct codes, one tree per context map
    Alphabet literals(256), commands(704), distances(64);
    size_t pos = 0;
    for (auto m : matches) {
        Command cmd(m);
        commands.use(cmd.symbol);
        if (m.length)
            distances.use(cmd.offset);
        for (unsigned i = 0; i < m.literals; ++i)
            literals.use(octet(data[pos++]));
        pos += m.length;
    }
    literals.emit(out);
    commands.emit(out);
    distances.emit(out);
    pos = 0;
    for (auto m : matches) {
        Command cmd(m);
        commands.write(out, cmd.symbol);
        out.put(m.literals - inserts[cmd.ic], width(inserts, cmd.ic));
        out.put(std::max(2u, m.length) - copies[cmd.cc], width(copies, cmd.cc));
        for (unsigned i = 0; i < m.literals; ++i)
            literals.write(out, octet(data[pos++]));
        if (m.length) {
            distances.write(out, cmd.offset);
            out.put(m.distance + 3, cmd.extra);
            pos += m.length;
        }
    }
}
} // namespace
std::string brotli(View data, View dictionary) {
    Writer out;
    out.put(15, 4); // WBITS = 24
    if (data.empty())
        out.put(3, 2);
    Matches matches(data, dictionary, (1u << 24) - 16);
    for (size_t pos = 0; pos < data.size();) {
        auto n = std::min<size_t>(1u << 20, data.size() - pos);
        auto commands = matches.scan(pos, n, 5);
        encode_meta(out, data.substr(pos, n), commands, pos + n == data.size());
        pos += n;
    }
    return std::move(out.data);
}
} // namespace hap::rt::compression
