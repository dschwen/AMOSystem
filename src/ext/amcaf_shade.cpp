// AMCAF: Shade Bobs (R11c-R11f, R180), the rainbows' colours (R0c9-R0cb), the pixels' colours counted up and
// down in an area (R0df-R0e9), Ham Point, Ham Fade Out and Convert Grey (R0a0, R0a3, R164), the beam and the
// display's settings (R0cc, R0cd, R0d0-R0d2).

#include "ext/amcaf.h"
#include "ext/amcaf_pixels.h"
#include "hal/chips.h"
#include "lib/banks.h"

using namespace amos;
using namespace amos::amcaf;

namespace {

// ---- Shade Bobs ----------------------------------------------------------------------------

// The bob's bits added to (or taken from) the colours under it: a carry (a borrow) through the bitplanes, 16
// pixels at once. x and y are where its hot spot goes
template <typename Step> void shade_bob(int32_t n, int32_t x, int32_t y, int32_t image, Step step)
{
    ContextCursor bank = bank_bobs();
    if (!bank || uint16_t(image) > peek_w(bank) || !uint16_t(image))
        fon_call();
    ContextCursor entry = bank + 2 + 8 * (uint16_t(image) - 1);
    uint32_t bob = peek_l(entry), mask = peek_l(entry + 4);
    if (!bob)
        fon_call();
    const uint8_t *head = ptr<const uint8_t>(bob);
    int width = peek_w(head), height = peek_w(head + 2);        // (in words, in lines)
    const uint8_t *bits = head + 10;                            // (the first bitplane)
    if (s16(ShadeMask) && mask)
        bits = ptr<const uint8_t>(mask) + 4;
    int top = int16_t(y - int16_t(peek_w(head + 8))), left = int16_t(x - int8_t(peek_w(head + 6)));
    const Screen *s = screen_of(n);
    int planes = 0;
    while (planes <= s16(ShadePlanes) && planes < 6 && s->EcLogic[planes])
        planes++;
    s16(ShadePlanes, planes - 1);                               // (the library keeps it so)
    int row = uint16_t(s->EcTx) >> 3;
    // (a word of the screen takes the bits of two of the bob's)
    int shift = left & 15, first = left >> 4;
    auto word = [&](int line, int i) { return i >= 0 && i < width ? uint32_t(peek_w(bits + 2 * (line * width + i))) : 0; };
    for (int line = 0; line < height; line++) {
        int at = top + line;
        if (at < 0 || at >= s->EcTy)
            continue;
        for (int i = 0; i <= width; i++) {
            int column = first + i;
            if (column < 0 || column >= row / 2)
                continue;
            uint16_t carry = uint16_t((word(line, i - 1) << 16 | word(line, i)) >> shift);
            for (int p = 0; p < planes && carry; p++) {
                uint8_t *to = ptr<uint8_t>(s->EcLogic[p]) + at * row + 2 * column;
                uint16_t old = peek_w(to), changed = uint16_t(old ^ carry);
                poke_w(to, changed);
                carry &= step(old, changed);
            }
        }
    }
}

// ---- rainbows ------------------------------------------------------------------------------

struct Rain {
    uint8_t *at;
    explicit Rain(int32_t n)
    {
        if (n < 0 || int16_t(n) >= 4)
            fon_call();
        at = wdata().RainTable + 24 * int16_t(n);
    }
    void colour(int32_t n) { poke_w(at + 8, uint16_t(n)); }
    // its table's words (an illegal function call without one)
    int words() const
    {
        if (!peek_w(at + 10))
            fon_call();
        return peek_w(at + 10) >> 1;
    }
    uint8_t *table() const { return ptr<uint8_t>(peek_l(at + 12)); }
};

// A colour a step nearer to another one, each of its components
uint16_t nearer(uint16_t colour, uint16_t to)
{
    for (uint16_t part = 0xF, one = 1; part != 0xF000; part = uint16_t(part << 4), one = uint16_t(one << 4))
        if ((colour ^ to) & part)
            colour = uint16_t((colour & part) < (to & part) ? colour + one : colour - one);
    return colour;
}

// ---- pixels of an area ------------------------------------------------------------------------

// Each pixel of an area (with a mask bank, a byte for each, only where it is not 0) whose colour is one of
// first to last: next(colour)
template <typename F>
void each_colour(int32_t n, int32_t x1, int32_t y1, int32_t x2, int32_t y2, const uint8_t *mask, F next)
{
    Area area(n, x1, y1, x2, y2);
    Pixels pixels(area.screen);
    int planes = area.screen->EcNPlan;
    area.each([&](int32_t, int32_t, uint32_t at) {
        if (mask && !*mask++)
            return true;
        uint8_t c = pixels.colour(planes, at), to = next(c);
        if (to != c)
            pixels.colour(planes, at, to);
        return true;
    });
}
struct Range {
    uint8_t first, last;
    bool below(uint8_t c) const { return int8_t(c - first) < 0; }
};
const uint8_t *mask_bank(int32_t bank) { return ptr<const uint8_t>(bank_or_address(bank)); }

void shift_up(int32_t n, Range r, int32_t x1, int32_t y1, int32_t x2, int32_t y2, const uint8_t *mask)
{
    each_colour(n, x1, y1, x2, y2, mask, [r](uint8_t c) {
        return r.below(c) || c > r.last ? c : int8_t(c + 1) <= int8_t(r.last) ? uint8_t(c + 1) : r.first;
    });
}
void shift_down(int32_t n, Range r, int32_t x1, int32_t y1, int32_t x2, int32_t y2, const uint8_t *mask)
{
    each_colour(n, x1, y1, x2, y2, mask, [r](uint8_t c) {
        return r.below(c) || c > r.last ? c : int8_t(c - 1) >= int8_t(r.first) ? uint8_t(c - 1) : r.last;
    });
}
void brighten(int32_t n, Range r, int32_t x1, int32_t y1, int32_t x2, int32_t y2, const uint8_t *mask)
{
    each_colour(n, x1, y1, x2, y2, mask, [r](uint8_t c) {
        return r.below(c) || int8_t(c) >= int8_t(r.last) ? c : uint8_t(c + 1);
    });
}
void darken(int32_t n, Range r, int32_t x1, int32_t y1, int32_t x2, int32_t y2, const uint8_t *mask)
{
    each_colour(n, x1, y1, x2, y2, mask, [r](uint8_t c) {
        return int8_t(c) <= int8_t(r.first) || c > r.last ? c : uint8_t(c - 1);
    });
}
Range range(int32_t first, int32_t last) { return {uint8_t(first), uint8_t(last)}; }

bool ham(const Screen *s) { return s->EcCon0 & 0x0800; }

} // namespace

