#pragma once

#include <windows.h>
#include <cstdint>
#include "ThemeManager.h"

namespace CalendarFlyout {

// Lightweight CPU canvas with analytic (signed-distance) anti-aliasing.
// Pixels are 32-bit premultiplied BGRA stored in a top-down DIB section,
// so the result can be presented directly onto a DWM glass surface.
// No Direct3D / Direct2D device is created, keeping memory usage tiny.
class Canvas {
public:
    Canvas() = default;
    ~Canvas();
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;

    bool Resize(int width, int height);
    void Release();

    int Width() const { return m_w; }
    int Height() const { return m_h; }
    HDC Dc() const { return m_dc; }
    bool IsValid() const { return m_bits != nullptr; }

    void SetClip(float l, float t, float r, float b);
    void ResetClip();

    void Clear(const RgbaColor& c);
    void FillRect(float l, float t, float r, float b, const RgbaColor& c, float alpha = 1.0f);
    void FillRoundRect(float l, float t, float r, float b, float radius, const RgbaColor& c, float alpha = 1.0f);
    void StrokeRoundRect(float l, float t, float r, float b, float radius, float width, const RgbaColor& c, float alpha = 1.0f);
    void StrokeRoundRectGradient(float l, float t, float r, float b, float radius, float width,
                                 const RgbaColor& top, const RgbaColor& bottom, float alpha = 1.0f);
    void FillCircle(float cx, float cy, float radius, const RgbaColor& c, float alpha = 1.0f);
    void StrokeCircle(float cx, float cy, float radius, float width, const RgbaColor& c, float alpha = 1.0f);
    void DrawSegment(float x0, float y0, float x1, float y1, float width, const RgbaColor& c, float alpha = 1.0f);
    void FillGlow(float cx, float cy, float radius, const RgbaColor& c, float alpha = 1.0f);
    void FillLiquidSheen(float width, float height, const RgbaColor& sheenTop, float alpha = 1.0f);
    void FillHairlineFade(float l, float t, float r, float b, const RgbaColor& c, float alpha = 1.0f);

    // Blends an 8-bit coverage mask (taken from a 32bpp text surface) with a solid color.
    void BlendCoverage(const uint8_t* bits, int stride, bool topDown, int srcHeight,
                       int x0, int y0, int x1, int y1, const RgbaColor& c, float alpha);

private:
    template <typename Fn>
    void Raster(float l, float t, float r, float b, Fn&& fn);

    HDC m_dc{nullptr};
    HBITMAP m_bmp{nullptr};
    HGDIOBJ m_oldBmp{nullptr};
    uint32_t* m_bits{nullptr};
    int m_w{0};
    int m_h{0};
    int m_cx0{0}, m_cy0{0}, m_cx1{0}, m_cy1{0};
};

} // namespace CalendarFlyout
