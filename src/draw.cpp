// SPDX-License-Identifier: MPL-2.0
#include "draw.hpp"

namespace diesel {
namespace {
struct Glyph {
    uint16_t code;
    uint8_t size;
    int8_t x, y;
    uint8_t w, h;
    uint16_t advance;
    uint32_t offset;
};
#include "font.inc"

int nextCode(const char *&s) {
    unsigned cp = uint8_t(*s++);
    if (cp >= 0xc0) {
        const int n = (cp < 0xe0) ? 1 : 2;
        cp &= (n == 1) ? 31 : 15;
        for (int i = 0; i < n; ++i) {
            if ((uint8_t(*s) & 0xc0) != 0x80) return '?';
            cp = (cp << 6) | (uint8_t(*s++) & 63);
        }
    }
    return int(cp);
}

const Glyph &glyph(int cp, int size, bool bold) {
    const int normal = bold ? 40 : 34;
    if (size >= 51) {
        for (int i = int(sizeof(glyphs) / sizeof(*glyphs)) - 1; i >= 0 && glyphs[i].size == 96; --i)
            if (glyphs[i].code == cp) return glyphs[i];
    }
    for (unsigned i = 0; i < sizeof(glyphs) / sizeof(*glyphs); ++i)
        if (glyphs[i].code == cp && glyphs[i].size == normal) return glyphs[i];
    return glyphs['?' - 32];
}
int mask(uint32_t pos) {
    const int byte = masks[pos >> 1];
    return ((byte >> ((pos & 1) * 4)) & 15) * 17;
}
int smaller(int x, int y) { return x < y ? x : y; }
int larger(int x, int y) { return x > y ? x : y; }
} // namespace

Color mix(Color a, Color b, int alpha) {
    if (alpha >= 255) return b | 0xff000000u;
    if (alpha <= 0) return a | 0xff000000u;
    const unsigned f = unsigned(alpha), k = 256 - f;
    const unsigned rb = (((a & 0xff00ff) * k + (b & 0xff00ff) * f) >> 8) & 0xff00ff;
    const unsigned g = (((a & 0xff00) * k + (b & 0xff00) * f) >> 8) & 0xff00;
    return 0xff000000u | rb | g;
}

void Canvas::fill(int x, int y, int w, int h, Color c) {
    const int endx = smaller(width, x + w), endy = smaller(height, y + h);
    x = larger(x, 0);
    if (x >= endx) return;
    for (int j = larger(y, 0); j < endy; ++j) {
        uint32_t *row = pixels + j * width;
        for (int i = x; i < endx; ++i) row[i] = c | 0xff000000u;
    }
}

void Canvas::gradient(int x, int y, int w, int h, Color a, Color b) {
    for (int j = 0; j < h; ++j) fill(x, y + j, w, 1, mix(a, b, j * 255 / h));
}

void Canvas::pixel(int x, int y, Color c, int alpha) {
    if (unsigned(x) >= unsigned(width) || unsigned(y) >= unsigned(height) || alpha <= 0) return;
    uint32_t &dest = pixels[y * width + x];
    dest = mix(dest, c, alpha);
}

void Canvas::line(float x, float y, float x1, float y1, float thickness, Color c) {
    const float r = thickness * .5f + .5f;
    const float dx = x1 - x, dy = y1 - y;
    const float len2 = dx*dx + dy*dy;
    const float inv = len2 > 0 ? 1 / len2 : 0;
    const int x0 = int((x1 > x ? x : x1) - r);
    const int x2 = int((x1 > x ? x1 : x) + r);
    const int y0 = int((y1 > y ? y : y1) - r);
    const int y2 = int((y1 > y ? y1 : y) + r);
    for (int j = y0; j <= y2; ++j) {
        for (int i = x0; i <= x2; ++i) {
            float t = ((i - x) * dx + (j - y) * dy) * inv;
            if (t < 0) t = 0;
            if (t > 1) t = 1;
            const float ox = i - x - t * dx, oy = j - y - t * dy;
            const float d2 = ox*ox + oy*oy;
            if (d2 < r*r) pixel(i, j, c, int((r - __builtin_sqrtf(d2)) * 255));
        }
    }
}

void Canvas::circle(float x, float y, float r, Color c, float stroke) {
    for (int j = int(y - r - 1); j <= int(y + r + 1); ++j) {
        for (int i = int(x - r - 1); i <= int(x + r + 1); ++i) {
            const float d = __builtin_sqrtf((i-x)*(i-x) + (j-y)*(j-y));
            float a = r + .5f - d;
            if (stroke > 0 && a > stroke) a = stroke + 1 - a;
            if (a > 0) pixel(i, j, c, int(255*a));
        }
    }
}

void Canvas::box(int x, int y, int w, int h, int r, Color c) {
    fill(x+r, y, w-2*r, h, c);
    fill(x, y+r, w, h-2*r, c);
    for (int a = 0; a <= 1; ++a)
        for (int b = 0; b <= 1; ++b)
            circle(x + (a ? w-1-r : r), y + (b ? h-1-r : r), r, c);
}

int Canvas::measure(int size, const char *str, bool bold) const {
    float w = 0;
    while (*str) {
        const Glyph &g = glyph(nextCode(str), size, bold);
        w += float(g.advance) * size / (16 * g.size);
    }
    return int(w + .5f);
}

void Canvas::text(int x, int baseline, int size, Color c, const char *str,
                  Align align, bool bold, int limit) {
    int w = measure(size, str, bold);
    while (limit > 0 && w > limit && size > 12) w = measure(--size, str, bold);
    float pen = float(x - (align == Center ? w/2 : align == End ? w : 0));
    while (*str) {
        const Glyph &g = glyph(nextCode(str), size, bold);
        const float k = float(size) / g.size;
        const float left = pen + g.x*k;
        const float top = float(baseline) + g.y*k;
        for (int j = int(top); j < int(top + g.h*k) + 1; ++j) {
            float sy = (j + .5f - top) / k - .5f;
            if (sy < 0 || sy >= g.h - 1) continue;
            const int iy = int(sy), fy = int((sy - iy) * 256);
            for (int i = int(left); i < int(left + g.w*k) + 1; ++i) {
                float sx = (i + .5f - left) / k - .5f;
                if (sx < 0 || sx >= g.w - 1) continue;
                const int ix = int(sx), fx = int((sx - ix) * 256);
                const uint32_t p = g.offset + iy * g.w + ix;
                const int a = mask(p) * (256 - fx) + mask(p+1) * fx;
                const int b = mask(p+g.w) * (256 - fx) + mask(p+g.w+1) * fx;
                pixel(i, j, c, (a * (256 - fy) + b * fy) >> 16);
            }
        }
        pen += g.advance * k / 16;
    }
}

void number(char *out, float value, int decimals, bool showPlus, bool comma) {
    if (decimals < 0 || decimals > 2 || !(value >= -10000000 && value <= 10000000)) {
        out[0] = '-'; out[1] = 0;
        return;
    }
    const int factor = decimals == 2 ? 100 : decimals == 1 ? 10 : 1;
    unsigned n = unsigned((value < 0 ? -value : value) * factor + .5f);
    if (value < 0 && n) *out++ = '-';
    else if (showPlus && n) *out++ = '+';
    char temp[20];
    int p = 0;
    do {
        if (decimals && p == decimals) temp[p++] = comma ? ',' : '.';
        temp[p++] = char('0' + n % 10);
        n /= 10;
    } while (n || p <= decimals);
    while (p > 0) *out++ = temp[--p];
    *out = 0;
}
} // namespace diesel
