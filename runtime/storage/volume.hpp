#pragma once
#include "storage/catalog.hpp"

namespace hap::rt::lib::db::local {
// A single writer publishes a new immutable transaction at the end of
// the file. Readers hold a shared snapshot lock until their cursor closes.
struct Volume {
    virtual ~Volume() = default;
    virtual void acquire(Catalog& destination, bool write) = 0;
    virtual void unlock() noexcept = 0;
    virtual std::shared_ptr<const Row> read(const Entry& row) = 0;
    virtual void publish(const std::vector<Change>& changes) = 0;
    virtual void verify() = 0;
    virtual void backup(const Catalog& state, const std::string& destination) = 0;
};
std::unique_ptr<Volume> open_volume(const std::string& path, bool create);
} // namespace hap::rt::lib::db::local
