#include "standard/data/exports.hpp"
#include "standard/data/providers.hpp"
#include "standard/data/scope.hpp"
#include "standard/security/grant.hpp"
#include "media/windows.hpp"
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mf.lib")

namespace hap::rt::lib {
namespace {
using media::ComPtr;
struct Camera final : Opaque {};
struct Foundation {
    media::Apartment apartment;
    Foundation() {
        if (FAILED(MFStartup(MF_VERSION)))
            throw media::Unavailable{};
    }
    ~Foundation() {
        MFShutdown();
    }
};
void available(HRESULT hr) {
    if (FAILED(hr))
        throw media::Unavailable{};
}
ComPtr<IMFAttributes> options() {
    ComPtr<IMFAttributes> settings;
    available(MFCreateAttributes(&settings, 3));
    available(settings->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE));
    available(settings->SetUINT32(MF_READWRITE_DISABLE_CONVERTERS, FALSE));
    return settings;
}
// Source Reader owns the platform transform chain. Supply only an in-memory
// stream, never an ambient filename, URL or network resolver.
ComPtr<IMFSourceReader> memory_reader(const V& data) {
    auto raw = octet_view(data);
    ComPtr<IStream> stream;
    available(CreateStreamOnHGlobal(nullptr, TRUE, &stream));
    ULONG written{};
    available(stream->Write(raw.data(), static_cast<ULONG>(raw.size()), &written));
    media::check(written == raw.size());
    available(stream->Seek({}, STREAM_SEEK_SET, nullptr));
    ComPtr<IMFByteStream> input;
    available(MFCreateMFByteStreamOnStream(stream.Get(), &input));
    auto attributes = options();
    ComPtr<IMFSourceReader> reader;
    available(MFCreateSourceReaderFromByteStream(input.Get(), attributes.Get(), &reader));
    return reader;
}
V read_track(IMFSourceReader* reader, bool video, bool single, size_t budget) {
    const DWORD track = video ? MF_SOURCE_READER_FIRST_VIDEO_STREAM : MF_SOURCE_READER_FIRST_AUDIO_STREAM;
    available(reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_ALL_STREAMS), FALSE));
    available(reader->SetStreamSelection(track, TRUE));
    ComPtr<IMFMediaType> type;
    available(MFCreateMediaType(&type));
    available(type->SetGUID(MF_MT_MAJOR_TYPE, video ? MFMediaType_Video : MFMediaType_Audio));
    available(type->SetGUID(MF_MT_SUBTYPE, video ? MFVideoFormat_RGB32 : MFAudioFormat_PCM));
    if (!video)
        available(type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16));
    available(reader->SetCurrentMediaType(track, nullptr, type.Get()));
    ComPtr<IMFMediaType> actual;
    available(reader->GetCurrentMediaType(track, &actual));
    UINT32 width{}, height{}, rate{}, channels{};
    size_t pixels{};
    if (video) {
        available(MFGetAttributeSize(actual.Get(), MF_MT_FRAME_SIZE, &width, &height));
        media::check(width && height);
        pixels = size_t(width) * height;
        if (pixels > budget)
            return outcome("limit");
    } else {
        rate = MFGetAttributeUINT32(actual.Get(), MF_MT_AUDIO_SAMPLES_PER_SECOND, 0);
        channels = MFGetAttributeUINT32(actual.Get(), MF_MT_AUDIO_NUM_CHANNELS, 0);
        media::check(rate && channels &&
                     MFGetAttributeUINT32(actual.Get(), MF_MT_AUDIO_BITS_PER_SAMPLE, 0) == 16);
    }
    std::string pcm;
    Cells frames;
    for (size_t step = 0;; ++step) {
        context.poll();
        if (step >= 65536)
            return outcome("limit");
        DWORD flags{};
        LONGLONG timestamp{};
        ComPtr<IMFSample> sample;
        media::ensure(reader->ReadSample(track, 0, nullptr, &flags, &timestamp, &sample));
        if (flags & MF_SOURCE_READERF_ERROR)
            return outcome("unavailable");
        // Some decoders finalize the stride and color metadata with the first
        // sample. Accept that negotiation only while the output layout holds.
        if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) {
            available(reader->GetCurrentMediaType(track, actual.ReleaseAndGetAddressOf()));
            GUID subtype{};
            available(actual->GetGUID(MF_MT_SUBTYPE, &subtype));
            if (video) {
                UINT32 w{}, h{};
                available(MFGetAttributeSize(actual.Get(), MF_MT_FRAME_SIZE, &w, &h));
                if (subtype != MFVideoFormat_RGB32 || w != width || h != height)
                    return outcome("unavailable");
            } else if (subtype != MFAudioFormat_PCM ||
                       MFGetAttributeUINT32(actual.Get(), MF_MT_AUDIO_SAMPLES_PER_SECOND, 0) != rate ||
                       MFGetAttributeUINT32(actual.Get(), MF_MT_AUDIO_NUM_CHANNELS, 0) != channels ||
                       MFGetAttributeUINT32(actual.Get(), MF_MT_AUDIO_BITS_PER_SAMPLE, 0) != 16) {
                return outcome("unavailable");
            }
        }
        if (sample) {
            ComPtr<IMFMediaBuffer> buffer;
            media::ensure(sample->ConvertToContiguousBuffer(&buffer));
            DWORD n{};
            media::ensure(buffer->GetCurrentLength(&n));
            if (!video) {
                if (n > budget)
                    return outcome("limit");
                media::check(n % (2 * size_t(channels)) == 0);
                size_t start = pcm.size();
                pcm.resize(start + n);
                BYTE* data{};
                media::ensure(buffer->Lock(&data, nullptr, nullptr));
                if (n)
                    std::memcpy(pcm.data() + start, data, n);
                buffer->Unlock();
                budget -= n;
            } else {
                if (pixels > budget || frames.size() >= 4096)
                    return outcome("limit");
                std::string rgba(4 * pixels, 0);
                BYTE* row{};
                LONG pitch{};
                ComPtr<IMF2DBuffer> plane;
                bool locked = SUCCEEDED(buffer.As(&plane)) && SUCCEEDED(plane->Lock2D(&row, &pitch));
                if (!locked) {
                    pitch = static_cast<LONG>(
                        MFGetAttributeUINT32(actual.Get(), MF_MT_DEFAULT_STRIDE, 0u - 4 * width));
                    media::check(size_t(std::abs(int64_t(pitch))) >= 4 * size_t(width));
                    media::check(size_t(std::abs(int64_t(pitch))) * height <= n);
                    media::ensure(buffer->Lock(&row, nullptr, nullptr));
                    if (pitch < 0)
                        row += size_t(height - 1) * size_t(-int64_t(pitch));
                }
                for (UINT32 y = 0; y < height; ++y) {
                    auto src = row + ptrdiff_t(y) * pitch;
                    auto dst = rgba.data() + size_t(y) * width * 4;
                    for (UINT32 x = 0; x < width; ++x, src += 4, dst += 4) {
                        dst[0] = char(src[2]);
                        dst[1] = char(src[1]);
                        dst[2] = char(src[0]);
                        dst[3] = '\xff';
                    }
                }
                if (locked)
                    plane->Unlock2D();
                else
                    buffer->Unlock();
                auto image =
                    record({{"width", natural(width)}, {"height", natural(height)}, {"rgba", bytes(rgba)}});
                if (single)
                    return tag("image", image);
                frames.push_back(record({{"timestamp", integer(timestamp)}, {"image", image}}));
                budget -= pixels;
            }
        }
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM)
            break;
    }
    if (video)
        return frames.empty() ? invalid() : tag("frames", boxed(frames));
    if (pcm.empty())
        return invalid();
    return tag("audio", record({{"rate", natural(rate)},
                                {"channels", natural(channels)},
                                {"bits", natural(16)},
                                {"pcm", bytes(pcm)}}));
}
template <class F> V with_foundation(F f) {
    try {
        Foundation session;
        return f();
    } catch (media::Unavailable&) {
        return outcome("unavailable");
    } catch (compression::Invalid&) {
        return invalid();
    }
}
struct Sources {
    IMFActivate** devices = nullptr;
    UINT32 size = 0;
    bool active = false;
    ~Sources() {
        if (active)
            devices[0]->ShutdownObject();
        for (UINT32 i = 0; i < size; ++i)
            devices[i]->Release();
        CoTaskMemFree(devices);
    }
};
} // namespace
HAP_STD(av,Audio) {
    return with_foundation([&] { return read_track(memory_reader(b).Get(), false, false, count(a)); });
}
HAP_STD(av,Video) {
    return with_foundation([&] { return read_track(memory_reader(b).Get(), true, false, count(a)); });
}
HAP_GRANT(camera) {
    bare(value);
    return resource(std::make_shared<Camera>());
}
HAP_STD(capture,Camera) {
    handle<Camera>(a);
    return with_foundation([&] {
        Sources sources;
        auto settings = options();
        available(settings->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE,
                                    MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID));
        available(MFEnumDeviceSources(settings.Get(), &sources.devices, &sources.size));
        if (!sources.size)
            return outcome("unavailable");
        ComPtr<IMFMediaSource> source;
        available(sources.devices[0]->ActivateObject(IID_PPV_ARGS(&source)));
        sources.active = true;
        ComPtr<IMFSourceReader> reader;
        available(MFCreateSourceReaderFromMediaSource(source.Get(), settings.Get(), &reader));
        return read_track(reader.Get(), true, true, count(b));
    });
}
} // namespace hap::rt::lib
