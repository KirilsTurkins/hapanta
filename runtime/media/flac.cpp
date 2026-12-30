#include "media/codec.hpp"

namespace hap::rt::media {
namespace {
// FLAC bit fields run most significant bit first, including across channels.
struct Input {
    View bytes;
    size_t pos = 0;
    uint64_t get(unsigned bits) {
        uint64_t value = 0;
        while (bits) {
            check(pos / 8 < bytes.size());
            unsigned left = 8 - unsigned(pos % 8), take = std::min(bits, left);
            value = (value << take) | ((octet(bytes[pos / 8]) >> (left - take)) & ((1u << take) - 1));
            bits -= take;
            pos += take;
        }
        return value;
    }
    int64_t number(unsigned bits) {
        if (!bits)
            return 0;
        auto sign = uint64_t(1) << (bits - 1);
        return int64_t((get(bits) ^ sign) - sign);
    }
    uint64_t unary(uint64_t limit) {
        uint64_t n = 0;
        while (!get(1))
            check(++n <= limit);
        return n;
    }
    View since(size_t start) const {
        return bytes.substr(start, pos / 8 - start);
    }
};
struct Output {
    std::string bytes;
    unsigned filled = 0;
    void put(uint64_t x, unsigned bits) {
        while (bits) {
            if (!filled)
                bytes += char(0);
            unsigned take = std::min(8 - filled, bits);
            bits -= take;
            filled += take;
            bytes.back() |= char(((x >> bits) & ((1u << take) - 1)) << (8 - filled));
            filled %= 8;
        }
    }
};
unsigned crc(View bytes, unsigned bits) {
    unsigned value = 0, top = 1u << bits, poly = bits == 8 ? 0x107 : 0x18005;
    for (char c : bytes) {
        value ^= octet(c) << (bits - 8);
        for (unsigned j = 0; j < 8; ++j) {
            value <<= 1;
            if (value & top)
                value ^= poly;
        }
    }
    return value;
}
uint64_t index(Input& in) {
    auto first = uint8_t(in.get(8));
    auto n = std::countl_one(first);
    if (!n)
        return first;
    check(n >= 2 && n <= 7);
    uint64_t x = first & (127u >> n);
    for (int j = 1; j < n; ++j) {
        check(in.get(2) == 2);
        x = (x << 6) | in.get(6);
    }
    check(x >= (1ull << (n == 2 ? 7 : 5 * n - 4)));
    return x;
}
void index(Output& out, size_t x) {
    if (x < 128) {
        out.put(x, 8);
        return;
    }
    unsigned n = 2;
    while (x >= (1ull << (5 * n + 1)))
        ++n;
    check(n <= 6);
    out.put((255u << (8 - n)) | (x >> (6 * (n - 1))), 8);
    while (--n)
        out.put(128 | ((x >> (6 * (n - 1))) & 63), 8);
}
using Channel = std::vector<int64_t>;
void residual(Input& in, Channel& x, unsigned order) {
    unsigned method = unsigned(in.get(2));
    check(method < 2);
    size_t parts = size_t(1) << in.get(4), size = x.size() / parts;
    check(size > order && size * parts == x.size());
    for (size_t p = 0; p < parts; ++p) {
        unsigned k = unsigned(in.get(4 + method));
        bool escape = k == ((16u << method) - 1);
        unsigned width = escape ? unsigned(in.get(5)) : 0;
        for (size_t i = p ? p * size : order; i < (p + 1) * size; ++i) {
            if (escape)
                x[i] = in.number(width);
            else {
                auto folded = (in.unary(UINT32_MAX >> k) << k) | in.get(k);
                check(folded < UINT32_MAX);
                x[i] = int64_t(folded >> 1) ^ -int64_t(folded & 1);
            }
        }
    }
}
void subframe(Input& in, Channel& x, unsigned bits) {
    check(!in.get(1));
    unsigned kind = unsigned(in.get(6));
    unsigned wasted = in.get(1) ? 1 + unsigned(in.unary(bits)) : 0;
    check(wasted < bits);
    bits -= wasted;
    if (!kind)
        std::fill(x.begin(), x.end(), in.number(bits));
    else if (kind == 1)
        for (auto& v : x)
            v = in.number(bits);
    else {
        constexpr int fixed[5][4] = {{}, {1}, {2, -1}, {3, -3, 1}, {4, -6, 4, -1}};
        check((kind >= 8 && kind <= 12) || kind >= 32);
        unsigned order = kind >= 32 ? kind - 31 : kind - 8;
        check(order < x.size());
        for (unsigned i = 0; i < order; ++i)
            x[i] = in.number(bits);
        int64_t coeff[32]{};
        int shift = 0;
        if (kind >= 32) {
            unsigned precision = 1 + unsigned(in.get(4));
            shift = int(in.number(5));
            check(precision != 16 && shift >= 0);
            for (unsigned i = 0; i < order; ++i)
                coeff[i] = in.number(precision);
        } else
            std::copy_n(fixed[order], order, coeff);
        residual(in, x, order);
        for (size_t i = order; i < x.size(); ++i) {
            int64_t sum = 0;
            for (size_t j = 0; j < order; ++j)
                sum += coeff[j] * x[i - 1 - j];
            x[i] += sum >> shift;
            auto bound = 1ll << (bits - 1);
            check(-bound <= x[i] && x[i] < bound);
        }
    }
    for (auto& v : x)
        v *= 1ll << wasted;
}
void writeChannel(Output& out, const Channel& x, unsigned bits) {
    if (std::all_of(x.begin(), x.end(), [&](auto v) { return v == x.front(); })) {
        out.put(0, 8);
        out.put(uint64_t(x.front()), bits);
        return;
    }
    // Price a first-order fixed predictor against verbatim samples.
    auto delta = [&](size_t i) {
        int64_t d = x[i] - x[i - 1];
        return uint64_t(d < 0 ? -2 * d - 1 : 2 * d);
    };
    uint64_t best = bits * x.size();
    unsigned rice = 15;
    for (unsigned k = 0; k < 15; ++k) {
        uint64_t cost = bits + 10 + (x.size() - 1) * (1 + k);
        for (size_t i = 1; i < x.size() && cost < best; ++i)
            cost += delta(i) >> k;
        if (cost < best) {
            best = cost;
            rice = k;
        }
    }
    if (rice == 15) {
        out.put(2, 8);
        for (auto v : x)
            out.put(uint64_t(v), bits);
        return;
    }
    out.put(18, 8);
    out.put(uint64_t(x[0]), bits);
    out.put(rice, 10);
    for (size_t i = 1; i < x.size(); ++i) {
        auto d = delta(i);
        for (auto zeros = d >> rice; zeros; --zeros)
            out.put(0, 1);
        out.put(1, 1);
        out.put(d, rice);
    }
}
} // namespace
std::string frames(Format f, View pcm) {
    compression::Reader in{pcm};
    Output out;
    auto stride = f.channels * (f.bits / 8);
    for (size_t frame = 0; !in.data.empty(); ++frame) {
        size_t start = out.bytes.size();
        auto n = std::min<size_t>(4096, in.data.size() / stride);
        check(n > 0);
        out.put(0xfff870, 24);
        out.put((f.channels - 1) << 4, 8);
        index(out, frame);
        out.put(n - 1, 16);
        out.put(crc(View(out.bytes).substr(start), 8), 8);
        std::vector<Channel> channels(f.channels, Channel(n));
        auto sign = 1ull << (f.bits - 1);
        for (size_t i = 0; i < n; ++i)
            for (auto& ch : channels)
                ch[i] = int64_t((in.little(unsigned(f.bits / 8)) ^ sign) - sign);
        for (auto& ch : channels)
            writeChannel(out, ch, unsigned(f.bits));
        if (out.filled)
            out.put(0, 8 - out.filled);
        out.put(crc(View(out.bytes).substr(start), 16), 16);
    }
    return out.bytes;
}
std::string samples(Format f, View data, size_t limit, size_t maxBlock) {
    Input in{data};
    std::string out;
    size_t total = 0, frame = 0;
    bool variable = false;
    while (in.pos / 8 < data.size()) {
        size_t start = in.pos / 8;
        check(in.get(15) == 0x7ffc);
        bool strategy = in.get(1) != 0;
        if (!frame)
            variable = strategy;
        check(variable == strategy);
        unsigned block = unsigned(in.get(4)), rate = unsigned(in.get(4)), mode = unsigned(in.get(4));
        constexpr unsigned widths[] = {0, 8, 12, 0, 16, 20, 24, 32};
        auto bits = unsigned(in.get(3));
        check(block && rate != 15 && mode <= 10 && (!bits || widths[bits] == f.bits) && !in.get(1));
        check(f.channels == (mode < 8 ? mode + 1 : 2));
        check(index(in) == (variable ? total : frame));
        size_t n = block == 1   ? 192
                   : block <= 5 ? 576u << (block - 2)
                   : block <= 7 ? 1 + size_t(in.get(block == 6 ? 8 : 16))
                                : 256u << (block - 8);
        check(n <= maxBlock);
        constexpr unsigned rates[] = {0,     88200, 176400, 192000, 8000,  16000,
                                      22050, 24000, 32000,  44100,  48000, 96000};
        if (rate)
            check(f.rate == (rate <= 11   ? rates[rate]
                             : rate == 12 ? 1000 * in.get(8)
                                          : in.get(16) * (rate == 14 ? 10 : 1)));
        auto sum = crc(in.since(start), 8);
        check(in.get(8) == sum);
        if (n * f.channels * ((f.bits + 7) / 8) > limit - out.size())
            throw compression::Limit{};
        std::vector<Channel> channels(f.channels, Channel(n));
        for (size_t j = 0; j < f.channels; ++j)
            subframe(in, channels[j],
                     unsigned(f.bits) + ((mode == 9 && j == 0) || ((mode == 8 || mode == 10) && j == 1)));
        check(!in.get(unsigned((8 - in.pos % 8) % 8)));
        sum = crc(in.since(start), 16);
        check(in.get(16) == sum);
        for (size_t i = 0; i < n; ++i) {
            if (mode == 8)
                channels[1][i] = channels[0][i] - channels[1][i];
            if (mode == 9)
                channels[0][i] += channels[1][i];
            if (mode == 10) {
                channels[0][i] += (channels[1][i] + 1) >> 1;
                channels[1][i] = channels[0][i] - channels[1][i];
            }
            for (auto& ch : channels) {
                auto bound = 1ll << (f.bits - 1);
                check(-bound <= ch[i] && ch[i] < bound);
                little(out, uint64_t(ch[i]), unsigned((f.bits + 7) / 8));
            }
        }
        total += n;
        ++frame;
    }
    return out;
}
} // namespace hap::rt::media
