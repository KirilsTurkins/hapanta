#include "media/windows.hpp"
#include <wincodec.h>
#pragma comment(lib, "windowscodecs.lib")

namespace hap::rt::media {
// Pin the container chosen by the checked Hapanta parser. Do not let
// an arbitrary installed decoder probe bytes supplied for another format.
static const GUID& container(size_t codec) {
    switch (codec) {
    case 0: return GUID_ContainerFormatWebp;
    case 1: return GUID_ContainerFormatJpeg;
    case 2: return GUID_ContainerFormatHeif;
    case 3: return GUID_ContainerFormatTiff;
    default: throw compression::Invalid{};
    }
}
static ComPtr<IWICImagingFactory> imagingFactory() {
    ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&factory))))
        throw Unavailable{};
    return factory;
}
std::string pixels(size_t codec, size_t width, size_t height, View input) {
    check(input.size() <= UINT32_MAX && width && height && width * height <= UINT32_MAX / 4);
    Apartment apartment;
    auto factory = imagingFactory();
    ComPtr<IWICStream> stream;
    ensure(factory->CreateStream(&stream));
    ensure(stream->InitializeFromMemory(reinterpret_cast<BYTE*>(const_cast<char*>(input.data())),
                                        DWORD(input.size())));
    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(factory->CreateDecoder(container(codec), nullptr, &decoder)))
        throw Unavailable{};
    ensure(decoder->Initialize(stream.Get(), WICDecodeMetadataCacheOnDemand));
    ComPtr<IWICBitmapFrameDecode> frame;
    ensure(decoder->GetFrame(0, &frame));
    UINT w, h;
    ensure(frame->GetSize(&w, &h));
    check(w == width && h == height);
    ComPtr<IWICFormatConverter> convert;
    ensure(factory->CreateFormatConverter(&convert));
    ensure(convert->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0,
                               WICBitmapPaletteTypeCustom));
    std::string result(width * height * 4, 0);
    ensure(convert->CopyPixels(nullptr, 4 * w, UINT(result.size()), reinterpret_cast<BYTE*>(result.data())));
    return result;
}

// In-memory WIC encoding. AV1 is optional on Windows. Never fall back to HEVC.
std::string compress(size_t codec, size_t width, size_t height, View rgba) {
    check((codec == 1 || codec == 2) && width && height && width <= UINT32_MAX / 4 &&
          height <= UINT32_MAX / (4 * width) && width * height * 4 == rgba.size());
    Apartment apartment;
    auto factory = imagingFactory();
    ComPtr<IWICBitmapEncoder> encoder;
    if (FAILED(factory->CreateEncoder(container(codec), nullptr, &encoder)))
        throw Unavailable{};
    ComPtr<IStream> stream;
    ensure(CreateStreamOnHGlobal(nullptr, TRUE, &stream));
    ensure(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> frame;
    ComPtr<IPropertyBag2> options;
    ensure(encoder->CreateNewFrame(&frame, &options));
    if (codec == 2) {
        PROPBAG2 option{};
        wchar_t key[] = L"HeifCompressionMethod";
        option.pstrName = key;
        VARIANT value{};
        value.vt = VT_UI1;
        value.bVal = WICHeifCompressionAV1;
        if (!options || FAILED(options->Write(1, &option, &value)))
            throw Unavailable{};
    }
    const auto w = UINT(width), h = UINT(height);
    ComPtr<IWICBitmap> source;
    ensure(factory->CreateBitmapFromMemory(w, h, GUID_WICPixelFormat32bppRGBA, w * 4, UINT(rgba.size()),
                                          reinterpret_cast<BYTE*>(const_cast<char*>(rgba.data())), &source));
    auto encode = [&](HRESULT hr) {
        if (codec == 2 && FAILED(hr))
            throw Unavailable{};
        ensure(hr);
    };
    encode(frame->Initialize(options.Get()));
    encode(frame->SetSize(w, h));
    WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
    encode(frame->SetPixelFormat(&format));
    ComPtr<IWICFormatConverter> convert;
    ensure(factory->CreateFormatConverter(&convert));
    ensure(convert->Initialize(source.Get(), format, WICBitmapDitherTypeNone, nullptr, 0,
                               WICBitmapPaletteTypeCustom));
    encode(frame->WriteSource(convert.Get(), nullptr));
    encode(frame->Commit());
    encode(encoder->Commit());
    STATSTG stat{};
    ensure(stream->Stat(&stat, STATFLAG_NONAME));
    check(stat.cbSize.QuadPart && stat.cbSize.QuadPart <= UINT32_MAX);
    std::string result(size_t(stat.cbSize.QuadPart), 0);
    ensure(stream->Seek({}, STREAM_SEEK_SET, nullptr));
    ULONG read = 0;
    ensure(stream->Read(result.data(), ULONG(result.size()), &read));
    check(read == result.size());
    return result;
}
} // namespace hap::rt::media
