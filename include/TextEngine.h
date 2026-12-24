#pragma once

#include <windows.h>
#include <dwrite.h>
#include <cstdint>
#include "Canvas.h"

namespace CalendarFlyout {

class GlyphRenderer;

// DirectWrite text rendered through the GDI-interop bitmap render target
// (pure CPU, grayscale natural-symmetric anti-aliasing), then composited as
// a coverage mask onto the Canvas so text blends correctly over glass.
class TextEngine {
public:
    TextEngine() = default;
    ~TextEngine();
    TextEngine(const TextEngine&) = delete;
    TextEngine& operator=(const TextEngine&) = delete;

    bool Init();
    bool HasFamily(const wchar_t* family) const;

    IDWriteTextFormat* CreateFormat(const wchar_t* family, DWRITE_FONT_WEIGHT weight, float pixelSize,
                                    DWRITE_TEXT_ALIGNMENT hAlign, DWRITE_PARAGRAPH_ALIGNMENT vAlign,
                                    bool ellipsis = false) const;

    bool EnsureSurface(int width, int height);
    void ReleaseSurface();

    void Draw(Canvas& canvas, const wchar_t* text, UINT32 length, IDWriteTextFormat* format,
              float l, float t, float r, float b, const RgbaColor& color, float alpha);
    float MeasureWidth(const wchar_t* text, UINT32 length, IDWriteTextFormat* format) const;

private:
    bool RefreshSurfaceBits();

    IDWriteFactory* m_factory{nullptr};
    IDWriteGdiInterop* m_interop{nullptr};
    IDWriteRenderingParams* m_params{nullptr};
    IDWriteBitmapRenderTarget* m_target{nullptr};
    GlyphRenderer* m_renderer{nullptr};

    uint8_t* m_bits{nullptr};
    int m_stride{0};
    int m_w{0};
    int m_h{0};
    bool m_topDown{true};
};

} // namespace CalendarFlyout
