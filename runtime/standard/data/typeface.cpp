#include "standard/data/providers.hpp"
#include "standard/desktop/windows.hpp"
#include "standard/system/machine.hpp"
#include <dwrite_3.h>
#include <wrl.h>
#include <cmath>
#pragma comment(lib, "dwrite.lib")

namespace hap::rt::lib {
namespace {
using Microsoft::WRL::ComPtr;
// DirectWrite assigns script IDs at runtime. Ask the same analyzer that will
// shape the run and decline mixed-script input needing layout segmentation.
struct RunAnalysis final
    : Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
                                   IDWriteTextAnalysisSource, IDWriteTextAnalysisSink> {
    std::wstring_view text;
    bool rtl{};
    DWRITE_SCRIPT_ANALYSIS script{};
    HRESULT STDMETHODCALLTYPE GetTextAtPosition(UINT32 p, WCHAR const** start, UINT32* size) override {
        *start = p < text.size() ? text.data() + p : nullptr;
        *size = p < text.size() ? UINT32(text.size() - p) : 0;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetTextBeforePosition(UINT32 p, WCHAR const** start, UINT32* size) override {
        *start = p && p <= text.size() ? text.data() : nullptr;
        *size = *start ? p : 0;
        return S_OK;
    }
    DWRITE_READING_DIRECTION STDMETHODCALLTYPE GetParagraphReadingDirection() override {
        return rtl ? DWRITE_READING_DIRECTION_RIGHT_TO_LEFT : DWRITE_READING_DIRECTION_LEFT_TO_RIGHT;
    }
    HRESULT STDMETHODCALLTYPE GetLocaleName(UINT32 p, UINT32* size, WCHAR const** name) override {
        *size = p < text.size() ? UINT32(text.size() - p) : 0;
        *name = L"und";
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetNumberSubstitution(UINT32 p, UINT32* size,
                                                    IDWriteNumberSubstitution** sub) override {
        *size = p < text.size() ? UINT32(text.size() - p) : 0;
        *sub = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetScriptAnalysis(UINT32 p, UINT32 n,
                                                DWRITE_SCRIPT_ANALYSIS const* result) override {
        if (p || n != text.size())
            return E_INVALIDARG;
        script = *result;
        return S_OK;
    }
    // AnalyzeScript never requests line breaking, bidi layout or digit substitution.
    HRESULT STDMETHODCALLTYPE SetLineBreakpoints(UINT32, UINT32, DWRITE_LINE_BREAKPOINT const*) override {
        return E_UNEXPECTED;
    }
    HRESULT STDMETHODCALLTYPE SetBidiLevel(UINT32, UINT32, UINT8, UINT8) override {
        return E_UNEXPECTED;
    }
    HRESULT STDMETHODCALLTYPE SetNumberSubstitution(UINT32, UINT32, IDWriteNumberSubstitution*) override {
        return E_UNEXPECTED;
    }
};
// Private shaping never consults the installed font collection.
struct Face final : Opaque {
    ComPtr<IDWriteFactory5> factory;
    ComPtr<IDWriteInMemoryFontFileLoader> loader;
    ComPtr<IDWriteFontFace> face;
    ~Face() {
        face.Reset();
        if (factory && loader)
            factory->UnregisterFontFileLoader(loader.Get());
    }
};

// Hold DirectWrite's fragment only until Hapanta owns its byte vector.
struct Fragment {
    ComPtr<IDWriteFontFileStream> stream;
    void* context{};
    ~Fragment() {
        if (context)
            stream->ReleaseFileFragment(context);
    }
};
V installed_bytes(IDWriteFontFile* file) {
    ComPtr<IDWriteFontFileLoader> loader;
    const void* key{};
    UINT32 key_size{};
    Fragment fragment;
    UINT64 size{};
    if (FAILED(file->GetLoader(&loader)) || FAILED(file->GetReferenceKey(&key, &key_size)) ||
        FAILED(loader->CreateStreamFromKey(key, key_size, &fragment.stream)) ||
        FAILED(fragment.stream->GetFileSize(&size)))
        return outcome("unavailable");
    if (size > 32 * 1024 * 1024)
        return outcome("limit");
    BOOL supported{};
    DWRITE_FONT_FILE_TYPE format{};
    UINT32 faces{};
    if (FAILED(file->Analyze(&supported, &format, nullptr, &faces)) || !supported || faces != 1 ||
        (format != DWRITE_FONT_FILE_TYPE_TRUETYPE && format != DWRITE_FONT_FILE_TYPE_CFF))
        return outcome("unsupported");
    const void* data{};
    if (FAILED(fragment.stream->ReadFileFragment(&data, 0, size, &fragment.context)))
        return outcome("unavailable");
    return tag("bytes", bytes({static_cast<const char*>(data), static_cast<size_t>(size)}));
}
} // namespace
HAP_STD(typeface,Lookup) {
    handle<Machine>(a);
    auto name = wide(string(field(b, "family")));
    auto weight = static_cast<DWRITE_FONT_WEIGHT>(count(field(b, "weight")));
    auto style = truth(field(b, "italic")) ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL;

    // Share DirectWrite's indexed local collection across requests. Never
    // enumerate font directories, enable cloud fonts or cache file contents.
    ComPtr<IDWriteFactory3> factory;
    ComPtr<IDWriteFontCollection1> fonts;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory3),
                                   reinterpret_cast<IUnknown**>(factory.GetAddressOf()))) ||
        FAILED(factory->GetSystemFontCollection(FALSE, &fonts, FALSE)))
        return outcome("unavailable");
    UINT32 index{};
    BOOL found{};
    if (FAILED(fonts->FindFamilyName(name.c_str(), &index, &found)))
        return outcome("unavailable");
    if (!found)
        return outcome("missing");
    ComPtr<IDWriteFontFamily> family;
    ComPtr<IDWriteFont> match;
    if (FAILED(fonts->GetFontFamily(index, &family)) ||
        FAILED(family->GetFirstMatchingFont(weight, DWRITE_FONT_STRETCH_NORMAL, style, &match)))
        return outcome("unavailable");
    // GetFirstMatchingFont can silently substitute the closest available face.
    if (match->GetWeight() != weight || match->GetStyle() != style ||
        match->GetStretch() != DWRITE_FONT_STRETCH_NORMAL || match->GetSimulations() != DWRITE_FONT_SIMULATIONS_NONE)
        return outcome("missing");
    ComPtr<IDWriteFont3> local;
    ComPtr<IDWriteFontFaceReference> reference;
    ComPtr<IDWriteFontFile> file;
    if (FAILED(match.As(&local)) || local->GetLocality() != DWRITE_LOCALITY_LOCAL ||
        FAILED(local->GetFontFaceReference(&reference)) || FAILED(reference->GetFontFile(&file)))
        return outcome("unavailable");
    return installed_bytes(file.Get());
}
HAP_STD(typeface,Load) {
    auto f = std::make_shared<Face>();
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_ISOLATED, __uuidof(IDWriteFactory5),
                                   reinterpret_cast<IUnknown**>(f->factory.GetAddressOf()))) ||
        FAILED(f->factory->CreateInMemoryFontFileLoader(&f->loader)) ||
        FAILED(f->factory->RegisterFontFileLoader(f->loader.Get())))
        return outcome("unavailable");
    auto raw = octet_view(b);
    ComPtr<IDWriteFontFile> file;
    if (FAILED(f->loader->CreateInMemoryFontFileReference(f->factory.Get(), raw.data(),
                                                          static_cast<UINT32>(raw.size()), nullptr, &file)))
        return invalid();
    BOOL supported{};
    DWRITE_FONT_FILE_TYPE format{};
    DWRITE_FONT_FACE_TYPE kind{};
    UINT32 faces{};
    if (FAILED(file->Analyze(&supported, &format, &kind, &faces)) || !supported || faces != 1)
        return invalid();
    auto source = file.Get();
    if (FAILED(f->factory->CreateFontFace(kind, 1, &source, 0, DWRITE_FONT_SIMULATIONS_NONE, &f->face)))
        return invalid();
    return tag("font", resource(f));
}
HAP_STD(typeface,Shape) {
    auto f = handle<Face>(a);
    auto run = wide(string(field(b, "text")));
    auto size = static_cast<float>(count(field(b, "size")));
    auto rtl = truth(field(b, "rtl"));
    UINT32 length = static_cast<UINT32>(run.size()), capacity = 3 * length + 16, used{};
    ComPtr<IDWriteTextAnalyzer> analyzer;
    if (FAILED(f->factory->CreateTextAnalyzer(&analyzer)))
        return outcome("unavailable");
    auto analysis = Microsoft::WRL::Make<RunAnalysis>();
    if (!analysis)
        return outcome("unavailable");
    analysis->text = run;
    analysis->rtl = rtl;
    if (FAILED(analyzer->AnalyzeScript(analysis.Get(), 0, length, analysis.Get())))
        return tag("unsupported", text("script runs"));
    auto script = analysis->script;
    std::vector<UINT16> cluster(length), glyphs(capacity);
    std::vector<DWRITE_SHAPING_TEXT_PROPERTIES> words(length);
    std::vector<DWRITE_SHAPING_GLYPH_PROPERTIES> props(capacity);
    if (FAILED(analyzer->GetGlyphs(run.data(), length, f->face.Get(), FALSE, rtl, &script, L"und", nullptr,
                                   nullptr, nullptr, 0, capacity, cluster.data(), words.data(), glyphs.data(),
                                   props.data(), &used)))
        return invalid();
    std::vector<FLOAT> advances(used);
    std::vector<DWRITE_GLYPH_OFFSET> offsets(used);
    if (FAILED(analyzer->GetGlyphPlacements(run.data(), cluster.data(), words.data(), length, glyphs.data(),
                                            props.data(), used, f->face.Get(), size, FALSE, rtl, &script,
                                            L"und", nullptr, nullptr, 0, advances.data(), offsets.data())))
        return invalid();
    Cells values, mapping;
    for (UINT32 i = 0; i < used; ++i)
        values.push_back(record({{"id", natural(glyphs[i])},
                                 {"advance", integer(std::llround(64 * advances[i]))},
                                 {"x", integer(std::llround(64 * offsets[i].advanceOffset))},
                                 {"y", integer(std::llround(64 * offsets[i].ascenderOffset))}}));
    for (auto i : cluster)
        mapping.push_back(natural(i));
    return tag("run", record({{"glyphs", list(values)}, {"clusters", list(mapping)}}));
}
} // namespace hap::rt::lib
