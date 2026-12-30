#include "standard/security/grant.hpp"
#include "standard/system/ipc.hpp"

namespace hap::rt::lib {
// Scope one launch slot to one local kernel object. Application values
// cannot supply another name, a remote host or a device path.
HAP_GRANT(ipc) {
    auto split = value.find(':');
    require(split != value.npos, "expected ipc=kind:name");
    auto name = value.substr(split + 1);
    require(!name.empty() && name.size() <= 96 &&
                name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") ==
                    name.npos,
            "invalid local endpoint");
    auto ep = std::make_shared<LocalEndpoint>();
    ep->kind = value.substr(0, split);
    require(ep->kind == "pipe" || ep->kind == "queue" || ep->kind == "shared" || ep->kind == "semaphore",
            "unknown IPC transport");
    ep->name = std::move(name);
    return resource(ep);
}
} // namespace hap::rt::lib
