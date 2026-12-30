#include "media/windows.hpp"
#include <mfapi.h>
#include <mfidl.h>
#include <mferror.h>
#include <cmath>
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfuuid.lib")

namespace hap::rt::media {
namespace {
struct MediaFoundation {
    MediaFoundation() {
        if (FAILED(MFStartup(MF_VERSION, MFSTARTUP_LITE)))
            throw Unavailable{};
    }
    ~MediaFoundation() {
        MFShutdown();
    }
};
ComPtr<IMFSample> sample(DWORD size, View bytes = {}) {
    ComPtr<IMFSample> result;
    ComPtr<IMFMediaBuffer> buffer;
    ensure(MFCreateSample(&result));
    ensure(MFCreateMemoryBuffer(size, &buffer));
    if (!bytes.empty()) {
        BYTE* data;
        ensure(buffer->Lock(&data, nullptr, nullptr));
        memcpy(data, bytes.data(), bytes.size());
        ensure(buffer->Unlock());
        ensure(buffer->SetCurrentLength(DWORD(bytes.size())));
    }
    ensure(result->AddBuffer(buffer.Get()));
    return result;
}

// RFC 6716 sections 4.3.2 and 5.1. Narrowband CELT, mono, 2.5 ms,
// intra energy prediction. The probability and mean tables are the
// 13 narrowband entries for this mode from RFC 6716 Appendix A.
// The corresponding notices are in LICENSES/Opus.txt and LICENSES/IETF.txt.
struct Range {
    uint32_t width = 1u << 31, low = 0;
    std::string bytes;
    void emit(unsigned value) {
        if (value > 255) {
            size_t i = bytes.size();
            while (i && octet(bytes[i - 1]) == 255)
                bytes[--i] = 0;
            check(i != 0);
            bytes[i - 1] = char(octet(bytes[i - 1]) + 1);
        }
        bytes += char(value);
    }
    void interval(unsigned first, unsigned count, unsigned total) {
        auto unit = width / total;
        if (first) {
            low += width - unit * (total - first);
            width = unit * count;
        } else
            width -= unit * (total - count);
        while (width <= 1u << 23) {
            emit(low >> 23);
            low = (low << 8) & 0x7fffffffu;
            width <<= 8;
        }
    }
    void energy(unsigned band, int delta) {
        constexpr unsigned zero[] = {24, 48, 54, 54, 53, 56, 55, 55, 61, 70, 74, 75, 87};
        constexpr unsigned decay[] = {179, 138, 135, 132, 134, 133, 132, 132, 114, 96, 88, 88, 74};
        auto start = zero[band] * 128;
        if (!delta) {
            interval(0, start, 32768);
            return;
        }
        auto ratio = decay[band] * 64;
        auto weight = ((32768 - 32 - start) * (16384 - ratio)) >> 15;
        for (int i = 1; i < std::abs(delta); ++i) {
            start += 2 * (weight + 1);
            weight = weight * ratio >> 14;
        }
        ++weight;
        if (delta > 0)
            start += weight;
        check(start + weight <= 32768);
        interval(start, weight, 32768);
    }
    std::string finish() {
        // Select the lower endpoint, then pad before the raw bits.
        for (int i = 0; i < 4; ++i) {
            emit(low >> 23);
            low = (low << 8) & 0x7fffffffu;
        }
        check(bytes.size() <= 26);
        bytes.resize(40, 0);
        return bytes;
    }
};
constexpr size_t hop = 120;
using Spectrum = std::array<double, 20>;
Spectrum transform(const double* samples) {
    constexpr double pi = 3.14159265358979323846;
    static const auto window = [] {
        std::array<Spectrum, 2 * hop> result{};
        for (size_t t = 0; t < 2 * hop; ++t) {
            auto sine = std::sin(pi * (double(t) + 0.5) / (2 * hop));
            auto gain = std::sin(pi * 0.5 * sine * sine) * 2 / hop;
            for (size_t k = 0; k < 20; ++k)
                result[t][k] = gain * std::cos(pi / hop * (double(t) + 0.5 + hop / 2) * (double(k) + 0.5));
        }
        return result;
    }();
    Spectrum x{};
    for (size_t t = 0; t < 2 * hop; ++t)
        for (size_t k = 0; k < 20; ++k)
            x[k] += samples[t] * window[t][k];
    return x;
}
std::string frame(const Spectrum& x) {
    Range coder;
    coder.interval(0, 32767, 32768);
    coder.interval(0, 1, 2);
    coder.interval(7, 1, 8);
    constexpr unsigned edge[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 12, 14, 16, 20};
    constexpr unsigned mean[] = {103, 100, 92, 85, 81, 77, 72, 70, 78, 75, 73, 71, 78};
    double previous = 0;
    double fine[13]{};
    for (unsigned b = 0; b < 13; ++b) {
        double power = 0;
        if (b < 12)
            for (auto j = edge[b]; j < edge[b + 1]; ++j)
                power += x[j] * x[j];
        auto target = std::max(-14., std::log2(std::max(0.001, std::sqrt(power))) - mean[b] / 16.);
        int delta = std::clamp(int(std::round(target - previous)), -12, 12);
        coder.energy(b, delta);
        fine[b] = std::clamp(0.5 + target - previous - delta, 0., 0.99999);
        previous += delta * (1. - 4915. / 32768.);
    }
    // No TF changes, spreading or boosts. Neutral trim. Skip only
    // the highest band, leaving 16 MDCT coefficients (3.2 kHz).
    coder.interval(0, 15, 16);
    for (int i = 1; i < 13; ++i)
        coder.interval(0, 31, 32);
    coder.interval(0, 7, 32);
    for (int i = 0; i < 13; ++i)
        coder.interval(0, 63, 64);
    coder.interval(41, 46, 128);
    coder.interval(0, 1, 2);
    coder.interval(1, 1, 2);
    // With this budget each of the four two-bin bands gets 128
    // pulses. The diamond has 512 points. Split the uniform index
    // into an eight-bit range symbol and one trailing raw bit.
    unsigned raw = 0;
    for (unsigned b = 8; b < 12; ++b) {
        double a = x[edge[b]], d = x[edge[b] + 1];
        constexpr int k = 128;
        int y = int(std::round(k * std::abs(d) / std::max(1e-10, std::abs(a) + std::abs(d))));
        unsigned code = unsigned((y ? 2 * y - 1 + (d < 0) : 0) + (a < 0 && y < k ? 2 * k + 1 : 0));
        coder.interval(code >> 1, 1, 256);
        raw |= (code & 1) << (b - 8);
    }
    auto data = coder.finish();
    // The raw tail holds 12 eight-bit fine energies, one skipped-band
    // energy bit, eight one-bin signs, then the four low index bits.
    data[26] = char(raw << 1);
    for (unsigned b = 0; b < 12; ++b)
        data[39 - b] = char(unsigned(256 * fine[b]));
    for (unsigned i = 0; i < 8; ++i)
        if (x[i] < 0)
            data[39 - (97 + i) / 8] |= char(1u << ((97 + i) % 8));
    return data;
}
} // namespace
std::string analyze(View input) {
    check(!input.empty() && input.size() % 2 == 0);
    compression::Reader reader{input};
    std::array<double, 2 * hop> samples{};
    std::string frames;
    double previous = 0;
    // Maintain the overlap across packet boundaries and flush the last
    // window. The caller records the exact end granule before padding.
    for (size_t start = 0; start < input.size() / 2 + hop; start += hop) {
        for (size_t i = 0; i < hop; ++i) {
            double current = reader.data.empty() ? 0 : int16_t(reader.little(2));
            samples[i + hop] = current - 0.8500061035 * previous;
            previous = current;
        }
        frames += frame(transform(samples.data()));
        std::copy_n(samples.begin() + hop, hop, samples.begin());
    }
    return frames;
}
std::string synthesize(size_t channels, const std::vector<View>& packets) {
    Apartment apartment;
    MediaFoundation session;
    ComPtr<IMFTransform> decoder;
    if (FAILED(CoCreateInstance(CLSID_MSOpusDecoder, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&decoder))))
        throw Unavailable{};
    ComPtr<IMFMediaType> type;
    ensure(MFCreateMediaType(&type));
    ensure(type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio));
    ensure(type->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Opus));
    ensure(type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, UINT32(channels)));
    ensure(type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, 48000));
    BYTE head[] = {'O', 'p', 'u', 's', 'H', 'e', 'a', 'd', 1, BYTE(channels), 0, 0, 128, 187, 0, 0, 0, 0, 0};
    ensure(type->SetBlob(MF_MT_USER_DATA, head, sizeof(head)));
    ensure(decoder->SetInputType(0, type.Get(), 0));
    ComPtr<IMFMediaType> format;
    ensure(decoder->GetOutputAvailableType(0, 0, &format));
    GUID subtype;
    ensure(format->GetGUID(MF_MT_SUBTYPE, &subtype));
    bool floating = subtype == MFAudioFormat_Float;
    check(floating || (subtype == MFAudioFormat_PCM &&
                       MFGetAttributeUINT32(format.Get(), MF_MT_AUDIO_BITS_PER_SAMPLE, 0) == 16));
    ensure(decoder->SetOutputType(0, format.Get(), 0));
    MFT_OUTPUT_STREAM_INFO info{};
    ensure(decoder->GetOutputStreamInfo(0, &info));
    ensure(decoder->ProcessMessage(MFT_MESSAGE_NOTIFY_BEGIN_STREAMING, 0));
    ensure(decoder->ProcessMessage(MFT_MESSAGE_NOTIFY_START_OF_STREAM, 0));
    std::string result;
    auto receive = [&] {
        for (;;) {
            auto output = sample(std::max<DWORD>(info.cbSize, 5760 * 8));
            MFT_OUTPUT_DATA_BUFFER block{0, output.Get(), 0, nullptr};
            DWORD status;
            HRESULT hr = decoder->ProcessOutput(0, 1, &block, &status);
            if (block.pEvents)
                block.pEvents->Release();
            if (hr == MF_E_TRANSFORM_NEED_MORE_INPUT)
                return;
            ensure(hr);
            ComPtr<IMFMediaBuffer> buffer;
            ensure(output->ConvertToContiguousBuffer(&buffer));
            BYTE* data;
            DWORD length;
            ensure(buffer->Lock(&data, nullptr, &length));
            if (floating) {
                for (size_t i = 0; i + 4 <= length; i += 4) {
                    float x;
                    memcpy(&x, data + i, 4);
                    little(result, uint16_t(std::lround(std::clamp(x * 32768, -32768.f, 32767.f))), 2);
                }
            } else
                result.append(reinterpret_cast<char*>(data), length);
            ensure(buffer->Unlock());
            check(length != 0);
        }
    };
    for (auto packet : packets) {
        check(packet.size() <= UINT32_MAX && !packet.empty());
        auto input = sample(DWORD(packet.size()), packet);
        ensure(input->SetSampleTime(LONGLONG(result.size() * 10000000 / (96000 * channels))));
        ensure(decoder->ProcessInput(0, input.Get(), 0));
        receive();
    }
    ensure(decoder->ProcessMessage(MFT_MESSAGE_COMMAND_DRAIN, 0));
    receive();
    return result;
}
} // namespace hap::rt::media
