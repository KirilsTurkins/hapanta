#include "compression/matches.hpp"

namespace hap::rt::compression {
// Low word of the seed-zero XXH64 checksum required by RFC 8878.
uint32_t xxh(View data) {
    constexpr uint64_t p1 = 11400714785074694791ull, p2 = 14029467366897019727ull,
                       p3 = 1609587929392839161ull, p4 = 9650029242287828579ull, p5 = 2870177450012600261ull;
    auto mix = [](uint64_t acc, uint64_t x) { return std::rotl(acc + x * p2, 31) * p1; };
    Reader r{data};
    uint64_t h = p5;
    if (data.size() >= 32) {
        uint64_t v[] = {p1 + p2, p2, 0, 0 - p1};
        while (r.data.size() >= 32)
            for (auto& x : v)
                x = mix(x, r.little(8));
        h = std::rotl(v[0], 1) + std::rotl(v[1], 7) + std::rotl(v[2], 12) + std::rotl(v[3], 18);
        for (auto x : v)
            h = (h ^ mix(0, x)) * p1 + p4;
    }
    h += data.size();
    while (r.data.size() >= 8)
        h = std::rotl(h ^ mix(0, r.little(8)), 27) * p1 + p4;
    if (r.data.size() >= 4)
        h = std::rotl(h ^ (r.little(4) * p1), 23) * p2 + p3;
    while (!r.data.empty())
        h = std::rotl(h ^ (r.byte() * p5), 11) * p1;
    h = (h ^ (h >> 33)) * p2;
    h = (h ^ (h >> 29)) * p3;
    return uint32_t(h ^ (h >> 32));
}
namespace {
// The highest set bit of the last byte terminates a reverse stream.
struct Reverse {
    View data;
    size_t left;
    explicit Reverse(View s) : data(s), left(0) {
        check(!s.empty() && s.back());
        left = 8 * (s.size() - 1) + std::bit_width(octet(s.back())) - 1;
    }
    unsigned read(unsigned n) {
        check(n <= left);
        unsigned value = 0;
        while (n--) {
            --left;
            value = 2 * value + ((octet(data[left / 8]) >> (left % 8)) & 1);
        }
        return value;
    }
};
struct Entry {
    unsigned symbol, bits, base;
};
struct Table {
    unsigned log = 0;
    std::vector<Entry> rows;
    Table() = default;
    Table(unsigned width, const std::vector<int>& weights) : log(width), rows(size_t{1} << width) {
        auto size = 1u << width, high = size;
        std::vector<unsigned> next;
        for (unsigned s = 0; s < weights.size(); ++s) {
            if (weights[s] < 0)
                rows[--high].symbol = s;
            next.push_back(weights[s] < 0 ? 1u : unsigned(weights[s]));
        }
        unsigned pos = 0, step = size / 2 + size / 8 + 3;
        for (unsigned s = 0; s < weights.size(); ++s)
            for (int j = 0; j < weights[s]; ++j) {
                rows[pos].symbol = s;
                do {
                    pos = (pos + step) & (size - 1);
                } while (pos >= high);
            }
        check(pos == 0);
        for (auto& row : rows) {
            auto index = next[row.symbol]++;
            row.bits = width + 1 - std::bit_width(index);
            row.base = (index << row.bits) - size;
        }
    }
    static Table parse(Reader& in, unsigned maximum, unsigned max_log) {
        Bits b{in};
        auto log = 5 + b.read(4);
        check(log <= max_log);
        unsigned left = 1u << log, active = 0;
        std::vector<int> weights;
        while (left) {
            check(weights.size() <= maximum);
            auto width = std::bit_width(left + 1) - 1;
            auto cut = (2u << width) - left - 2;
            auto value = b.read(width);
            if (value >= cut && b.read(1))
                value += (1u << width) - cut;
            int w = int(value) - 1;
            weights.push_back(w);
            if (w == 0) {
                unsigned n;
                do {
                    n = b.read(2);
                    weights.insert(weights.end(), n, 0);
                    check(weights.size() <= maximum);
                } while (n == 3);
            } else {
                auto used = w < 0 ? 1u : unsigned(w);
                check(used <= left);
                left -= used;
                ++active;
            }
        }
        check(active >= 2);
        return Table(log, weights);
    }
    void select(Reader& in, unsigned mode, unsigned maximum, unsigned width, const Table& predefined) {
        if (!mode)
            *this = predefined;
        else if (mode == 1) {
            auto value = in.byte();
            check(value <= maximum);
            log = 0;
            rows = {{value, 0, 0}};
        } else if (mode == 2)
            *this = parse(in, maximum, width);
        else
            check(!rows.empty());
    }
    // Invert the decoding transition for the next state already emitted.
    unsigned emit(Writer& out, unsigned symbol, unsigned next, bool last) const {
        for (unsigned i = 0; i < rows.size(); ++i) {
            auto row = rows[i];
            if (row.symbol == symbol && (last || next - row.base < (1u << row.bits))) {
                if (!last)
                    out.put(next - row.base, row.bits);
                return i;
            }
        }
        throw Invalid{};
    }
};
const Table& literal_table() {
    static const Table t(6, {4, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1,  1,  2,  2,
                             2, 2, 2, 2, 2, 2, 2, 3, 2, 1, 1, 1, 1, 1, -1, -1, -1, -1});
    return t;
}
const Table& match_table() {
    static const Table t(6, {1, 4, 3, 2, 2, 2, 2, 2, 2, 1, 1,  1,  1,  1,  1,  1,  1, 1,
                             1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,  1,  1,  1,  1,  1,  1, 1,
                             1, 1, 1, 1, 1, 1, 1, 1, 1, 1, -1, -1, -1, -1, -1, -1, -1});
    return t;
}
const Table& offset_table() {
    static const Table t(
        5, {1, 1, 1, 1, 1, 1, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, -1, -1, -1, -1, -1});
    return t;
}

struct State {
    const Table& table;
    unsigned index;
    State(const Table& t, Reverse& bits) : table(t), index(bits.read(t.log)) {}
    Entry current() const {
        return table.rows[index];
    }
    void advance(Reverse& bits) {
        Entry e = current();
        index = e.base + bits.read(e.bits);
    }
};
std::vector<unsigned> weights(Reader& in) {
    auto h = in.byte();
    std::vector<unsigned> result;
    if (h >= 128) {
        for (unsigned i = 0; i < h - 127; i += 2) {
            auto v = in.byte();
            result.push_back(v >> 4);
            if (i + 1 < h - 127)
                result.push_back(v & 15);
        }
    } else {
        Reader src{in.take(h)};
        auto table = Table::parse(src, 11, 6);
        Reverse bits(src.data);
        State states[] = {State(table, bits), State(table, bits)};
        for (unsigned i = 0;; i ^= 1) {
            auto& state = states[i];
            check(result.size() < 255);
            result.push_back(state.current().symbol);
            if (state.current().bits > bits.left) {
                result.push_back(states[1 - i].current().symbol);
                break;
            }
            state.advance(bits);
        }
    }
    unsigned total = 0;
    for (auto w : result) {
        check(w <= 11);
        if (w)
            total += 1u << (w - 1);
    }
    auto rest = (1u << std::bit_width(total)) - total;
    check(result.size() < 256 && total > 0 && total < 2048 && std::has_single_bit(rest));
    result.push_back(std::bit_width(rest));
    return result;
}
// The longest Huffman codes occupy the low end of the decoding table.
struct Huffman {
    std::vector<Entry> rows;
    unsigned depth = 0;
    void parse(Reader& in) {
        auto w = weights(in);
        rows.clear();
        unsigned total = 0;
        for (auto n : w)
            if (n)
                total += 1u << (n - 1);
        depth = std::bit_width(total) - 1;
        for (unsigned n = 1; n <= depth; ++n)
            for (unsigned s = 0; s < w.size(); ++s)
                if (w[s] == n)
                    rows.insert(rows.end(), size_t{1} << (n - 1), Entry{s, depth + 1 - n, 0});
        check(rows.size() == total && std::count(w.begin(), w.end(), 1u) >= 2);
    }
    void decode(View stream, std::string& out, size_t count) const {
        Reverse bits(stream);
        check(depth != 0);
        for (size_t i = 0; i < count; ++i) {
            auto n = unsigned(std::min<size_t>(depth, bits.left));
            auto pos = bits.left;
            auto row = rows[bits.read(n) << (depth - n)];
            check(row.bits <= n);
            bits.left = pos - row.bits;
            out += char(row.symbol);
        }
        check(!bits.left);
    }
    std::string literals(Reader& in, size_t bound) {
        auto header = in.byte(), type = header & 3, format = (header >> 2) & 3;
        if (type < 2) {
            auto n = (format & 1) ? (header >> 4) + (in.little(format == 1 ? 1 : 2) << 4) : header >> 3;
            check(n <= bound);
            if (type == 1)
                return std::string(n, char(in.byte()));
            return std::string(in.take(n));
        }
        auto width = format < 2 ? 10u : format == 2 ? 14u : 18u;
        auto fields = (header >> 4) | (in.little((2 * width - 4) / 8) << 4);
        auto n = fields & ((1u << width) - 1);
        check(n <= bound);
        Reader src{in.take(fields >> width)};
        if (type == 2)
            parse(src);
        std::string result;
        if (format) {
            size_t sizes[] = {src.little(2), src.little(2), src.little(2)};
            size_t chunk = (n + 3) / 4;
            check(n >= 3 * chunk);
            for (auto size : sizes)
                decode(src.take(size), result, chunk);
            n -= 3 * chunk;
        }
        decode(src.data, result, n);
        return result;
    }
};
constexpr unsigned ll[] = {0,   1,   2,   3,    4,    5,    6,    7,     8,     9,     10,    11, 12,
                           13,  14,  15,  16,   18,   20,   22,   24,    28,    32,    40,    48, 64,
                           128, 256, 512, 1024, 2048, 4096, 8192, 16384, 32768, 65536, 131072};
constexpr unsigned ml[] = {3,  4,   5,   6,   7,    8,    9,    10,   11,    12,    13,    14,    15, 16,
                           17, 18,  19,  20,  21,   22,   23,   24,   25,    26,    27,    28,    29, 30,
                           31, 32,  33,  34,  35,   37,   39,   41,   43,    47,    51,    59,    67, 83,
                           99, 131, 259, 515, 1027, 2051, 4099, 8195, 16387, 32771, 65539, 131075};
unsigned extra(const unsigned* base, unsigned code) {
    return std::bit_width(base[code + 1] - base[code]) - 1;
}
struct Frame {
    Huffman huffman;
    Table literals, offsets, matches;
    size_t recent[3] = {1, 4, 8};
    View dictionary;
    explicit Frame(View history) : dictionary(history) {
        if (history.starts_with("\x37\xa4\x30\xec")) {
            Reader in{history.substr(4)};
            check(in.little(4) != 0);
            huffman.parse(in);
            offsets = Table::parse(in, 31, 8);
            matches = Table::parse(in, 52, 9);
            literals = Table::parse(in, 35, 9);
            for (auto& distance : recent)
                distance = in.little(4);
            dictionary = in.data;
            for (auto distance : recent)
                check(distance && distance <= dictionary.size());
        }
    }
    size_t distance(uint64_t value, bool empty) {
        if (value <= 3) {
            value += empty;
            if (value == 1)
                return recent[0];
            if (value == 2) {
                std::swap(recent[0], recent[1]);
                return recent[0];
            }
            value = value == 3 ? recent[2] + 3 : recent[0] + 2;
        }
        recent[2] = recent[1];
        recent[1] = recent[0];
        recent[0] = value - 3;
        return recent[0];
    }
    void block(Reader in, Output& out, size_t window, size_t maximum) {
        auto start = out.data.size();
        auto raw = huffman.literals(in, maximum);
        Reader source{raw};
        auto count = in.byte();
        if (count == 0) {
            check(in.data.empty());
            out.append(raw);
            return;
        }
        if (count == 255)
            count = 0x7f00 + unsigned(in.little(2));
        else if (count >= 128)
            count = ((count - 128) << 8) + in.byte();
        check(count && count <= (maximum - raw.size()) / 3);
        auto mode = in.byte();
        check(!(mode & 3));
        literals.select(in, mode >> 6, 35, 9, literal_table());
        offsets.select(in, (mode >> 4) & 3, 31, 8, offset_table());
        matches.select(in, (mode >> 2) & 3, 52, 9, match_table());
        Reverse bits(in.data);
        State l(literals, bits), o(offsets, bits), m(matches, bits);
        while (count--) {
            auto oc = o.current().symbol, mc = m.current().symbol, lc = l.current().symbol;
            auto offset = (uint64_t{1} << oc) + bits.read(oc);
            auto length = ml[mc] + bits.read(extra(ml, mc));
            auto n = ll[lc] + bits.read(extra(ll, lc));
            // Count all literals, including the tail, against the block ceiling.
            check(source.data.size() + length <= maximum - (out.data.size() - start));
            out.append(source.take(n));
            auto history = out.data.size();
            out.copy(length, distance(offset, n == 0), std::min(history, window),
                     history <= window ? dictionary : View{});
            if (count) {
                l.advance(bits);
                m.advance(bits);
                o.advance(bits);
            }
        }
        check(bits.left == 0 && source.data.size() <= maximum - (out.data.size() - start));
        out.append(source.data);
    }
};
} // namespace

Part unzstd(View input, View dictionary, size_t window, size_t limit) {
    Reader in{input};
    Frame frame(dictionary);
    Output out{{}, limit};
    auto maximum = std::min<size_t>(window, 131072);
    bool last;
    do {
        auto header = in.little(3), type = (header >> 1) & 3, n = header >> 3;
        last = (header & 1) != 0;
        check(n <= maximum && type != 3);
        if (!type)
            out.append(in.take(n));
        else if (type == 1)
            out.repeat(n, char(in.byte()));
        else
            frame.block({in.take(n)}, out, window, maximum);
    } while (!last);
    return {std::move(out.data), input.size() - in.data.size()};
}

std::string zstandard(View input, View dictionary) {
    check(input.size() <= 131072);
    if (dictionary.starts_with("\x37\xa4\x30\xec"))
        dictionary = Frame(dictionary).dictionary;
    auto commands = Matches(input, dictionary, 8388608).scan(0, input.size(), 5);
    std::string raw;
    size_t pos = 0;
    for (auto cmd : commands) {
        raw += input.substr(pos, cmd.literals);
        pos += cmd.literals + cmd.length;
    }
    if (!commands.empty() && !commands.back().length)
        commands.pop_back();
    if (commands.empty())
        return std::string(input);
    std::string result;
    auto n = raw.size();
    if (n < 32)
        little(result, n << 3, 1);
    else if (n < 4096)
        little(result, (n << 4) | 4, 2);
    else
        little(result, (n << 4) | 12, 3);
    result += raw;
    auto count = commands.size();
    if (count < 128)
        little(result, count, 1);
    else {
        little(result, 128 + (count >> 8), 1);
        little(result, count, 1);
    }
    result += '\0'; // all three predefined FSE distributions
    Writer stream;
    unsigned l = 0, m = 0, o = 0;
    bool last = true;
    for (auto i = commands.rbegin(); i != commands.rend(); ++i) {
        auto lc = unsigned(std::upper_bound(std::begin(ll), std::end(ll), i->literals) - ll - 1);
        auto mc = unsigned(std::upper_bound(std::begin(ml), std::end(ml), i->length) - ml - 1);
        auto offset = i->distance + 3, oc = unsigned(std::bit_width(offset) - 1);
        o = offset_table().emit(stream, oc, o, last);
        m = match_table().emit(stream, mc, m, last);
        l = literal_table().emit(stream, lc, l, last);
        stream.put(i->literals - ll[lc], extra(ll, lc));
        stream.put(i->length - ml[mc], extra(ml, mc));
        stream.put(offset, oc);
        last = false;
    }
    stream.put(m, 6);
    stream.put(o, 5);
    stream.put(l, 6);
    stream.put(1, 1);
    return result + stream.data;
}
} // namespace hap::rt::compression
