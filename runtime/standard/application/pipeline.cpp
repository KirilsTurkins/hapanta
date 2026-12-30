#include "core/columns.hpp"
#include "standard/data/codec.hpp"
#include "standard/data/providers.hpp"
#include "standard/system/streams.hpp"

#include <deque>
#include <future>
#include <span>
#include <thread>

namespace hap::rt::lib {
namespace {
struct Stage {
    std::string name;
    V function;
};
struct Failure {
    std::string reason;
    size_t position;
    V detail;
};
struct StopReading {};
struct Batch {
    size_t position;
    V rows;
    std::optional<Failure> error;
};
bool within(const V& value, size_t budget) {
    // Limit both cell count and the canonical byte representation. The
    // serialized form catches nested values and arbitrary precision numbers.
    if (value.size() > budget / sizeof(V))
        return false;
    try {
        return pack(value).size() / 2 <= budget;
    } catch (const std::invalid_argument&) {
        return false;
    }
}
struct Plan {
    std::vector<Stage> stages;
    V source, consumer, start, feed, finish;
    Strings columns;
    size_t width, batch = 0, slot;
    explicit Plan(const V& options)
        : source(field(options, "source")), consumer(field(options, "consume")),
          width(count(field(options, "limit"))) {
        const auto budget = count(field(options, "bytes"));
        // Keep resource bounds local to the scheduler even for a malformed plan.
        require(width >= 1 && width <= 64 && budget >= 4096 && budget <= (1ULL << 30),
                "invalid pipeline budget");
        width = std::min<size_t>(width, std::max(1u, std::thread::hardware_concurrency()));
        slot = budget / (width * 2 + 3);
        for (auto& stage : items(field(options, "stages")))
            stages.push_back({string(field(stage, "name")), field(stage, "apply")});
        const auto decoder = field(options, "decoder");
        if (has(decoder, "columns")) {
            start = field(decoder, "start");
            feed = field(decoder, "feed");
            finish = field(decoder, "finish");
            batch = count(field(decoder, "batch"));
            columns = field(decoder, "columns").get<Strings>();
            require(batch && batch <= 65536 && !columns.empty() && columns.size() <= 1024,
                    "invalid decoder bounds");
        }
    }
    Batch process(Batch current, Site site) const {
        auto n = current.rows.size();
        for (auto& stage : stages) {
            if (context.stop.stop_requested())
                throw Cancelled{};
            try {
                context.poll();
                auto result = apply(stage.function, current.rows, site);
                if (has(result, "interrupted")) {
                    auto error = field(result, "interrupted");
                    auto offset = count(field(error, "offset"));
                    require(offset < n, "stage rejection outside its batch");
                    throw Failure{string(field(error, "reason")), current.position + offset,
                                  field(error, "detail")};
                }
                auto value = field(result, "batch");
                if (!within(value, slot))
                    throw Failure{"limit", current.position, text(stage.name)};
                current.rows = std::move(value);
            } catch (Failure& e) {
                current.error = std::move(e);
                break;
            } catch (const Cancelled&) {
                throw;
            } catch (...) {
                current.error = Failure{"stageFault", current.position, text(stage.name)};
                break;
            }
        }
        return current;
    }
};
struct Import {
    Plan plan;
    Site site;
    size_t read = 0, committed = 0, pulled = 0;
    size_t pending_bytes = 0;
    std::vector<Strings> pending;
    std::deque<std::future<Batch>> flights;
    std::stop_source stop;
    std::optional<Failure> failure;
    Import(const V& options, Site location) : plan(options), site(location), pending(plan.columns.size()) {}
    void consume() {
        auto task = std::move(flights.front());
        flights.pop_front();
        auto batch = task.get();
        if (batch.error) {
            failure = std::move(batch.error);
            throw StopReading{};
        }
        context.poll();
        auto n = batch.rows.size();
        auto message = record({{"position", natural(batch.position)},
                               {"rows", std::move(batch.rows)},
                               {"next", natural(batch.position + n)}});
        V answer;
        try {
            answer = run(plan.consumer, message, site);
        } catch (const Cancelled&) {
            throw;
        } catch (...) {
            failure = Failure{"consumerFault", batch.position, unit()};
            throw StopReading{};
        }
        if (has(answer, "declined")) {
            failure = Failure{"consumer", batch.position, field(answer, "declined")};
            throw StopReading{};
        }
        committed += n;
    }
    void submit(V rows, size_t pos) {
        vector_data(rows);
        if (!rows.size())
            throw Failure{"emptyBatch", pos, unit()};
        if (!within(rows, plan.slot))
            throw Failure{"limit", pos, text("batch")};
        auto local = context;
        local.stop = stop.get_token();
        local.ready = {};
        ++local.nested;
        auto policy = (plan.width == 1 || plan.stages.empty()) ? std::launch::deferred : std::launch::async;
        flights.push_back(std::async(policy, [this, local, pos, rows = std::move(rows)]() mutable {
            Enter child(local);
            Scope frame;
            return plan.process({pos, std::move(rows), {}}, site);
        }));
        if (flights.size() == plan.width)
            consume();
    }
    void flush() {
        if (pending.empty() || pending.front().empty())
            return;
        const auto count = pending.front().size();
        Fields columns;
        for (size_t i = 0; i < pending.size(); ++i) {
            columns.emplace(plan.columns[i], stored(Kind::text, std::move(pending[i]), vector_shape(count)));
            pending[i].clear();
        }
        pending_bytes = 0;
        submit(column_records(std::move(columns)), read - count);
    }
    void accept(std::span<const std::string> row, size_t offset) {
        context.poll();
        if (row.size() != plan.columns.size())
            throw Failure{"columns", read, natural(offset)};
        for (size_t i = 0; i < row.size(); ++i) {
            // Keep the original per-record budget independent of layout.
            pending_bytes += sizeof(V) + sizeof(std::string) + row[i].size() + plan.columns[i].size();
            if (pending_bytes > plan.slot)
                throw Failure{"limit", read, natural(offset)};
            pending[i].push_back(row[i]);
        }
        ++read;
        if (pending.front().size() == plan.batch)
            flush();
    }
    void decoded(const V& reply) {
        if (has(reply, "rows")) {
            auto rows = field(reply, "rows");
            auto starts = field(reply, "positions");
            require(!rows.form && rows.kind == Kind::text && rows.shape.size() == 2 && !starts.form &&
                        starts.kind == Kind::integer && starts.shape.size() == 1 &&
                        starts.size() == rows.shape.front().length,
                    "invalid decoder output");
            const auto width = rows.shape.back().length;
            auto entries = std::span<const std::string>(rows.get<Strings>());
            for (size_t i = 0; i < starts.size(); ++i)
                accept(entries.subspan(i * width, width), count(cell(starts, i)));
        }
        // A terminal decoder error can follow a confirmed prefix.
        for (auto name : {"limit", "malformed"})
            if (has(reply, name))
                throw Failure{name, read, tag(name, field(reply, name))};
        require(has(reply, "rows"), "decoder returned no rows");
    }
    V decode(V state, const V& chunk) {
        auto data = octet_view(chunk);
        if (!data.size() || data.size() > plan.slot)
            throw Failure{"limit", read, text("chunk")};
        pulled += data.size();
        // Empty records can expand a single byte into a complete result
        // cell. Limit each decoder call even if the source is one large item.
        const auto window = std::max<size_t>(1, plan.slot / (sizeof(Exact) + sizeof(std::string)));
        for (size_t i = 0; i < data.size(); i += window) {
            context.poll();
            Scope frame;
            auto input = window >= data.size() ? chunk : bytes(data.substr(i, window));
            auto reply = apply(plan.feed, state, input, site);
            decoded(reply);
            state = field(reply, "state");
        }
        return state;
    }
    void input() {
        V state;
        if (plan.batch)
            state = apply(plan.start, natural(plan.slot), site);
        for (;;) {
            Scope frame;
            auto next = pull(plan.source, site);
            if (has(next, "readFailed"))
                throw Failure{"readFailed", read, field(next, "readFailed")};
            auto done = has(next, "end");
            if (plan.batch) {
                if (done)
                    decoded(apply(plan.finish, state, site));
                else
                    state = decode(std::move(state), field(next, "item"));
            } else if (!done) {
                auto rows = field(next, "item");
                auto pos = read;
                read += rows.size();
                submit(std::move(rows), pos);
            }
            if (done)
                break;
        }
        flush();
    }
    V run_all() {
        std::stop_callback parent(context.stop, [&] { stop.request_stop(); });
        try {
            try {
                input();
            } catch (Failure& issue) {
                failure = std::move(issue);
            }
            while (!flights.empty())
                consume();
        } catch (const StopReading&) {
            // The first failed batch in input order takes precedence over
            // an error from a later read or speculative transform.
        } catch (const Cancelled&) {
            failure = Failure{"cancelled", committed, unit()};
        } catch (...) {
            failure = Failure{"fault", committed, unit()};
        }
        stop.request_stop();
        for (auto& f : flights) {
            if (f.wait_for(std::chrono::seconds(0)) != std::future_status::deferred)
                f.wait();
        }
        Fields report{{"committed", natural(committed)}, {"read", natural(read)}, {"bytes", natural(pulled)}};
        if (!failure)
            return tag("complete", record(std::move(report)));
        report.emplace("reason", text(failure->reason));
        report.emplace("position", natural(failure->position));
        report.emplace("detail", std::move(failure->detail));
        return tag("interrupted", record(std::move(report)));
    }
};
} // namespace
HAP_STD(pipeline,Schedule) {
    return Import(b, site).run_all();
}
} // namespace hap::rt::lib
