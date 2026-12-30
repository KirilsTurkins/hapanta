#include "standard/data/providers.hpp"
#include "standard/data/scope.hpp"
#include "standard/security/grant.hpp"
#include "standard/desktop/windows.hpp"
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")

namespace hap::rt::lib {
namespace {
struct Sound final : Opaque {
    bool input;
    explicit Sound(bool recording) : input(recording) {}
};
// Each scoped use waits for its own buffer. Reset also completes an in-flight
// buffer on cancellation, before its backing storage can leave the call.
struct Stream final : Opaque {
    NativeHandle event{CreateEventW(nullptr, FALSE, FALSE, nullptr)};
    HWAVEIN input{};
    HWAVEOUT output{};
    void reset() {
        if (input)
            waveInReset(input);
        if (output)
            waveOutReset(output);
    }
    bool close() {
        reset();
        if (input)
            return waveInClose(std::exchange(input, nullptr)) == MMSYSERR_NOERROR;
        if (output)
            return waveOutClose(std::exchange(output, nullptr)) == MMSYSERR_NOERROR;
        return true;
    }
    ~Stream() {
        close();
    }
};
struct Buffer {
    Stream& device;
    WAVEHDR header{};
    bool prepared = false;
    ~Buffer() {
        if (!prepared)
            return;
        if (!(header.dwFlags & WHDR_DONE))
            device.reset();
        if (device.input)
            waveInUnprepareHeader(device.input, &header, sizeof(header));
        else
            waveOutUnprepareHeader(device.output, &header, sizeof(header));
    }
};
} // namespace
HAP_GRANT(microphone) {
    bare(value);
    return resource(std::make_shared<Sound>(true));
}
HAP_GRANT(speakers) {
    bare(value);
    return resource(std::make_shared<Sound>(false));
}
HAP_STD(sound,Open) {
    auto grant = handle<Sound>(a);
    if (grant->input != truth(field(b, "input")))
        return outcome("denied");
    auto rate = static_cast<DWORD>(count(field(b, "rate")));
    auto channels = static_cast<WORD>(count(field(b, "channels")));
    auto stride = static_cast<WORD>(2 * channels);
    WAVEFORMATEX format{WAVE_FORMAT_PCM, channels, rate, rate * stride, stride, 16, 0};
    auto stream = std::make_shared<Stream>();
    if (!stream->event)
        return outcome("unavailable");
    auto signal = reinterpret_cast<DWORD_PTR>(stream->event.value);
    auto result = grant->input
                      ? waveInOpen(&stream->input, WAVE_MAPPER, &format, signal, 0, CALLBACK_EVENT)
                      : waveOutOpen(&stream->output, WAVE_MAPPER, &format, signal, 0, CALLBACK_EVENT);
    if (result != MMSYSERR_NOERROR)
        return outcome("unavailable");
    return tag("opened", resource(stream));
}
HAP_STD(sound,Transfer) {
    auto stream = handle<Stream>(a);
    if (!stream->input && !stream->output)
        return outcome("closed");
    std::string raw = stream->input ? std::string(count(b), 0) : octets(b);
    Buffer pending{*stream};
    auto h = &pending.header;
    h->lpData = raw.data();
    h->dwBufferLength = static_cast<DWORD>(raw.size());
    auto size = static_cast<UINT>(sizeof(WAVEHDR));
    if (stream->input) {
        if (waveInPrepareHeader(stream->input, h, size))
            return outcome("unavailable");
        pending.prepared = true;
        if (waveInAddBuffer(stream->input, h, size) || waveInStart(stream->input))
            return outcome("unavailable");
    } else {
        if (waveOutPrepareHeader(stream->output, h, size))
            return outcome("unavailable");
        pending.prepared = true;
        if (waveOutWrite(stream->output, h, size))
            return outcome("unavailable");
    }
    auto end = Monotonic::now() + std::chrono::seconds(5);
    while (!(h->dwFlags & WHDR_DONE)) {
        context.poll();
        if (Monotonic::now() > end || WaitForSingleObject(stream->event.value, 20) == WAIT_FAILED)
            return outcome("unavailable");
    }
    if (!stream->input)
        return tag("written", natural(raw.size()));
    return tag("bytes", bytes(std::string_view(raw).substr(0, h->dwBytesRecorded)));
}
HAP_STD(sound,Close) {
    return handle<Stream>(b)->close() ? outcome("closed") : outcome("closeFailed");
}
} // namespace hap::rt::lib
