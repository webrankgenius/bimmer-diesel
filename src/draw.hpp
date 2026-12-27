// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "telemetry.hpp"

namespace diesel {
typedef uint32_t Color;
enum Align { Start, Center, End };
struct Canvas {
    uint32_t *pixels;
    int width, height;

    void fill(int x, int y, int w, int h, Color c);
    void gradient(int x, int y, int w, int h, Color a, Color b);
    void pixel(int x, int y, Color c, int alpha);
    void line(float x, float y, float x1, float y1, float thickness, Color c);
    void circle(float x, float y, float r, Color c, float stroke = 0);
    void box(int x, int y, int w, int h, int r, Color c);
    void text(int x, int baseline, int size, Color c, const char *str,
              Align align = Start, bool bold = false, int limit = 0);
    int measure(int size, const char *str, bool bold = false) const;
};
Color mix(Color a, Color b, int alpha);
void number(char *out, float value, int decimals = 0, bool showPlus = false,
            bool comma = false);
void render(uint32_t *pixels, const State &s, const Snapshot &data, uint32_t now, const Telemetry *history = NULL);
void renderFuel(Canvas canvas, const State &s, const Snapshot &data, uint32_t now, const Telemetry *history);
void icon(uint32_t *pixels);
} // namespace diesel
