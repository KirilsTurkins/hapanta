#include "storage/volume.hpp"
#include "storage/format.hpp"
#include "storage/file.hpp"

#include <thread>

namespace hap::rt::lib::db::local {
namespace {
constexpr std::string_view magic = "Hapanta Data 1\r\n";
constexpr size_t page = 4096, origin = 2 * page;
constexpr uint64_t lock_at = io::limit;
using io::block;
using io::flush;
using io::write;
struct Head {
    uint64_t generation = 0, end = origin;
    std::string tail = digest(magic);
    bool operator==(const Head&) const = default;
    std::string encode() const {
        Output out;
        out.append(magic);
        out.u64(generation);
        out.u64(end);
        out.append(tail);
        out.append(digest(out.data));
        out.data.resize(page);
        return std::move(out.data);
    }
    static std::optional<Head> decode(std::string_view data) {
        Input input{data};
        if (input.take(magic.size()) != magic)
            return {};
        Head head{input.u64(), input.u64(), std::string(input.take(64))};
        auto hash = digest(data.substr(0, input.pos));
        if (input.take(64) != hash || head.end < origin || head.end >= lock_at)
            return {};
        return head;
    }
};
Head latest(io::Handle file) {
    const auto size = io::length(file);
    check(size >= origin, "invalidVolume");
    auto data = block(file, 0, origin);
    auto a = Head::decode(std::string_view(data).substr(0, page));
    auto b = Head::decode(std::string_view(data).substr(page));
    check(a || b, "invalidVolume");
    if (a && b) {
        check((a->generation == 0 && *a == *b) || (a->generation == b->generation + 1 && a->end > b->end) ||
                  (b->generation == a->generation + 1 && b->end > a->end),
              "integrityFailed");
    }
    auto& head = !a || (b && b->generation > a->generation) ? *b : *a;
    check(head.end <= size, "integrityFailed");
    return head;
}
// A snapshot is an independently replayable volume. Only publish its
// two headers after all frames are on disk. A stopped backup leaves no
// partially valid database at the requested destination.
class SnapshotWriter {
    io::Snapshot file;
    Head prior, head;
    Output frame;
    void seal() {
        if (frame.data.empty())
            return;
        Output size;
        size.u64(frame.data.size());
        Head next{head.generation + 1, head.end + 8 + frame.data.size() + 64, digest(frame.data)};
        check(next.end < lock_at, "limit");
        write(file.value, head.end, size.data);
        write(file.value, head.end + 8, frame.data);
        write(file.value, next.end - 64, next.tail);
        prior = std::move(head);
        head = std::move(next);
        frame.data.clear();
    }

  public:
    explicit SnapshotWriter(const std::string& path) : file(path) {}
    void append(const Change& change) {
        if (frame.data.size() >= (4u << 20))
            seal();
        if (frame.data.empty()) {
            frame.u64(head.generation + 1);
            frame.append(head.tail);
        }
        frame.edit(change, head.end + 8);
    }
    void finish() {
        seal();
        flush(file.value);
        context.poll();
        auto first = head.generation % 2 ? prior.encode() + head.encode() : head.encode() + prior.encode();
        write(file.value, 0, first);
        file.publish();
    }
};

struct LocalVolume final : Volume {
    io::Database file;
    Head seen;
    bool locked = false;
    bool writable = false;

    LocalVolume(const std::string& path, bool create) : file(path, create) {
        if (file.fresh) {
            lock(true);
            auto first = seen.encode();
            write(file.value, 0, first + first);
            flush(file.value);
            file.initialize();
            unlock();
        }
    }
    ~LocalVolume() override {
        unlock();
    }
    void lock(bool exclusive) {
        using namespace std::chrono;
        check(file && !locked, "busy");
        auto until = std::min(context.deadline, Monotonic::now() + seconds(2));
        for (;;) {
            context.poll();
            if (file.acquire(exclusive))
                break;
            check(Monotonic::now() < until, "busy");
            std::this_thread::sleep_for(milliseconds(2));
        }
        locked = true;
        writable = exclusive;
    }
    void unlock() noexcept override {
        if (locked)
            file.release();
        locked = false;
        writable = false;
    }
    void refresh(Catalog* catalog, Head& at, const Head& target) {
        check(at.generation <= target.generation && at.end <= target.end, "integrityFailed");
        while (at.end < target.end) {
            context.poll();
            check(target.end - at.end >= 8 + 72 + 64, "integrityFailed");
            auto prefix = block(file.value, at.end, 8);
            auto n = Input{prefix}.u64();
            check(n > 72 && n <= max_frame && n <= target.end - at.end - 72, "integrityFailed");
            auto body = block(file.value, at.end + 8, n);
            auto tag = block(file.value, at.end + 8 + n, 64);
            check(digest(body) == tag, "integrityFailed");
            Input input{body};
            check(input.u64() == at.generation + 1 && input.take(64) == at.tail, "integrityFailed");
            if (catalog) {
                while (!input.done()) {
                    context.poll();
                    catalog->replay(input.edit(at.end + 8));
                }
            }
            at = Head{at.generation + 1, at.end + 8 + n + 64, std::move(tag)};
        }
        check(at == target, "integrityFailed");
    }
    void acquire(Catalog& destination, bool write_access) override {
        lock(write_access);
        try {
            auto head = latest(file.value);
            refresh(&destination, seen, head);
        } catch (...) {
            // A partial replay must never become visible, even if the
            // operation was cancelled while loading a single transaction.
            destination.tables.clear();
            seen = {};
            unlock();
            throw;
        }
    }
    std::shared_ptr<const Row> read(const Entry& row) override {
        check(locked && row.length <= max_row, "integrityFailed");
        auto bytes = block(file.value, row.address, row.length);
        Input cursor{bytes};
        auto values = std::make_shared<Row>(cursor.row());
        check(cursor.done(), "integrityFailed");
        return values;
    }
    void publish(const std::vector<Change>& changes) override {
        check(locked && writable && !changes.empty(), "denied");
        Output body;
        body.u64(seen.generation + 1);
        body.append(seen.tail);
        for (auto& op : changes) {
            context.poll();
            body.edit(op, seen.end + 8);
        }
        Head next{seen.generation + 1, seen.end + 8 + body.data.size() + 64, digest(body.data)};
        check(next.end < lock_at, "limit");
        Output prefix;
        prefix.u64(body.data.size());
        auto metadata = next.encode();
        context.poll();
        // The commit point is the new header. An incomplete frame beyond
        // the prior header is unreachable and will be overwritten.
        write(file.value, seen.end, prefix.data);
        write(file.value, seen.end + 8, body.data);
        write(file.value, next.end - 64, next.tail);
        flush(file.value);
        try {
            write(file.value, (next.generation % 2) * page, metadata);
            flush(file.value);
        } catch (const Error&) {
            throw Error("indeterminate");
        }
        seen = std::move(next);
        for (auto& change : changes)
            if (change.entry)
                change.entry->data.reset();
    }
    void verify() override {
        check(locked, "denied");
        Head previous;
        refresh(nullptr, previous, seen);
    }
    void backup(const Catalog& state, const std::string& destination) override {
        verify();
        SnapshotWriter writer(destination);
        state.snapshot([&](const Change& change) { writer.append(change); });
        writer.finish();
    }
};
} // namespace
std::unique_ptr<Volume> open_volume(const std::string& path, bool create) {
    return std::make_unique<LocalVolume>(path, create);
}
} // namespace hap::rt::lib::db::local
