#include "standard/security/grant.hpp"
#include "standard/system/time.hpp"
#include "platform/process.hpp"

#include <iostream>

namespace hap::rt::lib {
HAP_GRANT(argv) {
    bare(value);
    return texts(arguments);
}
HAP_GRANT(clock) {
    bare(value);
    return resource(std::make_shared<Clock>());
}
HAP_GRANT(timer) {
    bare(value);
    auto port = std::make_shared<Clock>();
    port->timer = true;
    return resource(port);
}
HAP_ENTRY P hp_launch(P entrypoint, P environment, P, Site site) {
    return result(site, [&] {
        auto task = apply(*entrypoint, *environment, site);
        auto reply = perform(task, site);
        if (has(reply, "status") || reply.kind == Kind::integer) {
            auto status = index(reply.kind == Kind::integer ? reply : field(reply, "status"));
            require(status >= 0 && status <= 255, "Main status outside 0 through 255");
            exit_status = static_cast<int>(status);
            if (has(reply, "help"))
                std::cout << string(field(reply, "help"));
            if (has(reply, "diagnostic"))
                std::cerr << show(field(reply, "diagnostic")) << '\n';
        } else if (reply.kind != Kind::unit && !has(reply, "stopped") && !has(reply, "closed") &&
                   !has(reply, "completed")) {
            std::cerr << "Main could not complete";
            if (reply.kind == Kind::record && reply.scalar() && !reply.form &&
                reply.get<Fields>().size() == 1)
                std::cerr << " (" << reply.get<Fields>().begin()->first << ")";
            std::cerr << '\n';
            exit_status = 1;
        }
        return unit();
    });
}
} // namespace hap::rt::lib
