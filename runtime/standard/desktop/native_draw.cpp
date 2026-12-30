#include "standard/desktop/native_ui.hpp"

#include <cmath>

namespace hap::rt::lib::ui::win {
namespace {
struct State {
    HDC dc;
    int index;
    explicit State(HDC handle) : dc(handle), index(SaveDC(handle)) {}
    ~State() {
        RestoreDC(dc, index);
    }
};
void draw_image(HDC dc, int w, int h, const V& pixels, COLORREF screen) {
    auto picture = pixels;
    int width = static_cast<int>(pixels.shape[1].length);
    int height = static_cast<int>(pixels.shape[0].length);
    picture.shape = vector_shape(pixels.size());
    auto data = octets(picture);
    auto mix = [](unsigned char src, int alpha, int bg) {
        return static_cast<char>((int(src) * alpha + bg * (255 - alpha) + 127) / 255);
    };
    for (size_t i = 0; i < data.size(); i += 4) {
        auto alpha = static_cast<unsigned char>(data[i + 3]);
        auto red = mix(data[i], alpha, GetRValue(screen));
        data[i] = mix(data[i + 2], alpha, GetBValue(screen));
        data[i + 1] = mix(data[i + 1], alpha, GetGValue(screen));
        data[i + 2] = red;
    }
    BITMAPINFO info{};
    auto& header = info.bmiHeader;
    header.biSize = sizeof(header);
    header.biPlanes = 1;
    header.biBitCount = 32;
    header.biWidth = width;
    header.biHeight = -height;
    header.biCompression = BI_RGB;
    auto scale = std::min(double(w) / width, double(h) / height);
    auto dw = static_cast<int>(std::lround(width * scale)),
         dh = static_cast<int>(std::lround(height * scale));
    SetStretchBltMode(dc, HALFTONE);
    SetBrushOrgEx(dc, 0, 0, nullptr);
    StretchDIBits(dc, (w - dw) / 2, (h - dh) / 2, dw, dh, 0, 0, width, height, data.data(), &info,
                  DIB_RGB_COLORS, SRCCOPY);
}
} // namespace
void WindowHost::draw(DRAWITEMSTRUCT& data) {
    auto widget = handles.find(data.hwndItem);
    // Windows can ask an old child to paint during reconciliation. A
    // structural key can already belong to a different kind of node.
    if (widget == handles.end() || widget->second->generation != generation ||
        !frame->tree.contains(widget->second->key))
        return;
    auto& node = frame->tree.find(widget->second->key);
    if (node.kind != widget->second->kind)
        return;
    auto dc = data.hDC;
    State scope(dc);
    auto paper = widget->second->paper;
    SetDCBrushColor(dc, paper);
    FillRect(dc, &data.rcItem, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    Paint c(node.style, contrast);
    if (node.kind == "divider" || node.kind == "avatar" || node.kind == "badge" || !node.strokes.empty()) {
        paintWidget(*widget->second, dc);
        return;
    }
    int w = data.rcItem.right, h = data.rcItem.bottom;
    if (widget->second->part == "divide") {
        RECT line{w / 2 - px(1), px(3), w / 2 + px(1), h - px(3)};
        FillRect(dc, &line, GetSysColorBrush(data.itemState & ODS_FOCUS ? COLOR_HIGHLIGHT : COLOR_BTNSHADOW));
        if (data.itemState & ODS_FOCUS)
            DrawFocusRect(dc, &data.rcItem);
        return;
    }
    if (widget->second->part == "graphic") {
        draw_image(dc, w, h, field(node.properties, "pixels"), paper);
        return;
    }
    if (!node.plot)
        return;
    auto& chart = *node.plot;
    bool spark = node.kind == "sparkline";
    int inset = px(spark ? 5 : !chart.diagram && w >= px(280) ? 48 : 25);
    int top = px(spark ? 6 : 28);
    int width = std::max(1, w - 2 * inset);
    int height = std::max(1, h - top - px(spark ? 6 : 36));
    auto x = [&](double value) { return inset + static_cast<int>(std::lround(width * chart.x(value))); };
    auto y = [&](double value) { return top + static_cast<int>(std::lround(height * chart.y(value))); };
    if (!spark) {
        SelectObject(dc, face(node, "rows"));
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, c.muted);
        RECT row{0, 0, w, px(26)};
        DrawTextW(dc, wide(chart.y_label).c_str(), -1, &row, DT_LEFT | DT_NOPREFIX);
        row = {0, h - px(26), w, h};
        DrawTextW(dc, wide(chart.x_label).c_str(), -1, &row, DT_CENTER | DT_NOPREFIX);
    }
    SelectObject(dc, GetStockObject(DC_PEN));
    SetDCPenColor(dc, c.edge);
    if (!spark && !chart.diagram) {
        auto horizontal = [&](int row) {
            MoveToEx(dc, inset - px(4), row, nullptr);
            LineTo(dc, w - inset + px(4), row);
        };
        horizontal(top);
        horizontal(top + height / 2);
        horizontal(top + height);
        if (chart.low < 0 && chart.high > 0) {
            SetDCPenColor(dc, c.muted);
            horizontal(y(0));
        }
        if (!chart.horizontal.empty() && w >= px(280)) {
            auto caption = face(node, "hint");
            SelectObject(dc, caption);
            auto label = [&](const std::string& value, RECT bounds, UINT align) {
                auto name = wide(value);
                if (advance(name, caption) <= bounds.right - bounds.left)
                    DrawTextW(dc, name.c_str(), -1, &bounds,
                              align | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            };
            label(chart.vertical[1], {0, top - px(12), inset - px(9), top + px(12)}, DT_RIGHT);
            label(chart.vertical[0], {0, top + height - px(12), inset - px(9), top + height + px(12)},
                  DT_RIGHT);
            label(chart.horizontal[0], {inset, h - px(32), w / 3, h - px(6)}, DT_LEFT);
            label(chart.horizontal[1], {w - w / 3, h - px(32), w - inset, h - px(6)}, DT_RIGHT);
        }
    }
    auto color = node.style.tone == "normal" || contrast ? c.accent_ink : c.tone;
    SetDCPenColor(dc, color);
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc, color);
    if (chart.diagram) {
        for (size_t i = 0; i < chart.marks.size(); ++i) {
            const auto& m = chart.marks[i];
            auto ink = contrast || chart.inks.empty() ? color : rgb(chart.inks[i]);
            auto tint = contrast ? color : mix(paper, ink, m.shade);
            SetDCPenColor(dc, tint);
            SetDCBrushColor(dc, tint);
            auto left = inset + MulDiv(width, m.x, 1000), a = top + MulDiv(height, m.y, 1000);
            auto right = inset + MulDiv(width, m.right, 1000), b = top + MulDiv(height, m.bottom, 1000);
            if (m.shape == 0) {
                MoveToEx(dc, left, a, nullptr);
                LineTo(dc, right, b);
            } else if (m.shape == 1) {
                int gap = chart.kind == "heatmap" ? px(1) : 0;
                Rectangle(dc, left, a, std::max(left + 1, right - gap), std::max(a + 1, b - gap));
            } else {
                int r = px(4);
                Ellipse(dc, left - r, a - r, left + r + 1, a + r + 1);
            }
        }
        return;
    }
    if (chart.bars()) {
        auto bar = static_cast<size_t>(std::max(1, w)) / (1 + chart.samples.size());
        int radius = static_cast<int>(std::min<size_t>(px(18), bar / 3));
        auto zero = y(std::clamp(0., chart.low, chart.high));
        for (auto& sample : chart.samples)
            if (chart.inside(sample)) {
                auto a = x(sample.x), b = y(sample.y);
                Rectangle(dc, a - radius, std::min(b, zero), a + radius + 1, std::max(b, zero));
            }
    } else {
        bool line = false;
        auto pen = CreatePen(PS_SOLID, px(spark ? 3 : 2), color);
        auto old = SelectObject(dc, pen);
        for (auto edge : chart.edges) {
            MoveToEx(dc, inset + MulDiv(width, edge[0], 1000), top + MulDiv(height, edge[1], 1000), nullptr);
            LineTo(dc, inset + MulDiv(width, edge[2], 1000), top + MulDiv(height, edge[3], 1000));
        }
        int radius = px(spark ? 4 : 3);
        for (auto& sample : chart.samples) {
            if (!chart.inside(sample)) {
                line = false;
                continue;
            }
            auto a = x(sample.x), b = y(sample.y);
            if (line)
                LineTo(dc, a, b);
            MoveToEx(dc, a, b, nullptr);
            if (!spark || &sample == &chart.samples.back())
                Ellipse(dc, a - radius, b - radius, a + radius + 1, b + radius + 1);
            line = chart.kind == "line";
        }
        SelectObject(dc, old);
        DeleteObject(pen);
    }
}
} // namespace hap::rt::lib::ui::win