extern "C" {

// SHADE BOB MASK n: the bob's mask (else its first bitplane) is what is added
void amcaf_shade_bob_mask(int32_t n) { s16(ShadeMask, n != 0); }

// SHADE BOB PLANES n: the bitplanes that are changed
void amcaf_shade_bob_planes(int32_t n)
{
    if (n <= 0 || n > 6)
        fon_call();
    s16(ShadePlanes, n - 1);
}

// SHADE BOB UP, SHADE BOB DOWN screen,x,y,image
void amcaf_shade_bob_up(int32_t screen, int32_t x, int32_t y, int32_t image)
{
    shade_bob(screen, x, y, image, [](uint16_t old, uint16_t) { return old; });
}
void amcaf_shade_bob_down(int32_t screen, int32_t x, int32_t y, int32_t image)
{
    shade_bob(screen, x, y, image, [](uint16_t, uint16_t changed) { return changed; });
}

// SET RAIN COLOUR rainbow,colour
void amcaf_set_rain_colour(int32_t n, int32_t colour) { Rain(n).colour(colour); }

// RAIN FADE rainbow,$RGB; RAIN FADE rainbow To rainbow: a step
void amcaf_rain_fade_2a(int32_t n, int32_t colour)
{
    Rain rain(n);
    uint8_t *p = rain.table();
    for (int i = rain.words(); i > 0; i--, p += 2)
        poke_w(p, nearer(peek_w(p), uint16_t(colour)));
}
void amcaf_rain_fade_2b(int32_t n, int32_t to)
{
    Rain target(to), rain(n);
    if (int16_t(n) == int16_t(to))
        fon_call();
    int words = rain.words(), others = target.words();
    uint8_t *p = rain.table(), *q = target.table();
    for (int i = words < others ? words : others; i > 0; i--, p += 2, q += 2)
        poke_w(p, nearer(peek_w(p), peek_w(q)));
}

// SHADE PIX x,y[,planes]: the pixel's colour counted up
void amcaf_shade_pix_3(int32_t x, int32_t y, int32_t planes)
{
    const Screen *s = current_screen();
    if (x < 0 || y < 0 || int16_t(y) >= int16_t(s->EcTy) || int16_t(x) >= int16_t(s->EcTx))
        return;
    Pixels pixels(s);
    uint32_t at = pixels.at(int16_t(x), y);
    for (int p = 0; p < 6 && p < int16_t(planes) && s->EcLogic[p]; p++) {
        bool on = pixels.colour(p + 1, at) >> p & 1;
        pixels.set(p, at, !on);
        if (!on)
            return;
    }
}
void amcaf_shade_pix_2(int32_t x, int32_t y) { amcaf_shade_pix_3(x, y, 6); }

// MAKE PIX MASK screen,x1,y1 To x2,y2,bank: a byte for each pixel, 1 where the first bitplane is set
void amcaf_make_pix_mask(int32_t screen, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t bank)
{
    Area area(screen, x1, y1, x2, y2);
    ContextCursor b = bank_reserve(uint32_t(bank), 0, uint32_t(area.width) * uint32_t(area.height), "Pix Mask");
    if (!b)
        error(24);
    uint8_t *to = bank_host_view(b);
    Pixels pixels(area.screen);
    area.each([&](int32_t, int32_t, uint32_t at) {
        *to++ = pixels.colour(1, at);
        return true;
    });
}

// PIX SHIFT UP, PIX SHIFT DOWN, PIX BRIGHTEN, PIX DARKEN screen,first,last,x1,y1 To x2,y2[,mask bank]: the colours
// first to last each to the next one (round), or to the last (the first) and no further
void amcaf_pix_shift_up_7(int32_t n, int32_t a, int32_t b, int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    shift_up(n, range(a, b), x1, y1, x2, y2, nullptr);
}
void amcaf_pix_shift_up_8(int32_t n, int32_t a, int32_t b, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t mask)
{
    shift_up(n, range(a, b), x1, y1, x2, y2, mask_bank(mask));
}
void amcaf_pix_shift_down_7(int32_t n, int32_t a, int32_t b, int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    shift_down(n, range(a, b), x1, y1, x2, y2, nullptr);
}
void amcaf_pix_shift_down_8(int32_t n, int32_t a, int32_t b, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t mask)
{
    shift_down(n, range(a, b), x1, y1, x2, y2, mask_bank(mask));
}
void amcaf_pix_brighten_7(int32_t n, int32_t a, int32_t b, int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    brighten(n, range(a, b), x1, y1, x2, y2, nullptr);
}
void amcaf_pix_brighten_8(int32_t n, int32_t a, int32_t b, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t mask)
{
    brighten(n, range(a, b), x1, y1, x2, y2, mask_bank(mask));
}
void amcaf_pix_darken_7(int32_t n, int32_t a, int32_t b, int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    darken(n, range(a, b), x1, y1, x2, y2, nullptr);
}
void amcaf_pix_darken_8(int32_t n, int32_t a, int32_t b, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t mask)
{
    darken(n, range(a, b), x1, y1, x2, y2, mask_bank(mask));
}

// =HAM POINT(x,y): the colour seen there: to the left until each component is known, or to the edge, where
// they are the background's (as they are outside of the screen)
int32_t amcaf_ham_point(int32_t x, int32_t y)
{
    const Screen *s = current_screen();
    if (y < 0 || int16_t(y) >= int16_t(s->EcTy) || x < 0 || int16_t(x) >= int16_t(s->EcTx))
        return s->EcPal[0];
    Pixels pixels(s);
    uint32_t at = pixels.at(int16_t(x), y);
    uint16_t known = 0, colour = 0;
    static const uint16_t parts[] = {0, 0x00F, 0xF00, 0x0F0};
    static const uint8_t shifts[] = {0, 0, 8, 4};
    for (int32_t i = int16_t(x); i >= 0; i--, at--) {
        uint8_t v = pixels.colour(6, at), control = v >> 4;
        if (!control)
            return colour | (s->EcPal[v & 15] & ~known);
        if (!(known & parts[control])) {
            known |= parts[control];
            colour |= uint16_t((v & 15) << shifts[control]);
        }
        if (known == 0xFFF)
            return colour;
    }
    return colour | (s->EcPal[0] & ~known);
}

// HAM FADE OUT screen: every component a step darker: the palette's 16 colours and the pixels that change one
void amcaf_ham_fade_out(int32_t screen)
{
    Screen *s = screen_of(screen);
    if (!ham(s))
        fon_call();
    for (int i = 0; i < 16; i++)
        s->EcPal[i] = nearer(s->EcPal[i], 0);
    Regs r;
    ec_call(ec::CopMake, r);
    uint8_t *plane[6];
    for (int p = 0; p < 6; p++)
        plane[p] = ptr<uint8_t>(s->EcLogic[p]);
    for (uint32_t at = 0, end = uint32_t(uint16_t(s->EcTx) >> 5) * s->EcTy * 4; at < end; at += 4) {
        uint32_t v[4], any = 0;
        for (int p = 0; p < 4; p++)
            any |= v[p] = peek_l(plane[p] + at);
        uint32_t borrow = (peek_l(plane[4] + at) | peek_l(plane[5] + at)) & any;
        for (int p = 0; p < 4; p++) {
            v[p] ^= borrow;
            poke_l(plane[p] + at, v[p]);
            borrow &= v[p];
        }
    }
}

// CONVERT GREY screen To screen: the second in greys, as many as its bitplanes have
void amcaf_convert_grey(int32_t from, int32_t to)
{
    const Screen *b = screen_of(to), *a = screen_of(from);
    Pixels in(a), out(b);
    int depth = a->EcNPlan, planes = b->EcNPlan;
    bool holds = depth == 6 && ham(a), half = depth == 6 && !ham(a);
    int width = a->EcTx < b->EcTx ? a->EcTx : b->EcTx, height = a->EcTy < b->EcTy ? a->EcTy : b->EcTy;
    for (int y = 0; y < height; y++) {
        uint16_t colour = a->EcPal[0];
        for (int x = 0; x < width; x++) {
            uint8_t v = in.colour(depth, in.at(x, y));
            int less = 3;
            if (!holds) {
                bool darker = half && v > 31;
                colour = a->EcPal[v & 31];
                less += darker;
            } else {
                switch (v >> 4) {
                case 0: colour = a->EcPal[v]; break;
                case 1: colour = uint16_t((colour & 0xFFF0) | (v & 15)); break;
                case 2: colour = uint16_t((colour & 0x00FF) | (v & 15) << 8); break;
                case 3: colour = uint16_t((colour & 0xFF0F) | (v & 15) << 4); break;
                }
            }
            int sum = (colour & 15) + (colour >> 4 & 15) + (colour >> 8);
            out.colour(planes, out.at(x, y), uint8_t(((sum << (planes - 1) >> less) + 1) / 3));
        }
    }
}

// =X RASTER, =Y RASTER: the beam's position
int32_t amcaf_x_raster() { return (hal::custom().vhposr & 0xFF) * 2; }
int32_t amcaf_y_raster()
{
    volatile struct Custom &c = hal::custom();
    return (c.vposr & 0xFF) << 8 | uint16_t(c.vhposr) >> 8;
}

// SET SPRITE PRIORITY n: the screen's BPLCON2
void amcaf_set_sprite_priority(int32_t n) { current_screen()->EcCon2 = uint16_t(n & 63); }
}

#if !defined(__mc68000__)
#include "runtime/bindings/ext_amcaf_shade.inc"
#endif
