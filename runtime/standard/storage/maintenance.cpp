#include "standard/storage/schema.hpp"
#include "standard/data/exports.hpp"
#include "standard/data/providers.hpp"
#include "standard/security/grant.hpp"
#include "storage/file.hpp"
#ifdef _WIN32
#include <bcrypt.h>
#else
#include <hapanta/detail/sha2.hpp>
#endif
#include <filesystem>

namespace hap::rt::lib::db {
namespace {
struct Plan final : Opaque {
    std::shared_ptr<Pool> pool;
    std::shared_ptr<Schema> schema;
    History from;
    std::string checksum;
    V details;
};
bool missing(const std::string& path) {
    if (path == ":memory:" || path.starts_with("pg:"))
        return false;
#ifdef _WIN32
    auto attr = GetFileAttributesW(wide(path).c_str());
    return attr == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND;
#else
    struct stat status{};
    return path.find('\0') == path.npos && ::lstat(path.c_str(), &status) < 0 && errno == ENOENT;
#endif
}
std::shared_ptr<Port> operator_port(const V& arg, Role role) {
    auto p = handle<Port>(arg);
    if (p->role != role)
        throw Error("denied");
    return p;
}
V plan(const V& admin, const V& schema) {
    auto port = operator_port(admin, Role::migration);
    auto pending = std::make_shared<Plan>();
    pending->pool = port->pool;
    pending->schema = std::make_shared<Schema>(schema);
    auto& target = *pending->schema;
    Steps steps;
    if (missing(port->pool->address)) {
        steps = changes(nullptr, target, {});
    } else {
        Access access(port);
        auto& e = access.db();
        // Inspect only. Opening a nonexistent local database is reserved for Migrate.
        pending->from = current(e);
        steps = changes(&e, target, pending->from);
    }
    auto& from = pending->from;
    Fields details{{"steps", texts(steps.actions)},
                   {"base", text(from.identity)},
                   {"previous", integer(from.version)},
                   {"version", integer(target.version)},
                   {"identity", text(target.identity)},
                   {"lock", text("exclusive")},
                   {"rollback", text("automatic rollback before commit, restore snapshot after commit")},
                   {"atomic", flag(true)},
                   {"destructive", flag(steps.destructive)}};
    pending->checksum = digest(digest(port->pool->address) + pack(record(details)));
    details.emplace("checksum", text(pending->checksum));
    pending->details = record(details);
    details.emplace("binding", resource(pending));
    return tag("planned", record(std::move(details)));
}
V approve(const V& admin, const V& approval) {
    auto port = operator_port(admin, Role::migration);
    auto data = field(approval, "plan");
    auto pending = handle<Plan>(field(data, "binding"));
    auto fields = data.get<Fields>();
    fields.erase("binding");
    if (pending->pool != port->pool || pending->checksum != string(field(approval, "approve")) ||
        !identical(pending->details, record(std::move(fields))))
        return outcome("unapproved");
    Access access(port, true);
    migrate(access.db(), *pending->schema, pending->from);
    return tag("migrated", integer(pending->schema->version));
}
struct Snapshot final : Opaque {
    std::mutex lock;
    std::string path, pinned;
    explicit Snapshot(std::string config) {
        if (config.starts_with("trusted:")) {
            require(config.size() > 73 && config[72] == ':', "expected trusted:sha256:path");
            pinned = config.substr(8, 64);
            require(pinned.find_first_not_of("0123456789abcdef") == pinned.npos, "invalid snapshot digest");
            config.erase(0, 73);
        }
        require(!config.empty(), "snapshot grant requires a local file");
#ifdef _WIN32
        path = narrow(std::filesystem::absolute(wide(config)).native());
#else
        require(config.find('\0') == config.npos, "invalid snapshot path");
        path = std::filesystem::absolute(config).native();
#endif
    }
};
struct Image final : SnapshotSource {
#ifdef _WIN32
    NativeHandle file;
#else
    posix::Descriptor file;
    using Hash = digest_impl::Digest<digest_impl::Sha2<256>>;
    using Tag = Hash::Output;
    static constexpr size_t chunk = 1 << 16;
    std::vector<Tag> tags;
    size_t cached = SIZE_MAX;
    std::string bytes;
    static digest_impl::Input as_bytes(std::string_view s) {
        return {reinterpret_cast<const uint8_t*>(s.data()), s.size()};
    }
    static Tag tag_of(std::string_view s) {
        Hash h;
        h.update(as_bytes(s));
        return h.finish();
    }
#endif
    std::string checksum;
    explicit Image(const std::string& path)
#ifdef _WIN32
        : file(CreateFileW(wide(path).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                           FILE_FLAG_SEQUENTIAL_SCAN | FILE_FLAG_OPEN_REPARSE_POINT, nullptr)) {
        BY_HANDLE_FILE_INFORMATION info{};
        if (!file || !GetFileInformationByHandle(file.value, &info) ||
            info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))
            throw Error("backupFailed");
        struct Hash {
            BCRYPT_HASH_HANDLE h{};
            ~Hash() {
                if (h)
                    BCryptDestroyHash(h);
            }
        } hash;
        if (BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, &hash.h, nullptr, 0, nullptr, 0, 0) < 0)
            throw Error("unavailable");
        std::vector<unsigned char> data(65536);
        for (;;) {
            DWORD n = 0;
            context.poll();
            if (!ReadFile(file.value, data.data(), static_cast<DWORD>(data.size()), &n, nullptr))
                throw Error("readFailed");
            if (!n)
                break;
            if (BCryptHashData(hash.h, data.data(), n, 0) < 0)
                throw Error("unavailable");
            length += n;
        }
        unsigned char sum[32];
        if (!length || BCryptFinishHash(hash.h, sum, sizeof(sum), 0) < 0)
            throw Error("integrityFailed");
#else
        : file(::open(local::io::path(path).c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK)) {
        struct stat st{};
        if (!file || fstat(file.fd, &st) || !S_ISREG(st.st_mode))
            throw Error("backupFailed");
        if (flock(file.fd, LOCK_SH | LOCK_NB))
            throw Error("busy");
        if (st.st_size <= 0 || uint64_t(st.st_size) >= local::io::limit)
            throw Error("integrityFailed");
        length = st.st_size;
        Hash hash;
        for (uint64_t at = 0; at < uint64_t(length); at += chunk) {
            context.poll();
            auto data = local::io::block(file.fd, at, std::min<uint64_t>(length - at, chunk));
            hash.update(as_bytes(data));
            tags.push_back(tag_of(data));
        }
        auto sum = hash.finish();
#endif
        constexpr char hex[] = "0123456789abcdef";
        for (auto v : sum) {
            checksum += hex[v >> 4];
            checksum += hex[v & 15];
        }
    }

