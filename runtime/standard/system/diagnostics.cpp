#include "standard/security/grant.hpp"
#include "standard/system/diagnostic_line.hpp"
#include "standard/data/exports.hpp"
#include "standard/data/providers.hpp"
#include "common/json_quote.hpp"
#include "standard/security/security.hpp"

#include <iostream>
#include <set>
#include <sstream>

namespace hap::rt::lib {
namespace {
struct Logger final : Opaque {};
struct Meter final : Opaque {
    std::mutex guard;
    struct Series {
        std::string kind, unit;
        std::set<std::string> keys;
        std::set<std::vector<std::string>> combinations;
    };
    std::map<std::string, Series> series;
};
struct Tracer final : Opaque {
    std::atomic<size_t> drops = 0;
};
V publish(const V& meter, const V& sample) {
    auto m = handle<Meter>(meter);
    auto name = string(field(sample, "metric")), units = string(field(sample, "unit"));
    auto kind = string(field(sample, "kind"));
    auto labels = field(sample, "labels");
    std::set<std::string> keys;
    if (labels.kind != Kind::unit)
        for (auto& pair : labels.get<Fields>())
            keys.insert(pair.first);
    std::vector<std::string> attributes;
    attributes.reserve(keys.size());
    for (const auto& key : keys)
        attributes.push_back(string(field(labels, key)));
    {
        std::lock_guard lock(m->guard);
        if (m->series.size() >= 256 && !m->series.contains(name))
            return outcome("rejected");
        auto& current = m->series.try_emplace(name, Meter::Series{kind, units, keys, {}}).first->second;
        if (kind != current.kind || units != current.unit || keys != current.keys ||
            (current.combinations.size() >= 256 && !current.combinations.contains(attributes)))
            return outcome("rejected");
        current.combinations.insert(std::move(attributes));
    }
    auto line = field(sample, "bytes");
    return outcome(diagnostic_line(octet_view(line)) ? "accepted" : "unavailable");
}
} // namespace
HAP_GRANT(logger) {
    bare(value);
    return resource(std::make_shared<Logger>());
}
HAP_GRANT(meter) {
    bare(value);
    return resource(std::make_shared<Meter>());
}
HAP_GRANT(tracer) {
    bare(value);
    return resource(std::make_shared<Tracer>());
}
HAP_STD(log,Emit) {
    (void)handle<Logger>(a);
    return outcome(diagnostic_line(octet_view(b)) ? "accepted" : "unavailable");
}
HAP_STD(metric,Publish) {
    return publish(a, b);
}
HAP_STD(trace,WithSpan) {
    auto tracer = handle<Tracer>(a);
    auto parent = field(b, "parent");
    auto name = string(field(b, "name"));
    bool root = parent.kind == Kind::unit;
    auto child = record({{"trace", root ? text(random_hex(16)) : field(parent, "trace")},
                         {"span", text(random_hex(8))},
                         {"flags", root ? text("01") : field(parent, "flags")}});
    auto start = Monotonic::now();
    auto finish = [&](const char* status) noexcept {
        try {
            auto elapsed =
                std::chrono::duration_cast<std::chrono::nanoseconds>(Monotonic::now() - start).count();
            // On cancellation the application evaluator cannot run. Serialize
            // only the fixed span completion record in this cleanup path.
            std::ostringstream line;
            line.imbue(std::locale::classic());
            line << "{\"name\":";
            quote_json(line, name);
            line << ",\"nanoseconds\":" << elapsed << ",\"outcome\":\"" << status
                 << "\",\"span\":{\"flags\":";
            quote_json(line, string(field(child, "flags")));
            line << ",\"span\":";
            quote_json(line, string(field(child, "span")));
            line << ",\"trace\":";
            quote_json(line, string(field(child, "trace")));
            line << "}}";
            if (!diagnostic_line(line.str()))
                ++tracer->drops;
        } catch (...) {
            ++tracer->drops;
        }
    };
    try {
        auto reply = run(field(b, "run"), child, site);
        finish("finished");
        return reply;
    } catch (const Cancelled&) {
        finish("cancelled");
        throw;
    } catch (...) {
        finish("fault");
        throw;
    }
}
} // namespace hap::rt::lib
