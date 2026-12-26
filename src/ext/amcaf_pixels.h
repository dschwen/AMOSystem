// The pixels of AMOS's screens, for AMCAF's commands that go over them one at a time
#pragma once

#include "ext/amcaf.h"

namespace amos::amcaf {

// A pixel's bit in a bitplane, by its number in the screen (0 the top left one). Outside of the screen, which
// limits larger than it allow, nothing is read or changed (the library wrote there)
struct Pixels {
    const Screen *screen;
    uint32_t count;
    explicit Pixels(const Screen *s) : screen(s), count(uint32_t(s->EcTx) * s->EcTy) {}

    uint32_t at(int32_t x, int32_t y) const { return uint32_t(uint16_t(y)) * screen->EcTx + uint32_t(x); }
    void set(int plane, uint32_t pixel, bool on) const
    {
        if (pixel >= count)
            return;
        uint8_t &b = ptr<uint8_t>(screen->EcLogic[plane])[pixel >> 3];
        uint8_t bit = uint8_t(0x80 >> (pixel & 7));
        b = uint8_t(on ? b | bit : b & ~bit);
    }
    void colour(int planes, uint32_t pixel, uint8_t c) const
    {
        for (int p = 0; p < planes; p++)
            set(p, pixel, c >> p & 1);
    }
    uint8_t colour(int planes, uint32_t pixel) const
    {
        uint8_t c = 0;
        if (pixel < count)
            for (int p = 0; p < planes; p++)
                if (ptr<uint8_t>(screen->EcLogic[p])[pixel >> 3] & (0x80 >> (pixel & 7)))
                    c |= uint8_t(1 << p);
        return c;
    }
};

// The pixels x1,y1 to x2,y2 (exclusive) of a screen (an illegal function call if there are none), a line
// after the other
struct Area {
    const Screen *screen;
    int32_t x, y, width, height;
    Area(int32_t n, int32_t x1, int32_t y1, int32_t x2, int32_t y2)
        : screen(screen_of(n)), x(uint16_t(x1)), y(uint16_t(y1)), width(int16_t(x2 - x1)), height(int16_t(y2 - y1))
    {
        if (width <= 0 || height <= 0)
            fon_call();
    }
    // f(x, y, its number in the screen), until it answers false
    template <typename F> void each(F f) const
    {
        for (int32_t j = 0; j < height; j++)
            for (int32_t i = 0; i < width; i++)
                if (!f(x + i, y + j, uint32_t(y + j) * screen->EcTx + uint32_t(x + i)))
                    return;
    }
    // f(x, y) for each pixel of another colour than c, until it answers false
    template <typename F> void others(uint8_t c, F f) const
    {
        Pixels pixels(screen);
        each([&](int32_t px, int32_t py, uint32_t at) {
            return pixels.colour(screen->EcNPlan, at) == c || f(px, py);
        });
    }
};

} // namespace amos::amcaf