    std::string read(uint64_t offset, size_t count) override {
        local::check(offset <= uint64_t(length) && count <= uint64_t(length) - offset, "integrityFailed");
#ifdef _WIN32
        return local::io::block(file.value, offset, count);
#else
        // POSIX locks are advisory. Verify each page against the same
        // read that established the operator-pinned checksum.
        std::string out;
        out.reserve(count);
        while (count) {
            size_t page = offset / chunk;
            size_t start = page * chunk;
            if (page != cached) {
                context.poll();
                auto data = local::io::block(file.fd, start, std::min<uint64_t>(length - start, chunk));
                local::check(tag_of(data) == tags.at(page), "integrityFailed");
                bytes = std::move(data);
                cached = page;
            }
            const size_t within = static_cast<size_t>(offset - start);
            const size_t take = std::min(count, bytes.size() - within);
            out.append(bytes, within, take);
            offset += take;
            count -= take;
        }
        return out;
#endif
    }
    void copy(const std::string& path) {
        local::io::Snapshot output(path);
        constexpr size_t part = 1 << 16;
        for (uint64_t at = 0; at < uint64_t(length); at += part) {
            context.poll();
            local::io::write(output.value, at, read(at, std::min<uint64_t>(part, length - at)));
        }
        output.publish();
    }
};
V backup(const V& admin, const V& destination) {
    auto port = operator_port(admin, Role::migration);
    auto snapshot = handle<Snapshot>(destination);
    std::unique_lock lock(snapshot->lock, std::try_to_lock);
    if (!lock.owns_lock())
        return outcome("busy");
    if (!snapshot->pinned.empty() || !missing(snapshot->path))
        return outcome("destinationNotEmpty");
    Access access(port);
    auto& e = access.db();
    auto state = current(e);
    if (!state.version)
        return outcome("incompatibleSchema");
    e.backup(snapshot->path);
    Image file(snapshot->path);
    if (current(e).identity != state.identity)
        return outcome("stalePlan");
    snapshot->pinned = file.checksum;
    return tag("backedUp", record({{"checksum", text(file.checksum)},
                                   {"bytes", integer(file.length)},
                                   {"provider", text(e.shared() ? "postgres" : "hapanta")},
                                   {"identity", text(state.identity)},
                                   {"version", integer(state.version)}}));
}
V restore(const V& admin, const V& options, Site site) {
    auto source = operator_port(admin, Role::migration);
    auto dst = operator_port(field(options, "target"), Role::recovery);
    auto snapshot = handle<Snapshot>(field(options, "snapshot"));
    auto manifest = field(options, "manifest");
    Schema schema(field(options, "schema"));
    auto& path = dst->pool->address;
    if (path == source->pool->address || path == ":memory:")
        return outcome("destinationNotEmpty");
    const bool pg = path.starts_with("pg:");
    if (pg != source->pool->address.starts_with("pg:") ||
        string(field(manifest, "provider")) != (pg ? "postgres" : "hapanta"))
        return outcome("providerMismatch");
    if (schema.identity != string(field(manifest, "identity")) ||
        schema.version != index(field(manifest, "version")))
        return outcome("incompatibleSchema");
    std::unique_lock lock(snapshot->lock, std::try_to_lock);
    if (!lock.owns_lock())
        return outcome("busy");
    // Accept only the operator-pinned digest
    // or an image made with this snapshot capability during this launch.
    if (snapshot->pinned.empty())
        return outcome("untrustedSnapshot");
    Image file(snapshot->path);
    if (file.checksum != snapshot->pinned || file.checksum != string(field(manifest, "checksum")) ||
        file.length != index(field(manifest, "bytes")))
        return outcome("integrityFailed");
    if (!pg) {
        if (!missing(path))
            return outcome("destinationNotEmpty");
        try {
            file.copy(path);
        } catch (const Error& e) {
            if (e.kind == "backupFailed")
                return outcome(missing(path) ? "restoreFailed" : "destinationNotEmpty");
            throw;
        }
    }
    Access target(dst);
    auto& e = target.db();
    if (pg)
        e.restore(file, schema);
    else
        e.verify();
    if (current(e).identity != schema.identity)
        return outcome("incompatibleSchema");
    for (auto& pair : schema.tables)
        checked(e, pair.second);
    if (has(options, "verify")) {
        Borrow scope;
        auto reader = lend(dst->pool, Role::reader, scope);
        if (!truth(run(field(options, "verify"), reader, site)))
            return outcome("invariantFailed");
    }
    return tag("restored", record({{"version", integer(schema.version)}, {"active", flag(false)}}));
}
} // namespace
} // namespace hap::rt::lib::db
namespace hap::rt::lib {
HAP_GRANT(snapshot) {
    return resource(std::make_shared<db::Snapshot>(value));
}
HAP_STD(storage,Plan) {
    return db::guarded([&] { return db::plan(a, b); });
}
HAP_STD(db,Migrate) {
    return db::guarded([&] { return db::approve(a, b); });
}
HAP_STD(db,Backup) {
    return db::guarded([&] { return db::backup(a, b); });
}
HAP_STD(storage,Restore) {
    return db::guarded([&] { return db::restore(a, b, site); });
}
} // namespace hap::rt::lib
