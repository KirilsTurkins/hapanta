#include "guard.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <io.h>
#include <iostream>
#include <vector>

// The Go driver supplies input and independently computed answers. Only
// this small host needs the Win64 object ABI and the host receipt.
extern "C" {
hapanta_byte_map hapanta_HexDigits, hapanta_Sextets, hapanta_HexValue;
hapanta_byte_map hapanta_PackA, hapanta_PackB, hapanta_PackC, hapanta_PackD, hapanta_PackE, hapanta_PackF;
hapanta_byte_map hapanta_PackG, hapanta_PackH, hapanta_PackI, hapanta_PackJ, hapanta_PackK;
hapanta_recurrence hapanta_CountA, hapanta_CountB, hapanta_CountC, hapanta_CountD, hapanta_CountE,
    hapanta_CountF;
hapanta_recurrence hapanta_CountG, hapanta_CountH, hapanta_CountI, hapanta_CountJ, hapanta_CountK,
    hapanta_CountL;
hapanta_recurrence hapanta_FinalState, hapanta_States, hapanta_Sums;
}
namespace {
constexpr hapanta_byte_map* maps[] = {hapanta_HexDigits, hapanta_Sextets, hapanta_HexValue, hapanta_PackA,
                                      hapanta_PackB,     hapanta_PackC,   hapanta_PackD,    hapanta_PackE,
                                      hapanta_PackF,     hapanta_PackG,   hapanta_PackH,    hapanta_PackI,
                                      hapanta_PackJ,     hapanta_PackK};
constexpr hapanta_recurrence* steps[] = {hapanta_CountA,     hapanta_CountB, hapanta_CountC, hapanta_CountD,
                                         hapanta_CountE,     hapanta_CountF, hapanta_CountG, hapanta_CountH,
                                         hapanta_CountI,     hapanta_CountJ, hapanta_CountK, hapanta_CountL,
                                         hapanta_FinalState, hapanta_States, hapanta_Sums};

struct Example {
    uint32_t entry, cells, input, output;
    uint64_t seed, status;
};
static_assert(sizeof(Example) == 32);
void receive(void* p, size_t size) {
    if (size && std::fread(p, 1, size, stdin) != size)
        throw std::runtime_error("truncated test data");
}
} // namespace

int main() try {
    hap::native::Context context;
    if (_setmode(_fileno(stdin), _O_BINARY) < 0)
        throw std::runtime_error("cannot read binary fixtures");
    Guard left, right;
    uint32_t count = 0;
    receive(&count, sizeof(count));
    for (uint32_t i = 0; i < count; ++i) {
        Example x{};
        receive(&x, sizeof(x));
        auto input = left.end<uint8_t>(x.input);
        auto output = right.end<uint8_t>(x.output);
        std::vector<uint8_t> original(x.input), expected(x.output);
        receive(original.data(), x.input);
        receive(expected.data(), x.output);
        if (x.input)
            std::memcpy(input, original.data(), x.input);
        constexpr uint8_t sentinel = 0xd7;
        std::memset(input - 16, sentinel, 16);
        std::memset(output - 16, sentinel, 16 + x.output);
        const auto seed = x.seed;
        uint64_t status;
        const bool map = x.entry < std::size(maps);
        if (map)
            status = maps[x.entry](x.cells ? input : nullptr, x.cells ? output : nullptr, x.cells);
        else if (x.entry - std::size(maps) < std::size(steps))
            status = steps[x.entry - std::size(maps)](&x.seed, input, output, x.cells);
        else
            throw std::runtime_error("unknown kernel");
        if (x.seed != seed || !std::equal(original.begin(), original.end(), input) ||
            !std::all_of(input - 16, input, [](uint8_t v) { return v == sentinel; }) ||
            !std::all_of(output - 16, output, [](uint8_t v) { return v == sentinel; }) ||
            x.status != status ||
            ((map || !status) && !std::equal(expected.begin(), expected.end(), output))) {
            std::cerr << "case " << i << " kernel " << x.entry << " length " << x.cells << " status "
                      << status << " expected " << x.status << '\n';
            return 1;
        }
    }
    if (!count || std::fgetc(stdin) != EOF || std::ferror(stdin))
        throw std::runtime_error("invalid test stream");
    std::cout << count << " guarded object calls passed\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
