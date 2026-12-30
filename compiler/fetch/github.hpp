#pragma once

#include "workspace/pins.hpp"
#include "artifact/bytes.hpp"
#include <functional>

namespace hap::fetch {
struct Response {
    unsigned status;
    std::string location;
    artifact::Bytes bytes;
};
// Synchronous, one HTTPS request. Redirect decisions stay with the
// GitHub adapter. Tests can supply recorded responses without a socket.
// No credentials enter the resolver or the request description.
enum class Resource { metadata, archive };
struct Request {
    std::string_view host, path;
    size_t limit;
    Resource resource = Resource::archive;
    bool authenticated = false;
};
using Transport = std::function<Response(const Request&)>;
Response https(const Request& request);
artifact::Bytes github(const workspace::dist::Pin& pin, const Transport& send, bool authenticated = false);
} // namespace hap::fetch
