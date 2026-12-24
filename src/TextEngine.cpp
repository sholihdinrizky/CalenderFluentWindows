#include "TextEngine.h"
#include <dwrite_1.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace CalendarFlyout {

namespace {
    template <typename T>
    void SafeRelease(T*& p) {
        if (p) {
            p->Release();
            p = nullptr;
        }
    }
}

// Minimal IDWriteTextRenderer that forwards glyph runs to a bitmap render target.
class GlyphRenderer final : public IDWriteTextRenderer {
public:
    GlyphRenderer(IDWriteBitmapRenderTarget* target, IDWriteRenderingParams* params)
        : m_target(target), m_params(params) {}

    void SetTarget(IDWriteBitmapRenderTarget* target) { m_target = target; }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IDWritePixelSnapping) ||
            riid == __uuidof(IDWriteTextRenderer)) {
            *ppv = static_cast<IDWriteTextRenderer*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(InterlockedIncrement(&m_ref)); }
    ULONG STDMETHODCALLTYPE Release() override {
        const LONG r = InterlockedDecrement(&m_ref);
        if (r == 0) delete this;
        return static_cast<ULONG>(r);
    }

    HRESULT STDMETHODCALLTYPE IsPixelSnappingDisabled(void*, BOOL* isDisabled) override {
        *isDisabled = FALSE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetCurrentTransform(void*, DWRITE_MATRIX* m) override {
        m->m11 = 1.0f; m->m12 = 0.0f; m->m21 = 0.0f; m->m22 = 1.0f; m->dx = 0.0f; m->dy = 0.0f;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPixelsPerDip(void*, FLOAT* ppd) override {
        *ppd = 1.0f;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DrawGlyphRun(void*, FLOAT x, FLOAT y, DWRITE_MEASURING_MODE mode,
                                           const DWRITE_GLYPH_RUN* run,
                                           const DWRITE_GLYPH_RUN_DESCRIPTION*, IUnknown*) override {
        if (!m_target) return E_FAIL;
        return m_target->DrawGlyphRun(x, y, mode, run, m_params, RGB(255, 255, 255), nullptr);
    }
    HRESULT STDMETHODCALLTYPE DrawUnderline(void*, FLOAT, FLOAT, const DWRITE_UNDERLINE*, IUnknown*) override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DrawStrikethrough(void*, FLOAT, FLOAT, const DWRITE_STRIKETHROUGH*, IUnknown*) override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DrawInlineObject(void* ctx, FLOAT x, FLOAT y, IDWriteInlineObject* obj,
                                               BOOL sideways, BOOL rtl, IUnknown* effect) override {
        // Needed for the ellipsis trimming sign.
        return obj ? obj->Draw(ctx, this, x, y, sideways, rtl, effect) : E_INVALIDARG;
    }

private:
    LONG m_ref{1};
    IDWriteBitmapRenderTarget* m_target{nullptr};
    IDWriteRenderingParams* m_params{nullptr};
};

TextEngine::~TextEngine() {
    ReleaseSurface();
    if (m_renderer) {
        m_renderer->Release();
        m_renderer = nullptr;
    }
    SafeRelease(m_params);
    SafeRelease(m_interop);
    SafeRelease(m_factory);
}

bool TextEngine::Init() {
    if (m_factory) return true;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   reinterpret_cast<IUnknown**>(&m_factory))) || !m_factory) {
        return false;
    }
    if (FAILED(m_factory->GetGdiInterop(&m_interop)) || !m_interop) return false;

    // Grayscale, natural symmetric (vertical + horizontal smoothing) for the
    // smoothest possible glyph edges on translucent backgrounds.
    m_factory->CreateCustomRenderingParams(1.8f, 0.6f, 0.0f, DWRITE_PIXEL_GEOMETRY_FLAT,
                                           DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC, &m_params);
    m_renderer = new GlyphRenderer(nullptr, m_params);
    return true;
}

bool TextEngine::HasFamily(const wchar_t* family) const {
    if (!m_factory) return false;
    IDWriteFontCollection* sys = nullptr;
    if (FAILED(m_factory->GetSystemFontCollection(&sys, FALSE)) || !sys) return false;
    UINT32 index = 0;
    BOOL exists = FALSE;
    sys->FindFamilyName(family, &index, &exists);
    sys->Release();
    return exists != FALSE;
}

IDWriteTextFormat* TextEngine::CreateFormat(const wchar_t* family, DWRITE_FONT_WEIGHT weight, float pixelSize,
                                            DWRITE_TEXT_ALIGNMENT hAlign, DWRITE_PARAGRAPH_ALIGNMENT vAlign,
                                            bool ellipsis) const {
    if (!m_factory) return nullptr;
    IDWriteTextFormat* fmt = nullptr;
    if (FAILED(m_factory->CreateTextFormat(family, nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
                                           DWRITE_FONT_STRETCH_NORMAL, pixelSize, L"en-us", &fmt)) || !fmt) {
        return nullptr;
    }
    fmt->SetTextAlignment(hAlign);
    fmt->SetParagraphAlignment(vAlign);
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    if (ellipsis) {
        DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
        IDWriteInlineObject* sign = nullptr;
        if (SUCCEEDED(m_factory->CreateEllipsisTrimmingSign(fmt, &sign)) && sign) {
            fmt->SetTrimming(&trim, sign);
            sign->Release();
        }
    }
    return fmt;
}

