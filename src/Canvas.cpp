#include "Canvas.h"
#include <algorithm>
#include <cmath>

namespace CalendarFlyout {

namespace {
    inline float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

    // Smoothstep analytic coverage from signed distance (negative = inside)
    // Produces silky-smooth, staircase-free curves and diagonal strokes.
    inline float Coverage(float d) {
        const float t = Clamp01((0.58f - d) / 1.16f);
        return t * t * (3.0f - 2.0f * t);
    }

    inline float SdRoundRect(float px, float py, float cx, float cy, float hx, float hy, float r) {
        const float qx = std::fabs(px - cx) - (hx - r);
        const float qy = std::fabs(py - cy) - (hy - r);
        const float ox = std::max(qx, 0.0f);
        const float oy = std::max(qy, 0.0f);
        return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - r;
    }

    // Source-over blend of a straight-alpha color into a premultiplied BGRA pixel.
    inline void BlendPixel(uint32_t& d, float r, float g, float b, float a) {
        if (a <= 0.0005f) return;
        if (a > 1.0f) a = 1.0f;
        const float inv = 1.0f - a;
        const float db = static_cast<float>(d & 0xFFu);
        const float dg = static_cast<float>((d >> 8) & 0xFFu);
        const float dr = static_cast<float>((d >> 16) & 0xFFu);
        const float da = static_cast<float>(d >> 24);
        const uint32_t ob = static_cast<uint32_t>(b * a * 255.0f + db * inv + 0.5f);
        const uint32_t og = static_cast<uint32_t>(g * a * 255.0f + dg * inv + 0.5f);
        const uint32_t orr = static_cast<uint32_t>(r * a * 255.0f + dr * inv + 0.5f);
        const uint32_t oa = static_cast<uint32_t>(a * 255.0f + da * inv + 0.5f);
        d = (std::min(oa, 255u) << 24) | (std::min(orr, 255u) << 16) | (std::min(og, 255u) << 8) | std::min(ob, 255u);
    }
}

Canvas::~Canvas() {
    Release();
}

bool Canvas::Resize(int width, int height) {
    if (width <= 0 || height <= 0) return false;
    if (m_bits && width == m_w && height == m_h) return true;
    Release();

    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = width;
    bi.bmiHeader.biHeight = -height; // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    m_dc = CreateCompatibleDC(nullptr);
    if (!m_dc) return false;
    void* bits = nullptr;
    m_bmp = CreateDIBSection(m_dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!m_bmp || !bits) {
        DeleteDC(m_dc);
        m_dc = nullptr;
        m_bmp = nullptr;
        return false;
    }
    m_oldBmp = SelectObject(m_dc, m_bmp);
    m_bits = static_cast<uint32_t*>(bits);
    m_w = width;
    m_h = height;
    ResetClip();
    return true;
}

void Canvas::Release() {
    if (m_dc) {
        if (m_oldBmp) SelectObject(m_dc, m_oldBmp);
        DeleteDC(m_dc);
    }
    if (m_bmp) DeleteObject(m_bmp);
    m_dc = nullptr;
    m_bmp = nullptr;
    m_oldBmp = nullptr;
    m_bits = nullptr;
    m_w = m_h = 0;
    m_cx0 = m_cy0 = m_cx1 = m_cy1 = 0;
}

void Canvas::SetClip(float l, float t, float r, float b) {
    m_cx0 = std::clamp(static_cast<int>(std::floor(l)), 0, m_w);
    m_cy0 = std::clamp(static_cast<int>(std::floor(t)), 0, m_h);
    m_cx1 = std::clamp(static_cast<int>(std::ceil(r)), 0, m_w);
    m_cy1 = std::clamp(static_cast<int>(std::ceil(b)), 0, m_h);
}

void Canvas::ResetClip() {
    m_cx0 = 0;
    m_cy0 = 0;
    m_cx1 = m_w;
    m_cy1 = m_h;
}

template <typename Fn>
void Canvas::Raster(float l, float t, float r, float b, Fn&& fn) {
    if (!m_bits) return;
    const int x0 = std::max(m_cx0, static_cast<int>(std::floor(l)) - 1);
    const int y0 = std::max(m_cy0, static_cast<int>(std::floor(t)) - 1);
    const int x1 = std::min(m_cx1, static_cast<int>(std::ceil(r)) + 1);
    const int y1 = std::min(m_cy1, static_cast<int>(std::ceil(b)) + 1);
    for (int y = y0; y < y1; ++y) {
        uint32_t* row = m_bits + static_cast<size_t>(y) * m_w;
        const float py = static_cast<float>(y) + 0.5f;
        for (int x = x0; x < x1; ++x) {
            fn(row[x], static_cast<float>(x) + 0.5f, py);
        }
    }
}

void Canvas::Clear(const RgbaColor& c) {
    if (!m_bits) return;
    const float a = Clamp01(c.a);
    const uint32_t pa = static_cast<uint32_t>(a * 255.0f + 0.5f);
    const uint32_t pr = static_cast<uint32_t>(Clamp01(c.r) * a * 255.0f + 0.5f);
    const uint32_t pg = static_cast<uint32_t>(Clamp01(c.g) * a * 255.0f + 0.5f);
    const uint32_t pb = static_cast<uint32_t>(Clamp01(c.b) * a * 255.0f + 0.5f);
    const uint32_t v = (pa << 24) | (pr << 16) | (pg << 8) | pb;
    std::fill(m_bits, m_bits + static_cast<size_t>(m_w) * m_h, v);
}

void Canvas::FillRect(float l, float t, float r, float b, const RgbaColor& c, float alpha) {
    const float a0 = c.a * alpha;
    if (a0 <= 0.001f) return;
    Raster(l, t, r, b, [&](uint32_t& px, float x, float y) {
        const float kx = Clamp01(std::min(x - l + 0.5f, r - x + 0.5f));
        const float ky = Clamp01(std::min(y - t + 0.5f, b - y + 0.5f));
        BlendPixel(px, c.r, c.g, c.b, a0 * kx * ky);
    });
}

void Canvas::FillRoundRect(float l, float t, float r, float b, float radius, const RgbaColor& c, float alpha) {
    const float a0 = c.a * alpha;
    if (a0 <= 0.001f || r <= l || b <= t) return;
    const float cx = (l + r) * 0.5f, cy = (t + b) * 0.5f;
    const float hx = (r - l) * 0.5f, hy = (b - t) * 0.5f;
    const float rr = std::clamp(radius, 0.0f, std::min(hx, hy));
    Raster(l, t, r, b, [&](uint32_t& px, float x, float y) {
        const float k = Coverage(SdRoundRect(x, y, cx, cy, hx, hy, rr));
        if (k > 0.0f) BlendPixel(px, c.r, c.g, c.b, a0 * k);
    });
}

void Canvas::StrokeRoundRect(float l, float t, float r, float b, float radius, float width, const RgbaColor& c, float alpha) {
    const float a0 = c.a * alpha;
    if (a0 <= 0.001f || r <= l || b <= t) return;
    const float cx = (l + r) * 0.5f, cy = (t + b) * 0.5f;
    const float hx = (r - l) * 0.5f, hy = (b - t) * 0.5f;
    const float rr = std::clamp(radius, 0.0f, std::min(hx, hy));
    const float hw = width * 0.5f;
    Raster(l - hw, t - hw, r + hw, b + hw, [&](uint32_t& px, float x, float y) {
        const float k = Coverage(std::fabs(SdRoundRect(x, y, cx, cy, hx, hy, rr)) - hw);
        if (k > 0.0f) BlendPixel(px, c.r, c.g, c.b, a0 * k);
    });
}

void Canvas::StrokeRoundRectGradient(float l, float t, float r, float b, float radius, float width,
                                     const RgbaColor& top, const RgbaColor& bottom, float alpha) {
    if (r <= l || b <= t) return;
    const float cx = (l + r) * 0.5f, cy = (t + b) * 0.5f;
    const float hx = (r - l) * 0.5f, hy = (b - t) * 0.5f;
    const float rr = std::clamp(radius, 0.0f, std::min(hx, hy));
    const float hw = width * 0.5f;
    const float span = std::max(1.0f, b - t);
    Raster(l - hw, t - hw, r + hw, b + hw, [&](uint32_t& px, float x, float y) {
        const float k = Coverage(std::fabs(SdRoundRect(x, y, cx, cy, hx, hy, rr)) - hw);
        if (k <= 0.0f) return;
        // Ease the gradient so the specular highlight concentrates near the top edge.
        float f = Clamp01((y - t) / span);
        f = std::sqrt(f);
        const float cr = top.r + (bottom.r - top.r) * f;
        const float cg = top.g + (bottom.g - top.g) * f;
        const float cb = top.b + (bottom.b - top.b) * f;
        const float ca = top.a + (bottom.a - top.a) * f;
        BlendPixel(px, cr, cg, cb, ca * alpha * k);
    });
}

void Canvas::FillCircle(float cx, float cy, float radius, const RgbaColor& c, float alpha) {
    const float a0 = c.a * alpha;
    if (a0 <= 0.001f || radius <= 0.0f) return;
    Raster(cx - radius, cy - radius, cx + radius, cy + radius, [&](uint32_t& px, float x, float y) {
        const float dx = x - cx, dy = y - cy;
        const float k = Coverage(std::sqrt(dx * dx + dy * dy) - radius);
        if (k > 0.0f) BlendPixel(px, c.r, c.g, c.b, a0 * k);
    });
}

void Canvas::StrokeCircle(float cx, float cy, float radius, float width, const RgbaColor& c, float alpha) {
    const float a0 = c.a * alpha;
    if (a0 <= 0.001f || radius <= 0.0f) return;
    const float hw = width * 0.5f;
    Raster(cx - radius - hw, cy - radius - hw, cx + radius + hw, cy + radius + hw, [&](uint32_t& px, float x, float y) {
        const float dx = x - cx, dy = y - cy;
        const float k = Coverage(std::fabs(std::sqrt(dx * dx + dy * dy) - radius) - hw);
        if (k > 0.0f) BlendPixel(px, c.r, c.g, c.b, a0 * k);
    });
}

void Canvas::DrawSegment(float x0, float y0, float x1, float y1, float width, const RgbaColor& c, float alpha) {
    const float a0 = c.a * alpha;
    if (a0 <= 0.001f || width <= 0.0f) return;
    const float hw = width * 0.5f;
    const float vx = x1 - x0;
    const float vy = y1 - y0;
    const float len2 = vx * vx + vy * vy;
    const float minX = std::min(x0, x1) - hw;
    const float maxX = std::max(x0, x1) + hw;
    const float minY = std::min(y0, y1) - hw;
    const float maxY = std::max(y0, y1) + hw;
    Raster(minX, minY, maxX, maxY, [&](uint32_t& px, float x, float y) {
        float t = 0.0f;
        if (len2 > 1e-6f) {
            t = Clamp01(((x - x0) * vx + (y - y0) * vy) / len2);
        }
        const float dx = x - (x0 + vx * t);
        const float dy = y - (y0 + vy * t);
        const float k = Coverage(std::sqrt(dx * dx + dy * dy) - hw);
        if (k > 0.0f) BlendPixel(px, c.r, c.g, c.b, a0 * k);
    });
}

void Canvas::FillGlow(float cx, float cy, float radius, const RgbaColor& c, float alpha) {
    const float a0 = c.a * alpha;
    if (a0 <= 0.001f || radius <= 0.0f) return;
    const float inv = 1.0f / radius;
    Raster(cx - radius, cy - radius, cx + radius, cy + radius, [&](uint32_t& px, float x, float y) {
        const float dx = x - cx, dy = y - cy;
        const float f = 1.0f - std::sqrt(dx * dx + dy * dy) * inv;
        if (f <= 0.0f) return;
        BlendPixel(px, c.r, c.g, c.b, a0 * f * f * (3.0f - 2.0f * f));
    });
}

void Canvas::FillLiquidSheen(float width, float height, const RgbaColor& sheenTop, float alpha) {
    const float a0 = sheenTop.a * alpha;
    if (a0 <= 0.001f || width <= 0.0f || height <= 0.0f) return;
    const float sheenH = height * 0.42f;
    const float invW = 1.0f / width;
    const float invH = 1.0f / sheenH;
    Raster(0.0f, 0.0f, width, sheenH, [&](uint32_t& px, float x, float y) {
        // Subtle diagonal liquid-glass reflection strongest at top-left, fading smoothly to zero
        const float fy = Clamp01(1.0f - y * invH);
        const float fx = 0.65f + 0.35f * (1.0f - x * invW);
        const float k = fy * fy * (3.0f - 2.0f * fy) * fx;
        if (k > 0.001f) {
            BlendPixel(px, sheenTop.r, sheenTop.g, sheenTop.b, a0 * k);
        }
    });
}

void Canvas::FillHairlineFade(float l, float t, float r, float b, const RgbaColor& c, float alpha) {
    const float a0 = c.a * alpha;
    if (a0 <= 0.001f || r <= l) return;
    const float w = r - l;
    Raster(l, t, r, b, [&](uint32_t& px, float x, float y) {
        const float ky = Clamp01(std::min(y - t + 0.5f, b - y + 0.5f));
        const float f = 1.0f - std::fabs(2.0f * (x - l) / w - 1.0f);
        const float kx = Clamp01(f * 2.2f);
        BlendPixel(px, c.r, c.g, c.b, a0 * ky * kx * kx * (3.0f - 2.0f * kx));
    });
}

void Canvas::BlendCoverage(const uint8_t* bits, int stride, bool topDown, int srcHeight,
                           int x0, int y0, int x1, int y1, const RgbaColor& c, float alpha) {
    if (!m_bits || !bits) return;
    const float a0 = c.a * alpha;
    if (a0 <= 0.001f) return;
    x0 = std::max(x0, m_cx0);
    y0 = std::max(y0, m_cy0);
    x1 = std::min(x1, m_cx1);
    y1 = std::min(y1, m_cy1);
    const float k255 = 1.0f / (255.0f * 3.0f);
    for (int y = y0; y < y1; ++y) {
        if (y >= srcHeight) break;
        const uint8_t* src = topDown ? bits + static_cast<size_t>(y) * stride
                                     : bits + static_cast<size_t>(srcHeight - 1 - y) * stride;
        uint32_t* row = m_bits + static_cast<size_t>(y) * m_w;
        for (int x = x0; x < x1; ++x) {
            const uint8_t* p = src + x * 4;
            const unsigned sum = static_cast<unsigned>(p[0]) + p[1] + p[2];
            if (sum == 0) continue;
            BlendPixel(row[x], c.r, c.g, c.b, a0 * static_cast<float>(sum) * k255);
        }
    }
}

} // namespace CalendarFlyout
