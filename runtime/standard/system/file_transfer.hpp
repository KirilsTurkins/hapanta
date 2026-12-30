#pragma once

#include "standard/system/streams.hpp"
#include "standard/system/system.hpp"

namespace hap::rt::lib {
// Both hosts use the same permission grammar, byte budget and stream
// transitions. Only the platform code ever owns an OS descriptor.
struct FileAccess {
    bool read = true, replace = false, manage = false;
    size_t max_bytes = 256 << 20;
    std::string select(std::string path) {
        if (path.starts_with("manage:")) {
            manage = replace = true;
            path.erase(0, 7);
        } else if (path.starts_with("rw:")) {
            replace = true;
            path.erase(0, 3);
        } else if (path.starts_with("replace:")) {
            read = false;
            replace = true;
            path.erase(0, 8);
        } else if (path.starts_with("read:"))
            path.erase(0, 5);
        require(!path.empty(), "files requires an explicit root directory");
        return path;
    }
};

struct ReadBlocks {
    size_t budget, block, sent = 0;
    V terminal;
    ReadBlocks(size_t limit, size_t chunk) : budget(limit), block(chunk) {}

    V next(const host::Import& api, SystemCall call, void* file, const V& data_or_unit) {
        require(api.abi == host::Abi::read_buffer, "expected a read operation");
        require(!data_or_unit.form && data_or_unit.kind == Kind::unit && data_or_unit.scalar(),
                "Next requires unit");
        if (terminal.kind != Kind::any)
            return terminal;
        // Read into the final packed array. One extra byte at the quota
        // distinguishes EOF from a file longer than the grant permits.
        Bytes data(budget < block ? budget + 1 : block);
        uint32_t n = 0;
        if (!call(file, data.data(), static_cast<uint32_t>(data.size()), &n) || n > data.size())
            return terminal = read_error(sent, "read or byte limit");
        if (!n)
            return terminal = outcome("end");
        const auto size = std::min(budget, size_t(n));
        budget -= size;
        if (size < n)
            terminal = read_error(sent + size_t(size != 0), "read or byte limit");
        if (!size)
            return terminal;
        ++sent;
        data.resize(size);
        return tag("item", stored(Kind::u8, std::move(data), vector_shape(size)));
    }
};

struct WriteBlocks {
    size_t remaining;
    bool failed = false, flushed = false, sealed = false;
    explicit WriteBlocks(size_t limit) : remaining(limit) {}
    V closed(bool ok) {
        if (!ok)
            return tag("closeFailed", text("unavailable"));
        sealed = flushed && !failed;
        return outcome("closed");
    }
    V write(const host::Import& api, SystemCall call, void* file, const V& part) {
        if (api.abi == host::Abi::flush_handle) {
            if (failed || !call(file, nullptr, 0, nullptr)) {
                failed = true;
                return tag("flushFailed", text("unavailable"));
            }
            flushed = true;
            return outcome("flushed");
        }
        require(api.abi == host::Abi::write_buffer, "expected a write operation");
        const auto bytes = field(part, "bytes");
        auto data = octet_view(bytes);
        auto offset = count(field(part, "offset"));
        require(offset <= data.size(), "write offset outside buffer");
        data.remove_prefix(offset);
        // Reject the whole submitted chunk if it would cross the quota.
        if (failed || data.size() > remaining) {
            failed = true;
            return write_error(offset, "byte limit or prior failure");
        }
        if (data.empty())
            return tag("advanced", natural(offset));
        flushed = false;
        uint32_t done = 0;
        auto size = static_cast<uint32_t>(std::min<size_t>(data.size(), 65536));
        // Borrowed buffer remains immutable through the host call.
        if (!call(file, const_cast<char*>(data.data()), size, &done) || !done || done > size) {
            failed = true;
            return write_error(offset, "write");
        }
        remaining -= done;
        return tag("advanced", natural(offset + done));
    }
};
} // namespace hap::rt::lib
