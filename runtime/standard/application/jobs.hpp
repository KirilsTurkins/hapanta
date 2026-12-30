#pragma once
#include "standard/storage/schema.hpp"
#include "standard/application/lifecycle.hpp"

namespace hap::rt::lib::jobs {
struct Task {
    std::string name, identity;
    int64_t version;
    V form, run;
    explicit Task(const V& data);
    bool accepts(const V& value) const;
};
struct Job {
    std::string id, name, identity;
    int64_t version, attempt, fence;
    V payload, key;
};
int64_t now();
V submit(db::Engine& e, const Task& task, const V& key, const V& payload, bool scheduled = false);
std::optional<Job> claim(const V& queue, int64_t lease);
bool renew(const V& queue, const Job& job, int64_t lease);
bool finish(const V& queue, const Job& job, const std::string& state, int64_t delay,
            const std::string& reason);
} // namespace hap::rt::lib::jobs
