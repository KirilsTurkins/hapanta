#include "standard/desktop/host_services.hpp"
#include <charconv>
#include "standard/desktop/linux_bus.hpp"

namespace hap::rt::lib::ui::display {
namespace {
// The Linux desktop portal owns the dialog, application isolation and
// confirmation. The short-lived user bus is private to this request.
using namespace linux_bus;
struct Portal : Connection {
    static constexpr auto destination = "org.freedesktop.portal.Desktop";
    static constexpr auto path = "/org/freedesktop/portal/desktop";
    static constexpr auto chooser = "org.freedesktop.portal.FileChooser";
    static constexpr auto request = "org.freedesktop.portal.Request";
    std::string handle, service;
    bool complete = false;
    Answer result;
    static int signal(Message* msg, void* context, Error*) {
        auto& self = *static_cast<Portal*>(context);
        auto path = self.message_get_path(msg), sender = self.message_get_sender(msg);
        if (!path || !sender || self.handle != path || self.service != sender)
            return 0;
        self.complete = true;
        self.read(msg);
        return 1;
    }
    void read(Message* msg) {
        uint32_t status;
        if (message_read(msg, "u", &status) <= 0)
            return;
        if (status == 1) {
            result.tag = "cancelled";
            return;
        }
        if (status != 0 || message_enter_container(msg, 'a', "{sv}") <= 0)
            return;
        while (message_enter_container(msg, 'e', "sv") > 0) {
            const char* key;
            if (message_read(msg, "s", &key) <= 0)
                return;
            if (std::string_view(key) == "uris") {
                const char* uri;
                if (message_enter_container(msg, 'v', "as") > 0 &&
                    message_enter_container(msg, 'a', "s") > 0 && message_read(msg, "s", &uri) > 0 &&
                    message_exit_container(msg) >= 0 && std::string_view(uri).size() <= 65536)
                    result = {"uri", uri};
                return;
            }
            if (message_skip(msg, "v") < 0 || message_exit_container(msg) < 0)
                return;
        }
    }
    Answer show(unsigned long window, const Request& spec) {
        if (!available || open_user(&bus) < 0 ||
            match_signal(bus, nullptr, destination, nullptr, request, "Response", signal, this) < 0)
            return {};
        char parent[24] = "x11:";
        std::to_chars(parent + 4, parent + 23, window, 16);
        bool save = spec.type == Request::save;
        auto title = spec.title.empty() ? (save ? "Save file" : "Open file") : spec.title.c_str();
        auto method = save ? "SaveFile" : "OpenFile";
        auto code = spec.value.empty() ? call_method(bus, destination, path, chooser, method, nullptr, &reply,
                                                     "ssa{sv}", parent, title, 1, "modal", "b", 1)
                                       : call_method(bus, destination, path, chooser, method, nullptr, &reply,
                                                     "ssa{sv}", parent, title, 2, "modal", "b", 1,
                                                     "current_name", "s", spec.value.c_str());
        const char* object;
        if (code < 0 || message_read(reply, "o", &object) <= 0 || !message_get_sender(reply))
            return {};
        handle = object;
        service = message_get_sender(reply);
        while (!complete) {
            context.poll();
            int rc = process(bus, nullptr);
            if (rc < 0 || (rc == 0 && wait(bus, 100000) < 0))
                return {};
        }
        return result;
    }
};
} // namespace
Answer file_dialog(unsigned long window, const Request& spec) {
    return Portal{}.show(window, spec);
}
} // namespace hap::rt::lib::ui::display
