#include "common/device/targets.hpp"
#include "gpu/compose.hpp"
#include "gpu/intel/target.hpp"
#include "gpu/nvidia/target.hpp"
#include "runtime/device/cost.hpp"
#include "runtime/device/queue.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <stdexcept>

namespace {
using namespace hap::gpu;
constexpr auto out = first_result;
constexpr Value r = right_input, l = left_input;

void require(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}

void invalid(Map m) {
    require(!valid(m), "invalid graph accepted by verifier");
    require(!nvidia::supports(m), "invalid graph admitted for NVIDIA");
    auto rejected = [](auto encode) {
        try {
            encode();
        } catch (const std::logic_error&) {
            return true;
        }
        return false;
    };
    require(rejected([&] { (void)nvidia::turing(m); }) && rejected([&] { (void)intel::xe_lp(m); }),
            "invalid graph emitted");
}

void graphs() {
    invalid({Lane::byte, {}});
    invalid({static_cast<Lane>(99), {{Op::bit_xor, r}}});
    invalid({Lane::word, {{static_cast<Op>(255), r}}});
    invalid({Lane::integer, {{Op::add, out}}}); // read before definition
    invalid({Lane::integer, {{Op::add, l}}});   // missing source
    invalid({Lane::i32, {{Op::add, r, 2}}, 2});
    invalid({Lane::integer, {{Op::add, r, l, 7}}, 2});
    invalid({Lane::byte, {{Op::bit_xor, r}, {Op::bit_and, r}}});
    invalid({Lane::word, {{Op::bit_xor, r}}, 0});
    invalid({Lane::word, {{Op::bit_xor, r}}, 9});
    invalid({Lane::integer, {{Op::bit_xor, r}}});
    invalid({Lane::integer, {{Op::absolute, r, constant, 1}}});
    invalid({Lane::rgba, {{Op::permute, r, constant, 0x4012}}});
    invalid({Lane::rgba, {{Op::add, r, constant, 1}}});
    invalid({Lane::byte, {{Op::permute, r, constant, 0x3012}}});
    invalid({Lane::byte, {{Op::bit_and, r, constant, 256}}});
    invalid({Lane::real, {{Op::fadd, r, constant, 0x7f800000}}});
    invalid({Lane::real, {{Op::fadd, r, constant, 0xffc00001}}});
    invalid({Lane::real, {{Op::add, r}}});
    invalid({Lane::i32, {{Op::fmul, r}}});

    const Map a{Lane::i32, {{Op::multiply, r, r}}};
    const Map b{Lane::integer, {{Op::multiply, r, r}}};
    require(valid(std::vector{a, b}), "valid specializations");
    require(!valid(std::vector{a, a}), "duplicate specialization");
    require(!valid(std::vector{a, Map{Lane::real, {{Op::fadd, r, l}}, 2}}), "arity mismatch");
    require(!valid(std::vector{a, Map{Lane::rgba, {{Op::permute, r, constant, 0x3012}}}}),
            "packed ambiguity");

    Map chain{Lane::word, {}};
    Value previous = r;
    for (size_t i = 0; i < max_steps; ++i) {
        chain.steps.push_back({Op::bit_xor, previous, constant, 0xf00fu});
        previous = static_cast<Value>(out + i);
    }
    require(valid(chain), "graph at step limit");
    chain.steps.push_back({Op::bit_xor, previous});
    invalid(chain);
}

void ranges() {
    invalid({Lane::byte, {{Op::add, r, constant, 1}, {Op::bit_and, out, constant, 0}}});
    invalid({Lane::word, {{Op::multiply, r, r}}});
    invalid({Lane::word, {{Op::reverse_subtract, r, constant, 1}}});
    require(input_limit({Lane::i32, {{Op::minimum, r, l}}, 2}) == (1u << 31),
            "full range includes INT32_MIN");
    require(input_limit({Lane::integer, {{Op::multiply, r, r}}}) == 46340u, "square limit");
    require(input_limit({Lane::i32, {{Op::absolute, r}}}) == uint32_t{INT32_MAX}, "absolute minimum");
    require(input_limit({Lane::i32, {{Op::reverse_subtract, r}}}) == uint32_t{INT32_MAX}, "negative minimum");
    require(input_limit({Lane::integer, {{Op::add, r, l}}, 2}) == 1073741823u, "sum limit");
    require(input_limit({Lane::integer,
                         {{Op::multiply, r, l}, {Op::multiply, 2, 3}, {Op::reverse_subtract, out, out + 1}},
                         4}) == 32767u,
            "edge limit");
    require(input_limit({Lane::word, {{Op::multiply, r, constant, 1}}}) == UINT32_MAX, "full unsigned word");
    require(input_limit({Lane::byte, {{Op::bit_and, r, constant, 15}, {Op::multiply, out, out}}}) == 255u,
            "mask");
}

void simplification() {
    Map mix{Lane::integer, {}};
    for (uint32_t i = 1; i <= 6; ++i)
        mix.steps.push_back({Op::add, r, constant, i});
    Value previous = out;
    for (Value j = 1; j < 6; ++j) {
        mix.steps.push_back({Op::add, previous, static_cast<Value>(out + j)});
        previous = static_cast<Value>(out + mix.steps.size() - 1);
    }
    const Map fast{Lane::integer, {{Op::multiply, r, constant, 6}, {Op::add, out, constant, 21}}};
    require(simplify(mix) == fast && input_limit(mix) == input_limit(fast), "missed linear sum");
    // Algebraic cancellation must neither remove an input nor narrow the
    // admitted domain. Only the original upper bound is legal at dispatch.
    const Map guarded{Lane::i32,
                      {{Op::add, r, constant, 2147483600u}, {Op::add, out, constant, 0u - 2147483598u}}};
    require(input_limit(guarded) == 47u && simplify(guarded) == Map{Lane::i32, {{Op::add, r, constant, 2}}},
            "guarded cancellation");
    const Map missing{Lane::i32, {{Op::reverse_subtract, l, l}, {Op::add, out, r}}, 2};
    require(simplify(missing) == missing, "removed a shape dependency");
    const Map nonlinear{Lane::integer, {{Op::multiply, r, r}, {Op::add, out, constant, 7}}};
    require(simplify(nonlinear) == nonlinear, "changed a nonlinear operation");
    const Map floating{Lane::real,
                       {{Op::fadd, r, constant, 0x4c000000}, {Op::fadd, out, constant, 0xcc000000}}};
    require(simplify(floating) == floating, "reassociated floating-point arithmetic");
    const Map unsigned_input{Lane::byte, {{Op::add, r, constant, 1}, {Op::reverse_subtract, out}}};
    require(simplify(unsigned_input) == unsigned_input, "replaced an invalid graph");
}

void composition() {
    Map swap{Lane::rgba, {{Op::permute, r, constant, 0x3012}}};
    Map negative{Lane::rgba, {{Op::bit_xor, r, constant, 0x00ffffff}}};
    Map film = swap;
    const auto n = compose(film, negative, std::array{out});
    require(n && *n == out + 1 && film.steps[1].source == out, "unary register remapping");
    Map restored = film;
    require(compose(restored, swap, std::array{*n}) && simplify(restored) == negative,
            "redundant channel permutations");
    Map pair{Lane::rgba, {{Op::bit_or, r, l}}, 2};
    Map blend{Lane::rgba, {}, 2};
    const auto first = compose(blend, swap, std::array{l});
    const auto repeated = compose(blend, swap, std::array{l});
    require(first && first == repeated && blend.steps.size() == 1, "calls did not reuse values");
    require(compose(blend, pair, std::array{r, *first}) && valid(blend) && blend.steps.back().source == r &&
                blend.steps.back().other == out,
            "dyadic register remapping");
    require(!compose(film, pair, std::array{r}) && !compose(film, negative, std::array{constant}) &&
                !compose(film, {Lane::byte, {{Op::bit_xor, r}}}, std::array{r}),
            "incompatible maps composed");
    auto long_map = swap;
    Value last = out;
    while (long_map.steps.size() + 1 < max_steps)
        last = compose(long_map, swap, std::array{last}).value();
    const auto prior = long_map;
    require(!compose(long_map, film, std::array{last}) && long_map == prior,
            "partial graph left after exceeding the operation bound");

    // Independent byte-wise reference including repeated selectors,
    // destructive masks and alpha. Every channel sees all 256 values.
    Map masks{Lane::rgba,
              {{Op::bit_xor, r, constant, 0x03a0d075},
               {Op::permute, out, constant, 0x0322},
               {Op::bit_and, out + 1, constant, 0x33aa0fff},
               {Op::bit_or, out + 2, constant, 0x80014080},
               {Op::permute, out + 3, constant, 0x2031},
               {Op::bit_xor, out + 4, constant, 0x72a06d44}}};
    auto reduced = simplify(masks);
    require(valid(reduced) && reduced.steps.size() <= 3, "uncombined channel masks");
    auto evaluate = [](const Map& map, std::array<uint8_t, 4> lanes) {
        for (auto step : map.steps) {
            const auto prior = lanes;
            for (unsigned i = 0; i < 4; ++i) {
                const auto mask = static_cast<uint8_t>(step.immediate >> (8 * i));
                switch (step.op) {
                case Op::permute:
                    lanes[i] = prior[(step.immediate >> (4 * i)) & 3];
                    break;
                case Op::bit_and:
                    lanes[i] &= mask;
                    break;
                case Op::bit_or:
                    lanes[i] |= mask;
                    break;
                case Op::bit_xor:
                    lanes[i] ^= mask;
                    break;
                default:
                    throw std::logic_error("unexpected pixel operation");
                }
            }
        }
        return lanes;
    };
    for (unsigned i = 0; i < 256; ++i) {
        std::array<uint8_t, 4> pixel{};
        for (unsigned j = 0; j < 4; ++j)
            pixel[j] = static_cast<uint8_t>(i + 61 * j);
        require(evaluate(masks, pixel) == evaluate(reduced, pixel), "channel rewrite changed a byte");
    }
}

void targets() {
    using namespace hap::device;
    struct Probe {
        bool turing, xe;
        unsigned& first;
        unsigned& second;
        bool nvidia() {
            ++first;
            return turing;
        }
        bool intel() {
            ++second;
            return xe;
        }
    };
    unsigned calls{}, alternatives{};
    const Probe both{true, true, calls, alternatives};
    require(Selection{both}.matches({}) && !calls && !alternatives, "unmarked application probed a GPU");
    Selection automatic{both};
    require(automatic.choose(true) == Target::sm75 && automatic.choose(true) == Target::sm75 && calls == 1 &&
                !alternatives,
            "redundant ordinary probe");
    require(automatic.choose(false) == Target::xe_lp && automatic.choose(false) == Target::xe_lp &&
                calls == 1 && alternatives == 1,
            "extended graph missed its compatible adapter");
    const auto stored = automatic.selected;
    require(Selection{both}.matches(stored), "rejected unchanged device plan");
    const Probe first{true, false, calls, alternatives};
    require(!Selection{first}.matches(stored), "secondary device removal overlooked");
    calls = alternatives = 0;
    require(Selection{first}.matches({Target::unused, Target::cpu}) && !calls && alternatives == 1,
            "early probe for programs which cannot run on Turing");
    calls = alternatives = 0;
    const Probe second{false, true, calls, alternatives};
    Selection shared{second};
    require(shared.choose(false) == Target::xe_lp && shared.choose(true) == Target::xe_lp && calls == 1 &&
                alternatives == 1,
            "duplicate adapter query");
    require(!Targets{Target::sm75, Target::sm75}.valid() && !Targets{Target::cpu, Target::xe_lp}.valid() &&
                !Targets{Target::xe_lp, Target::cpu}.valid() && !Targets{static_cast<Target>(22), {}}.valid(),
            "accepted inconsistent device selection");
}

void placement() {
    using namespace hap::device;
    Image image{};
    image.magic = format;
    image.target = Target::sm75;
    image.lane = Lane::byte;
    image.arity = 2;
    image.work = {3, 5, 3, 32};
    const Batch rows{262144, 2, HostLoop::primitive};
    const auto cold = estimate(image, rows, State::cold, {});
    const auto warm = estimate(image, rows, State::resident, {});
    require(!cold.submit() && warm.submit() && cold.setup > 0 && !warm.setup,
            "context or module initialization omitted");
    require(!estimate(image, rows, State::unavailable, {100000, 1}).submit(),
            "history enabled an absent device");
    require(!estimate(image, {1, 2, rows.host}, State::resident, {100000, 1}).submit(),
            "submitted a single cell");
    const auto copy = estimate(image, {staging_bytes + 1, 2, rows.host}, State::resident, {});
    const auto broadcast = estimate(image, {staging_bytes + 1, 1, rows.host}, State::resident, {});
    require(copy.chunks == 2 && broadcast.chunks == 2 && copy.bytes == 3 * (staging_bytes + 1) &&
                copy.bytes - broadcast.bytes == staging_bytes && copy.gpu > broadcast.gpu,
            "transfer accounting lost a tail, broadcast or output");

    // Same compiler, graph, shape and adapter. The bottleneck moves.
    const auto yes = estimate(image, rows, State::resident, {15, 2});
    const auto no = estimate(image, rows, State::resident, {2, 15});
    require(yes.submit() && !no.submit() && !estimate(image, rows, State::resident, {11, 10}).submit(),
            "insensitive to measured rates or uncertainty");
    require(!estimate(image, rows, State::resident, {15, 2, 0, 3}).submit(), "ignored recent contention");
    require(estimate(image, rows, State::cold, {15, 2, cold.setup}).submit() &&
                !estimate(image, rows, State::cold, {2, 15, cold.setup}).submit(),
            "setup credit paid for a losing warm path");
    require(no.reason == Decision::cpu && cold.reason == Decision::setup &&
                estimate(image, rows, State::resident, {11, 10}).reason == Decision::margin &&
                estimate(image, {1, 2, rows.host}, State::resident, {100000, 1}).reason == Decision::small,
            "ambiguous placement diagnostics");

    // A profitable map can still lose if it has to wait for the same
    // session. Independent adapters have independent queues.
    Backlog discrete, integrated;
    auto first = estimate(image, rows, State::cold, {15, 2, cold.setup});
    {
        Reservation active;
        require(active.claim(discrete, first) && first.queued == 0, "could not reserve an idle adapter");
        auto second = yes;
        Reservation next;
        require(!next.claim(discrete, second) && second.queued >= cold.setup &&
                    second.reason == Decision::queue,
                "another caller's initialization cost was ignored");
        auto other = yes;
        require(next.claim(integrated, other) && other.queued == 0, "pressure leaked between adapters");
        auto large = estimate(image, rows, State::resident, {2000, 2});
        Reservation concurrent;
        require(concurrent.claim(discrete, large) && large.queued == second.queued,
                "an inexpensive wait prevented profitable device work");
    }
    auto after = yes;
    Reservation recovered;
    require(recovered.claim(discrete, after) && !after.queued, "stale queue reservation");
    History delayed;
    observe(delayed, rows, yes, State::resident, true, 17.0 * rows.count, 15.0 * rows.count);
    require(delayed.cooldown && delayed.gpu == 2,
            "time waiting on this process was counted as permanent device work");

    // A comparable transfer can change the placement of a new equation.
    // Warm whole-call measurements for this exact equation have priority.
    Traffic link;
    const History host{2 * warm.gpu / rows.count};
    require(estimate(image, rows, State::resident, host).submit(), "transfer baseline");
    link.observe(3 * warm.commands, warm.commands);
    require(!estimate(image, rows, State::resident, host, link).submit(), "ignored a slow transfer");
    require(estimate(image, rows, State::resident, {host.cpu, warm.gpu / rows.count}, link).submit(),
            "a transfer estimate replaced a more specific measurement");
    for (unsigned i = 0; i < 16; ++i)
        link.advance();
    require(estimate(image, rows, State::resident, host, link).submit(), "stale transfer sample");

    History h;
    observe(h, rows, cold, State::cold, true, cold.setup + cold.gpu);
    require(!h.gpu && !h.cooldown, "charged initialization against a warm call");
    observe(h, rows, warm, State::resident, true, warm.cpu * 2);
    require(h.gpu && h.cooldown, "ignored device contention");
    for (unsigned i = 0; i < 16; ++i) {
        require(!estimate(image, rows, State::resident, h).submit(), "retried without fresh CPU samples");
        observe(h, rows, warm, State::resident, false, warm.cpu);
    }
    require(!h.gpu && h.cpu && estimate(image, rows, State::resident, h).submit(),
            "did not reconsider the accelerated path");
    History series;
    for (unsigned i = 0; i < 8; ++i)
        observe(series, rows, cold, State::cold, false, cold.setup / 3);
    require(estimate(image, rows, State::cold, series).submit(),
            "setup credit ignored a repeated opportunity");
    // An isolated scheduling pause cannot fund a cold context. Two
    // successive observations do register a sustained host slowdown.
    const Batch simd{rows.count, rows.vectors, HostLoop::fused};
    History pause;
    auto baseline = estimate(image, simd, State::cold, pause);
    require(!baseline.submit() && baseline.cpu < baseline.gpu, "expected a transfer-bound map");
    observe(pause, simd, baseline, State::cold, false, 4 * baseline.setup);
    auto next = estimate(image, simd, State::cold, pause);
    require(!next.submit() && !pause.saved && next.cpu == baseline.cpu, "charged an isolated pause");
    observe(pause, simd, next, State::cold, false, 4 * baseline.setup);
    require(estimate(image, simd, State::cold, pause).submit(), "sustained host slowdown ignored");
    observe(pause, simd, next, State::cold, false, baseline.cpu);
    require(!pause.saved && !estimate(image, simd, State::cold, pause).submit(),
            "a temporary slowdown paid for future setup");

    History near{3, 2};
    for (unsigned i = 0; i < refresh_after; ++i) {
        const auto price = estimate(image, rows, State::resident, near);
        require(price.submit(), "premature CPU recheck");
        observe(near, rows, price, State::resident, true, 2.0 * rows.count);
    }
    const auto retry = estimate(image, rows, State::resident, near);
    require(!retry.submit() && retry.reason == Decision::refresh, "stale CPU estimate");
    auto far = near;
    far.cpu = 10;
    require(estimate(image, rows, State::resident, far).submit(), "rechecked an expensive CPU path");
    observe(near, rows, retry, State::resident, false, 1.0 * rows.count);
    require(!near.warm && near.cpu == 1 &&
                estimate(image, rows, State::resident, near).reason == Decision::cpu,
            "CPU recovery ignored");
    image.target = Target::xe_lp;
    image.lane = Lane::integer;
    const auto exact = estimate(image, rows, State::resident, {});
    image.lane = Lane::word;
    const auto word = estimate(image, rows, State::resident, {});
    require(exact.gpu > word.gpu && exact.chunks == 1, "packing or lane width missing from placement");
    image.target = Target::cpu;
    require(!estimate(image, rows, State::resident, {100000, 1}).submit(), "CPU target offloaded");
}

void entry_limits() {
    using hap::device::turing::Layout;
    constexpr Layout single{1}, pair{2}, four{4};
    static_assert(single.arguments() == 3 && single.offset(3) == 20 && single.bytes(2) == 4);
    static_assert(pair.arguments() == 6 && pair.offset(6) == 36 && pair.bytes(2) == 8);
    static_assert(four.arguments() == 10 && four.offset(10) == 60 && four.offset(5) == 40);
    static_assert(!Layout{0}.accepts(10) && !Layout{5}.accepts(16));
    static_assert(!four.accepts(13) && four.accepts(14) && !four.accepts(15));
    auto reject = [](const auto& action) {
        try {
            action();
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("invalid kernel metadata accepted by module writer");
    };
    const Map m{Lane::i32, {{Op::multiply, r, r}}};
    auto code = nvidia::turing(m);
    code.registers = 15;
    reject([&] { (void)nvidia::cubin(code); });
    code.registers = 10;
    code.arity = 5;
    reject([&] { (void)nvidia::cubin(code); });
    code.arity = 1;
    code.exit = code.early_exit;
    reject([&] { (void)nvidia::cubin(code); });
    const auto eu = intel::xe_lp(m);
    reject([&] { (void)intel::zebin(eu, 9); });
    reject([&] { (void)intel::zebin(eu, 0); });
    reject([&] { (void)intel::zebin({}, 1); });
}

void native_images() {
    for (Value n = 1; n <= hap::device::max_inputs; ++n) {
        Map m{Lane::i32, {}, n};
        if (n == 1)
            m.steps.push_back({Op::add, r, constant, 5});
        Value prior = r;
        for (Value j = 1; j < n; ++j) {
            m.steps.push_back({Op::reverse_subtract, prior, j});
            prior = static_cast<Value>(out + j - 1);
        }
        require(valid(m), "legal region rejected");
        const auto eu = intel::xe_lp(m);
        const auto binary = intel::zebin(eu, n);
        require(eu.size() % 64 == 0 && binary.size() < 65536 && binary == intel::zebin(intel::xe_lp(m), n),
                "bad native Xe module");
        if (n > nvidia::max_sources) {
            require(!nvidia::supports(m), "exceeded Turing input limit");
            bool rejected = false;
            try {
                (void)nvidia::turing(m);
            } catch (const std::logic_error&) {
                rejected = true;
            }
            require(rejected, "unsafe Turing load schedule emitted");
            continue;
        }
        require(nvidia::supports(m), "legal Turing schedule rejected");
        const auto code = nvidia::turing(m);
        const auto image = nvidia::cubin(code);
        require(code.arity == n && code.registers <= nvidia::register_limit && code.early_exit == 5 * 16 &&
                    code.exit < code.text.size() && code.text.size() % 128 == 0 && image.size() < 65536 &&
                    image == nvidia::cubin(nvidia::turing(m)),
                "invalid Turing module");
    }

    // One source, many independent results alive at the same time.
    // The target must decline rather than spill into an unqualified register.
    Map wide{Lane::word, {}};
    for (uint32_t i = 0; i < 10; ++i)
        wide.steps.push_back({Op::bit_and, r, constant, i + 1});
    Value prior = out;
    for (Value j = 1; j < 10; ++j) {
        wide.steps.push_back({Op::bit_xor, prior, static_cast<Value>(out + j)});
        prior = static_cast<Value>(out + wide.steps.size() - 1);
    }
    require(valid(wide) && !nvidia::supports(wide), "unchecked register pressure");
}
} // namespace

int main() {
    try {
        graphs();
        ranges();
        simplification();
        composition();
        targets();
        placement();
        entry_limits();
        native_images();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
}
