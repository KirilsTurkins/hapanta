#include "standard/data/exports.hpp"
#include "standard/security/grant.hpp"
#include "standard/desktop/windows.hpp"
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

namespace hap::rt::lib {
namespace {
struct Screen final : Opaque {};
struct Surface {
    HDC screen = GetDC(nullptr);
    HDC target = screen ? CreateCompatibleDC(screen) : nullptr;
    HBITMAP image{};
    ~Surface() {
        if (target)
            DeleteDC(target);
        if (image)
            DeleteObject(image);
        if (screen)
            ReleaseDC(nullptr, screen);
    }
};
} // namespace
HAP_GRANT(screen) {
    bare(value);
    return resource(std::make_shared<Screen>());
}
HAP_STD(capture,Screen) {
    handle<Screen>(a);
    auto x = count(field(b, "x")), y = count(field(b, "y"));
    auto w = count(field(b, "width")), h = count(field(b, "height"));
    size_t width = GetSystemMetrics(SM_CXSCREEN), height = GetSystemMetrics(SM_CYSCREEN);
    if (x >= width || y >= height || w > width - x || h > height - y)
        return invalid();
    Surface s;
    if (!s.target)
        return outcome("unavailable");
    s.image = CreateCompatibleBitmap(s.screen, int(w), int(h));
    if (!s.image)
        return outcome("unavailable");
    auto before = SelectObject(s.target, s.image);
    if (!before)
        return outcome("unavailable");
    auto copied = BitBlt(s.target, 0, 0, int(w), int(h), s.screen, int(x), int(y), SRCCOPY);
    SelectObject(s.target, before);
    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER), LONG(w), -LONG(h), 1, 32, BI_RGB};
    std::string data(w * h * 4, 0);
    if (!copied || GetDIBits(s.target, s.image, 0, UINT(h), data.data(), &info, DIB_RGB_COLORS) != int(h))
        return outcome("unavailable");
    for (size_t i = 0; i < data.size(); i += 4) {
        std::swap(data[i], data[i + 2]);
        data[i + 3] = '\xff';
    }
    return tag("image", record({{"width", natural(w)}, {"height", natural(h)}, {"rgba", bytes(data)}}));
}
} // namespace hap::rt::lib
