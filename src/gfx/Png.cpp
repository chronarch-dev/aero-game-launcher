// Aero Game Launcher - PNG through WIC. See Png.h.
#include "gfx/Png.h"

#include <windows.h>
#include <wincodec.h>

#include <cstring>

namespace aero::gfx {
namespace {

// CLSID_WICImagingFactory1: the Windows 7 factory, also present on 10 and 11 (the newer CLSID_WICImagingFactory2 is not on 7).
// The GUIDs are written here so nothing links windowscodecs.lib (no import of the DLL: WIC is reached through COM only).
constexpr CLSID kFabricaWic = {0xcacaf262, 0x9370, 0x4615, {0xa1, 0x3b, 0x9f, 0x55, 0x39, 0xda, 0x4c, 0x0a}};
constexpr GUID kPng = {0x1b7cfaf4, 0x713f, 0x473c, {0xbb, 0xcd, 0x61, 0x37, 0x42, 0x5f, 0xae, 0xaf}};    // GUID_ContainerFormatPng
constexpr GUID kBgra = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x0f}};   // 32bppBGRA
constexpr GUID kPbgra = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x10}};  // 32bppPBGRA

template <class T>
struct Com {
    T* p = nullptr;
    ~Com() {
        if (p) p->Release();
    }
    T** operator&() { return &p; }
    T* operator->() const { return p; }
};

bool Eroare(std::string* e, const char* ce, HRESULT hr) {
    if (e) {
        char buf[96];
        wsprintfA(buf, "%s (0x%08lX)", ce, static_cast<unsigned long>(hr));
        *e = buf;
    }
    return false;
}

