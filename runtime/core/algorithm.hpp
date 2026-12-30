#pragma once

#include "core/value.hpp"
#include "common/record_columns.hpp"
#include "common/byte_shape.hpp"
#include "common/value_space.hpp"
#include "common/request_entry.hpp"

#include <functional>

namespace hap::device {
struct Image;
class Trial;
} // namespace hap::device

namespace hap::rt {
using Native = P (*)(P env, P left, P right, Site site);
using Map = void (HAPANTA_CALL *)(const void*, const void*, void*, size_t);
using PartitionMap = void (HAPANTA_CALL *)(const void*, const void*, void*, size_t, size_t);
using Checked = uint64_t (HAPANTA_CALL *)(const void*, const void*, void*, size_t);
using CountLoop = uint64_t (HAPANTA_CALL *)(const void* seed, uint64_t first, void* result, uint64_t stop);
using Matrix = void (HAPANTA_CALL *)(const void*, const void*, void*, const size_t*);
struct ByteCells {
    ByteKernel kernel{};
    uint64_t dimensions{};
    bool accepts(const V&) const;
    V run(const V&) const;
};
enum class Family { map, sum, matrix, window, tree };
struct ColumnKernel;
struct WordMap;
struct PreparedIndex;
struct IntegerSlot;
using ScalarMethod = const char*;
bool run_scalar(ScalarMethod, P left, P right, IntegerSlot& answer);
namespace transient {
struct Captures;
}
struct Rule {
    Native body{};
    transient::Method value_method{};
    std::shared_ptr<const transient::Captures> captures;
    ScalarMethod scalar_method{};
    V env;
    V left, right, returns;
    bool dyad{}, lcell{}, rcell{}, effect{}, residual{}, literal{}, lform{}, rform{};
    Site declaration{};
    Map kernel{};
    const device::Image* device{};
    CountLoop counter{};
    ByteCells bytes;
    ColumnPlan columns;
    std::shared_ptr<const ColumnKernel> column_kernel;
    std::shared_ptr<const WordMap> words;
    std::shared_ptr<PreparedIndex> index;
    bool broadcast = false;
    transient::RequestEntry request_entry = transient::RequestEntry::general;
    Family family{};
    bool guarded{};      // an empty frame or form must consult the original equation
    bool replay_first{}; // leading exceptional cells use the complete scalar equation
    unsigned width{};
    std::vector<std::string> sites;
};
V device_map(const Rule&, P, P, device::Trial&) noexcept;
V apply_columns(const Rule& rule, P a, P b, Site site);
V countdown(const Rule& rule, const V& seed, const V& n, Site site);
// Request callbacks inside a replayable write may only use the
// transaction and its own borrowed cursors. Check at performance time,
// including for descriptions constructed before entering the callback.
struct ExternalEffect : Fault {
    ExternalEffect() : Fault("external effect inside an atomic write") {}
};
inline thread_local Resource write_scope;
inline void check_effect(const Resource& resource = {}) {
    if (write_scope && resource != write_scope)
        throw ExternalEffect{};
}
using Operation = std::function<V(P, P, Site)>;
struct TextCases;
struct LiteralIndex;
struct Callable {
    std::vector<Rule> rules;
    Operation operation;
    std::function<void(Site)> prepare;
    bool request = false;
    std::shared_ptr<TextCases> cases;
    const LiteralIndex* literals = nullptr;
};
V callable(Operation, bool request = false);
V invoke(const V& fn, P left, P right, Site site);
V perform(const V& request, Site site);
V map_cells(const V& left, const V& right, P a, P b, Operation fn, Site site);
V each(const V& fn, P a, P b, Site site);
V map_rank(const V& fn, P a, P b, size_t ra, size_t rb, Site site);
void execute_kernel(const Rule&, P a, P b, V& out, size_t count, Site site);
V run_kernel(const Rule& rule, P a, P b, const Shape& frame, Site site);
} // namespace hap::rt
