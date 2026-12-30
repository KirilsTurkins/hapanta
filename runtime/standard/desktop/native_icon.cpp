#include "standard/desktop/native_ui.hpp"
#include <d2d1_3.h>
#include <d3d11.h>
#include <wrl/client.h>
#include <cstring>

namespace hap::rt::lib::ui::win {
namespace {
using Microsoft::WRL::ComPtr;

// The graphics APIs are optional. A machine without SVG support retains
// the class icon. Use the software device so a GPU is never required.
struct Graphics {
    HMODULE d3d = LoadLibraryExW(L"d3d11.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    HMODULE d2d = LoadLibraryExW(L"d2d1.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    ~Graphics() {
        if (d2d)
            FreeLibrary(d2d);
        if (d3d)
            FreeLibrary(d3d);
    }
    bool open(ID2D1DeviceContext5** out) const {
        if (!d3d || !d2d)
            return false;
        auto create =
            reinterpret_cast<decltype(&D3D11CreateDevice)>(GetProcAddress(d3d, "D3D11CreateDevice"));
        using CreateDevice = HRESULT(WINAPI*)(IDXGIDevice*, const D2D1_CREATION_PROPERTIES*, ID2D1Device**);
        auto draw = reinterpret_cast<CreateDevice>(GetProcAddress(d2d, "D2D1CreateDevice"));
        ComPtr<ID3D11Device> device;
        ComPtr<IDXGIDevice> source;
        ComPtr<ID2D1Device> renderer;
        ComPtr<ID2D1DeviceContext> canvas_context;
        return create && draw &&
               SUCCEEDED(create(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                                nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, nullptr)) &&
               SUCCEEDED(device.As(&source)) && SUCCEEDED(draw(source.Get(), nullptr, &renderer)) &&
               SUCCEEDED(renderer->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &canvas_context)) &&
               SUCCEEDED(canvas_context.CopyTo(out));
    }
};

// CreateIconIndirect takes a top-down premultiplied BGRA DIB and a
// monochrome mask. The same allocation serves both supported sources.
template <class Fill> HICON make_icon(int size, Fill fill) {
    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER), size, -size, 1, 32, BI_RGB};
    void* bits = nullptr;
    auto color = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!color)
        return nullptr;
    fill(static_cast<BYTE*>(bits));
    auto mask = CreateBitmap(size, size, 1, 1, nullptr);
    ICONINFO icon{TRUE, 0, 0, mask, color};
    auto result = mask ? CreateIconIndirect(&icon) : nullptr;
    DeleteObject(mask);
    DeleteObject(color);
    return result;
}

HICON from_pixels(V pixels, int size) {
    auto side = static_cast<int>(pixels.shape[0].length);
    pixels.shape = vector_shape(pixels.size());
    auto data = reinterpret_cast<const BYTE*>(octet_view(pixels).data());
    auto original = make_icon(side, [&](BYTE* bits) {
        for (size_t i = 0; i < pixels.size(); i += 4) {
            unsigned alpha = data[i + 3];
            for (size_t c = 0; c < 3; ++c)
                bits[i + c] = static_cast<BYTE>((data[i + 2 - c] * alpha + 127) / 255);
            bits[i + 3] = data[i + 3];
        }
    });
    if (!original || side == size)
        return original;
    auto scaled = static_cast<HICON>(CopyImage(original, IMAGE_ICON, size, size, 0));
    if (!scaled)
        return original;
    DestroyIcon(original);
    return scaled;
}

HICON render(ID2D1DeviceContext5* canvas_context, ID2D1SvgDocument* document, int size) {
    auto edge = static_cast<UINT>(size);
    auto pixels = D2D1::SizeU(edge, edge);
    auto side = static_cast<float>(size);
    auto format = D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
    auto target = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, format);
    auto read =
        D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, format);
    ComPtr<ID2D1Bitmap1> canvas, staging;
    if (FAILED(canvas_context->CreateBitmap(pixels, nullptr, 0, target, &canvas)) ||
        FAILED(canvas_context->CreateBitmap(pixels, nullptr, 0, read, &staging)) ||
        FAILED(document->SetViewportSize(D2D1::SizeF(side, side))))
        return nullptr;
    ComPtr<ID2D1SvgElement> root;
    document->GetRoot(&root);
    if (!root || FAILED(root->SetAttributeValue(L"width", side)) ||
        FAILED(root->SetAttributeValue(L"height", side)))
        return nullptr;
    canvas_context->SetTarget(canvas.Get());
    canvas_context->BeginDraw();
    canvas_context->Clear(D2D1::ColorF(0, 0, 0, 0));
    canvas_context->DrawSvgDocument(document);
    if (FAILED(canvas_context->EndDraw()) || FAILED(staging->CopyFromBitmap(nullptr, canvas.Get(), nullptr)))
        return nullptr;
    D2D1_MAPPED_RECT map{};
    if (FAILED(staging->Map(D2D1_MAP_OPTIONS_READ, &map)))
        return nullptr;
    auto result = make_icon(size, [&](BYTE* bits) {
        for (UINT y = 0; y < edge; ++y)
            std::memcpy(bits + y * edge * 4, map.bits + y * map.pitch, edge * 4);
    });
    staging->Unmap();
    return result;
}
} // namespace

void WindowHost::icons() {
    auto value = field(machine.spec, "icon");
    if (!value.size())
        return;
    auto install = [&](auto create) {
        auto slot_icon = [&](int metric, WPARAM slot, HICON& owned) {
            auto size = GetSystemMetricsForDpi(metric, GetDpiForWindow(window));
            if (size <= 0 || size > 512)
                return;
            if (auto icon = create(size)) {
                SendMessageW(window, WM_SETICON, slot, reinterpret_cast<LPARAM>(icon));
                if (owned)
                    DestroyIcon(owned);
                owned = icon;
            }
        };
        slot_icon(SM_CXSMICON, ICON_SMALL, small_icon);
        slot_icon(SM_CXICON, ICON_BIG, large_icon);
    };
    if (value.shape.size() == 3)
        return install([&](int size) { return from_pixels(value, size); });

    auto data = octet_view(value);
    Graphics graphics;
    ComPtr<ID2D1DeviceContext5> canvas_context;
    ComPtr<IStream> stream;
    ComPtr<ID2D1SvgDocument> document;
    if (!graphics.open(&canvas_context) || FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) ||
        FAILED(stream->Write(data.data(), static_cast<ULONG>(data.size()), nullptr)) ||
        FAILED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) ||
        FAILED(canvas_context->CreateSvgDocument(stream.Get(), D2D1::SizeF(32, 32), &document)))
        return;
    install([&](int size) { return render(canvas_context.Get(), document.Get(), size); });
}
} // namespace hap::rt::lib::ui::win
