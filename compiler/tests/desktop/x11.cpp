// Send events only to this test's windows. The desktop starter and the
// clipboard scenario run exclusively on the test's own Xvfb server.
#include "standard/desktop/linux_display.hpp"
#include <charconv>
#include <chrono>
#include <cstdlib>
#include <set>
#include <vector>
#include <string>
#include <string_view>
#include <thread>

using namespace hap::rt::lib::ui::display::x11;
int main(int argc, char** argv) {
    System x;
    auto query = x.get<int (*)(Display*, Id, Id*, Id*, Id**, unsigned*)>(x.lib, "XQueryTree");
    auto name = x.get<int (*)(Display*, Id, char**)>(x.lib, "XFetchName");
    auto code = x.get<unsigned char (*)(Display*, Id)>(x.lib, "XKeysymToKeycode");
    auto resize = x.get<int (*)(Display*, Id, unsigned, unsigned)>(x.lib, "XResizeWindow");
    if (argc != 2 || !x.ok)
        return 2;
    Display* display = x.OpenDisplay(nullptr);
    if (!display)
        return 3;
    auto root = x.DefaultRootWindow(display);
    bool clipboard = std::string_view(argv[1]).ends_with(" clipboard");
    bool starter = std::string_view(argv[1]) == "Workspace";
    bool words = std::string_view(argv[1]).ends_with(" words");
    bool wrap = std::string_view(argv[1]).ends_with(" wrap");
    bool order = std::string_view(argv[1]).ends_with(" order");
    bool reader = std::string_view(argv[1]).ends_with(" reader");
    bool rows = std::string_view(argv[1]).ends_with(" rows");
    bool serial = rows || reader || order || wrap || words || clipboard || starter ||
                  std::string_view(argv[1]).ends_with(" serial");
    Id target = 0, mirror = 0;
    auto second = std::string(argv[1]) + " mirror";
    for (int tries = 0; (!target || (!serial && !mirror)) && tries < 200; ++tries) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        Id r, parent, *children = nullptr;
        unsigned count;
        if (!query(display, root, &r, &parent, &children, &count))
            return 4;
        for (unsigned i = 0; i < count; ++i) {
            char* title = nullptr;
            if (name(display, children[i], &title) && title) {
                if (std::string_view(title) == argv[1])
                    target = children[i];
                else if (title == second)
                    mirror = children[i];
                x.Free(title);
            }
        }
        if (children)
            x.Free(children);
    }
    if (!target || (!serial && !mirror))
        return 5;
    if (!serial) {
        auto icon = x.InternAtom(display, "_NET_WM_ICON", 0);
        for (auto window : {target, mirror}) {
            Id type = 0, count = 0, rest = 0;
            int format = 0;
            unsigned char* data = nullptr;
            if (x.GetWindowProperty(display, window, icon, 0, 6, 0, 6, &type, &format, &count, &rest,
                                    &data) != 0 ||
                !data || type != 6 || format != 32 || count != 6 || rest)
                return 22;
            auto p = reinterpret_cast<const Id*>(data);
            bool match = p[0] == 2 && p[1] == 2 && (p[2] & 0xffffffff) == 0x8011eef5 &&
                         (p[3] & 0xffffffff) == 0xffc45566 && p[2] == p[4] && p[3] == p[5];
            x.Free(data);
            if (!match)
                return 23;
        }
    }
    Event dismiss{};
    dismiss.message.header.type = client;
    dismiss.message.header.window = serial ? target : mirror;
    dismiss.message.header.display = display;
    dismiss.message.protocol = x.InternAtom(display, "WM_PROTOCOLS", 0);
    dismiss.message.format = 32;
    dismiss.message.values[0] = static_cast<long>(x.InternAtom(display, "WM_DELETE_WINDOW", 0));
    if (reader || clipboard || starter) {
        auto owned = std::getenv("HAPANTA_TEST_PRIVATE_DISPLAY");
        auto active = std::getenv("DISPLAY");
        if (!owned || !active || !*owned || std::string_view(owned) != active)
            return 12;
        Event press{};
        press.key.header.type = key_down;
        press.key.header.display = display;
        press.key.header.window = target;
        press.key.root = root;
        press.key.same = 1;
        auto key = [&](Id symbol, unsigned modifiers = 0) {
            press.key.code = code(display, symbol);
            press.key.state = modifiers;
            if (!press.key.code || !x.SendEvent(display, target, 0, 1, &press))
                std::exit(10);
        };
        if (reader) {
            key('x');
        } else if (clipboard) {
            // Press Copy, Paste and Limit with a fresh gesture for each.
            for (auto symbol : {0xff0d, 0xff09, 0xff0d, 0xff09, 0xff0d})
                key(symbol);
        } else {
            // The starter toggles navigation with Ctrl+B. Compare the rendered
            // window across the toggle and a resize on the private display.
            auto read =
                x.get<Image* (*)(Display*, Id, int, int, unsigned, unsigned, Id, int)>(x.lib, "XGetImage");
            auto pixel = x.get<Id (*)(Image*, int, int)>(x.lib, "XGetPixel");
            if (!x.ok)
                return 13;
            auto wait_for = [&](auto ready) {
                for (int i = 0; i < 80; ++i) {
                    x.Flush(display);
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                    auto image = read(display, root, 0, 0, 1024, 768, ~Id(0), 2);
                    if (!image)
                        break;
                    std::vector<Id> screen;
                    for (int y = 2; y < 768; y += 12)
                        for (int col = 2; col < 1024; col += 12)
                            screen.push_back(pixel(image, col, y));
                    x.DestroyImage(image);
                    if (std::set<Id>(screen.begin(), screen.end()).size() > 8 && ready(screen))
                        return screen;
                }
                std::exit(14);
            };
            // The last sample on the middle row lies inside the initial
            // full-width window and outside the narrower one.
            auto wide = [](const auto& screen) { return screen[screen.size() / 2 - 1] != 0; };
            auto home = wait_for(wide);
            key('b', ctrl);
            wait_for([&](const auto& screen) { return screen != home; });
            key('b', ctrl);
            // The shortcut focuses the navigation button. Move back through
            // the divider to the header switch before comparing its focus ring.
            key(0xff09, shift);
            key(0xff09, shift);
            wait_for([&](const auto& screen) { return screen == home; });
            resize(display, target, 560, 600);
            wait_for([&](const auto& screen) { return !wide(screen); });
        }
        if (!x.SendEvent(display, target, 0, 0, &dismiss))
            return 11;
        x.Flush(display);
        x.CloseDisplay(display);
        return 0;
    }
    // Send logical coordinates and sizes at the same scale. In particular
    // a 382-pixel X window would be narrower than the minimum at 2x.
    int dpi = 96;
    if (const char* setting = x.GetDefault(display, "Xft", "dpi")) {
        int parsed;
        if (std::from_chars(setting, setting + std::string_view(setting).size(), parsed).ec == std::errc{} &&
            parsed >= 96)
            dpi = parsed > 384 ? 384 : parsed;
    }
    // A window manager can redirect the resize and complete it later.
    // Wait for that configuration before sending a size-dependent key.
    auto configure_window = [&](unsigned width, unsigned height) {
        auto geometry =
            x.get<int (*)(Display*, Id, Id*, int*, int*, unsigned*, unsigned*, unsigned*, unsigned*)>(
                x.lib, "XGetGeometry");
        if (!geometry)
            std::exit(24);
        resize(display, target, width, height);
        Id parent;
        int left, top;
        unsigned w, h, border, depth;
        for (int i = 0; i < 200; ++i) {
            if (!geometry(display, target, &parent, &left, &top, &w, &h, &border, &depth))
                std::exit(25);
            if (w == width && h == height)
                return;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        std::exit(26);
    };
    if (serial) {
        Event click{};
        click.key.header.display = display;
        click.key.header.window = target;
        click.key.root = root;
        click.key.same = 1;
        auto mouse = [&](int xPoint, int yPoint, Id time) {
            click.key.x = dpi * xPoint / 96;
            click.key.y = dpi * yPoint / 96;
            click.key.time = time;
            click.key.state = 0;
            click.key.code = 1;
            click.key.header.type = button_down;
            if (!x.SendEvent(display, target, 0, 1 << 2, &click))
                std::exit(8);
            click.key.header.type = button_up;
            if (!x.SendEvent(display, target, 0, 1 << 3, &click))
                std::exit(8);
        };
        auto key = [&](Id symbol, unsigned modifiers = 0) {
            click.key.header.type = key_down;
            click.key.code = code(display, symbol);
            click.key.state = modifiers;
            if (!click.key.code || !x.SendEvent(display, target, 0, 1, &click))
                std::exit(9);
        };
        if (rows) {
            key(0xff54);
            key(0xff54);
            // At the minimum height only two full data rows fit.
            configure_window(dpi * 350 / 96, dpi * 160 / 96);
            key(0xff56);
        } else if (order) {
            mouse(275, 60, 1000);
            key(0xff51, shift);
            key('x');
            key(0xff57);
            key(0xff51, shift);
            key('y');
        } else if (wrap) {
            key(0xff50, ctrl);
            key(0xff57);
            key(0xff50, shift);
            key('x');
        } else if (words) {
            key(0xff08, ctrl);
            mouse(44, 62, 1000);
            mouse(44, 62, 1100);
            key('x');
            mouse(44, 84, 1500);
            mouse(44, 84, 1600);
            mouse(44, 84, 1700);
            key('y');
        } else {
            mouse(128, 34, 1000);
            key('j', ctrl);
            key(0xff0d);
        }
        if (!x.SendEvent(display, target, 0, 0, &dismiss))
            return 9;
        x.Flush(display);
        x.CloseDisplay(display);
        return 0;
    }
    for (int i = 0; i < 2; ++i)
        if (!x.SendEvent(display, mirror, 0, 0, &dismiss))
            return 7;
    configure_window(dpi * 382 / 96, dpi * 440 / 96);
    struct Stroke {
        Id symbol;
        unsigned modifiers = 0;
    };
    constexpr Stroke keys[] = {
        {0xff08}, {'p'},    {'z', ctrl}, {'x'},          {'z', ctrl}, {'z', ctrl | shift},
        {' '},    {'a'},    {'b'},       {0xff08, ctrl}, {0xff08},    {0xff09},
        {0xff52}, {0xff50}, {0xff57, 1}, {'z'},          {0xff09},    {0xff53},
        {0xff09}, {' '},    {0xff09},    {0xff0d},       {0xff54},    {' '},
        {0xff09}, {0xff0d}};
    for (auto [symbol, modifiers] : keys) {
        Event e{};
        e.key.header.type = key_down;
        e.key.header.window = target;
        e.key.header.display = display;
        e.key.root = root;
        e.key.same = 1;
        e.key.state = modifiers;
        e.key.code = code(display, symbol);
        if (!e.key.code || !x.SendEvent(display, target, 0, 1, &e))
            return 6;
    }
    x.Flush(display);
    x.CloseDisplay(display);
    return 0;
}