std::uint32_t Crc32(const std::uint8_t* p, std::size_t n) {
    std::uint32_t c = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < n; ++i) {
        c ^= p[i];
        for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

std::uint32_t Be32(const std::uint8_t* p) {
    return (static_cast<std::uint32_t>(p[0]) << 24) | (static_cast<std::uint32_t>(p[1]) << 16) |
           (static_cast<std::uint32_t>(p[2]) << 8) | p[3];
}

// The file is a whole PNG: the signature, every chunk inside the data with a correct CRC, IHDR first, IEND last and exactly at
// the end. WIC alone decodes a cut file "successfully" (the missing rows black), which would make a cut screenshot look like a
// picture that changed.
bool PngIntreg(const std::uint8_t* d, std::size_t n) {
    static const std::uint8_t kSemn[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    if (n < 8 + 12 + 12 || std::memcmp(d, kSemn, 8) != 0) return false;
    std::size_t i = 8;
    bool primul = true;
    while (i + 12 <= n) {
        const std::uint32_t lung = Be32(d + i);
        if (lung > 0x7FFFFFFFu || lung > n - i - 12) return false;
        const std::uint8_t* tip = d + i + 4;
        if (Be32(d + i + 8 + lung) != Crc32(tip, 4 + static_cast<std::size_t>(lung))) return false;
        if (primul && std::memcmp(tip, "IHDR", 4) != 0) return false;
        primul = false;
        i += 12 + static_cast<std::size_t>(lung);
        if (std::memcmp(tip, "IEND", 4) == 0) return i == n;
    }
    return false;
}

}  // namespace

bool CodificaPng(const Imagine& img, std::vector<std::uint8_t>& out, std::string* eroare) {
    out.clear();
    if (img.latime <= 0 || img.inaltime <= 0) return Eroare(eroare, "empty picture", E_INVALIDARG);
    Com<IWICImagingFactory> fab;
    HRESULT hr = CoCreateInstance(kFabricaWic, nullptr, CLSCTX_INPROC_SERVER, __uuidof(IWICImagingFactory), reinterpret_cast<void**>(&fab));
    if (FAILED(hr)) return Eroare(eroare, "WIC factory", hr);
    Com<IStream> flux;
    hr = CreateStreamOnHGlobal(nullptr, TRUE, &flux);
    if (FAILED(hr)) return Eroare(eroare, "memory stream", hr);
    Com<IWICBitmapEncoder> enc;
    hr = fab->CreateEncoder(kPng, nullptr, &enc);
    if (SUCCEEDED(hr)) hr = enc->Initialize(flux.p, WICBitmapEncoderNoCache);
    if (FAILED(hr)) return Eroare(eroare, "PNG encoder", hr);
    Com<IWICBitmapFrameEncode> cadru;
    hr = enc->CreateNewFrame(&cadru, nullptr);
    if (SUCCEEDED(hr)) hr = cadru->Initialize(nullptr);
    if (SUCCEEDED(hr)) hr = cadru->SetSize(static_cast<UINT>(img.latime), static_cast<UINT>(img.inaltime));
    WICPixelFormatGUID fmt = kBgra;
    if (SUCCEEDED(hr)) hr = cadru->SetPixelFormat(&fmt);
    if (FAILED(hr) || fmt != kBgra) return Eroare(eroare, "PNG frame", FAILED(hr) ? hr : E_FAIL);
    std::vector<std::uint32_t> opac(img.pixeli);
    for (std::uint32_t& p : opac) p |= 0xFF000000u;
    const UINT pas = static_cast<UINT>(img.latime) * 4;
    hr = cadru->WritePixels(static_cast<UINT>(img.inaltime), pas, pas * static_cast<UINT>(img.inaltime), reinterpret_cast<BYTE*>(opac.data()));
    if (SUCCEEDED(hr)) hr = cadru->Commit();
    if (SUCCEEDED(hr)) hr = enc->Commit();
    if (FAILED(hr)) return Eroare(eroare, "PNG write", hr);
    HGLOBAL mem = nullptr;
    hr = GetHGlobalFromStream(flux.p, &mem);
    STATSTG st{};
    if (SUCCEEDED(hr)) hr = flux->Stat(&st, STATFLAG_NONAME);
    if (FAILED(hr)) return Eroare(eroare, "PNG bytes", hr);
    const void* p = GlobalLock(mem);
    if (!p) return Eroare(eroare, "GlobalLock", E_FAIL);
    const auto* b = static_cast<const std::uint8_t*>(p);
    out.assign(b, b + static_cast<std::size_t>(st.cbSize.QuadPart));
    GlobalUnlock(mem);
    return true;
}

bool DecodificaPng(const std::uint8_t* date, std::size_t n, Imagine& out, std::string* eroare) {
    if (!date || n == 0 || n > 256u * 1024 * 1024) return Eroare(eroare, "no data", E_INVALIDARG);
    if (!PngIntreg(date, n)) return Eroare(eroare, "not a whole PNG (cut or damaged)", E_FAIL);
    Com<IWICImagingFactory> fab;
    HRESULT hr = CoCreateInstance(kFabricaWic, nullptr, CLSCTX_INPROC_SERVER, __uuidof(IWICImagingFactory), reinterpret_cast<void**>(&fab));
    if (FAILED(hr)) return Eroare(eroare, "WIC factory", hr);
    Com<IWICStream> flux;
    hr = fab->CreateStream(&flux);
    if (SUCCEEDED(hr)) hr = flux->InitializeFromMemory(const_cast<BYTE*>(date), static_cast<DWORD>(n));
    Com<IWICBitmapDecoder> dec;
    if (SUCCEEDED(hr)) hr = fab->CreateDecoderFromStream(flux.p, nullptr, WICDecodeMetadataCacheOnDemand, &dec);
    Com<IWICBitmapFrameDecode> cadru;
    if (SUCCEEDED(hr)) hr = dec->GetFrame(0, &cadru);
    Com<IWICFormatConverter> conv;
    if (SUCCEEDED(hr)) hr = fab->CreateFormatConverter(&conv);
    if (SUCCEEDED(hr)) hr = conv->Initialize(cadru.p, kPbgra, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom);
    UINT w = 0, h = 0;
    if (SUCCEEDED(hr)) hr = conv->GetSize(&w, &h);
    if (FAILED(hr) || w == 0 || h == 0 || w > 16384 || h > 16384) return Eroare(eroare, "PNG read", FAILED(hr) ? hr : E_FAIL);
    out.Redimensioneaza(static_cast<int>(w), static_cast<int>(h));
    hr = conv->CopyPixels(nullptr, w * 4, w * h * 4, reinterpret_cast<BYTE*>(out.pixeli.data()));
    if (FAILED(hr)) return Eroare(eroare, "PNG pixels", hr);
    return true;
}

}  // namespace aero::gfx