bool TextEngine::RefreshSurfaceBits() {
    m_bits = nullptr;
    if (!m_target) return false;
    HDC dc = m_target->GetMemoryDC();
    HBITMAP bmp = static_cast<HBITMAP>(GetCurrentObject(dc, OBJ_BITMAP));
    DIBSECTION ds{};
    if (!bmp || GetObjectW(bmp, sizeof(ds), &ds) != sizeof(ds) || !ds.dsBm.bmBits) return false;
    m_bits = static_cast<uint8_t*>(ds.dsBm.bmBits);
    m_stride = ds.dsBm.bmWidthBytes;
    // IDWriteBitmapRenderTarget always stores rows top-down in memory
    m_topDown = true;
    return true;
}

bool TextEngine::EnsureSurface(int width, int height) {
    if (!m_interop || width <= 0 || height <= 0) return false;
    if (m_target && width == m_w && height == m_h && m_bits) return true;

    if (!m_target) {
        if (FAILED(m_interop->CreateBitmapRenderTarget(nullptr, width, height, &m_target)) || !m_target) {
            return false;
        }
        m_target->SetPixelsPerDip(1.0f);
        IDWriteBitmapRenderTarget1* target1 = nullptr;
        if (SUCCEEDED(m_target->QueryInterface(__uuidof(IDWriteBitmapRenderTarget1),
                                               reinterpret_cast<void**>(&target1))) && target1) {
            target1->SetTextAntialiasMode(DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE);
            target1->Release();
        }
        if (m_renderer) m_renderer->SetTarget(m_target);
    } else if (FAILED(m_target->Resize(width, height))) {
        return false;
    }
    m_w = width;
    m_h = height;
    return RefreshSurfaceBits();
}

void TextEngine::ReleaseSurface() {
    if (m_renderer) m_renderer->SetTarget(nullptr);
    SafeRelease(m_target);
    m_bits = nullptr;
    m_w = m_h = 0;
}

void TextEngine::Draw(Canvas& canvas, const wchar_t* text, UINT32 length, IDWriteTextFormat* format,
                      float l, float t, float r, float b, const RgbaColor& color, float alpha) {
    if (!m_factory || !m_target || !m_bits || !format || !text || length == 0) return;
    if (color.a * alpha <= 0.002f) return;

    IDWriteTextLayout* layout = nullptr;
    if (FAILED(m_factory->CreateTextLayout(text, length, format, std::max(1.0f, r - l),
                                           std::max(1.0f, b - t), &layout)) || !layout) {
        return;
    }

    DWRITE_OVERHANG_METRICS ov{};
    layout->GetOverhangMetrics(&ov);
    const int x0 = std::clamp(static_cast<int>(std::floor(l - std::max(0.0f, ov.left))) - 2, 0, m_w);
    const int y0 = std::clamp(static_cast<int>(std::floor(t - std::max(0.0f, ov.top))) - 2, 0, m_h);
    const int x1 = std::clamp(static_cast<int>(std::ceil(r + std::max(0.0f, ov.right))) + 2, 0, m_w);
    const int y1 = std::clamp(static_cast<int>(std::ceil(b + std::max(0.0f, ov.bottom))) + 2, 0, m_h);
    if (x1 <= x0 || y1 <= y0) {
        layout->Release();
        return;
    }

    for (int y = y0; y < y1; ++y) {
        uint8_t* row = m_topDown ? m_bits + static_cast<size_t>(y) * m_stride
                                 : m_bits + static_cast<size_t>(m_h - 1 - y) * m_stride;
        std::memset(row + x0 * 4, 0, static_cast<size_t>(x1 - x0) * 4);
    }

    layout->Draw(nullptr, m_renderer, l, t);
    layout->Release();
    GdiFlush();

    canvas.BlendCoverage(m_bits, m_stride, m_topDown, m_h, x0, y0, x1, y1, color, alpha);
}

float TextEngine::MeasureWidth(const wchar_t* text, UINT32 length, IDWriteTextFormat* format) const {
    if (!m_factory || !format || !text || length == 0) return 0.0f;
    IDWriteTextLayout* layout = nullptr;
    if (FAILED(m_factory->CreateTextLayout(text, length, format, 4096.0f, 512.0f, &layout)) || !layout) {
        return 0.0f;
    }
    DWRITE_TEXT_METRICS tm{};
    layout->GetMetrics(&tm);
    layout->Release();
    return tm.width;
}

} // namespace CalendarFlyout
