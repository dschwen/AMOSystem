// AMCAF: drawing and copying on AMOS's screens: Fcircle, Fellipse, Bcircle, Bzoom, Mask Copy, the tiles, Turbo Text
// (R15e-R161, R0ae-R0b0, R10d/R10e, R157-R159), the stored palettes and Pal Spread (R14e-R152), the transitions
// (R092-R098), the chunky buffers (R04c-R04e), the images' places in their bank, and the addresses of the
// screen's structures.

#include "ext/amcaf.h"
#include "ext/amcaf_pixels.h"
#include "ext/third_party.h"
#include "hal/gfx.h"
#include "lib/banks.h"
#include "lib/strings.h"

#include <graphics/gfx.h>
#include <graphics/rastport.h>

using namespace amos;
using namespace amos::amcaf;

namespace {

// The screen's graphics.library structures
RastPort *rastport(const Screen *s) { return ptr<RastPort>(peek_l(reinterpret_cast<const uint8_t *>(s) + 328)); }
BitMap *bitmap(const Screen *s) { return ptr<BitMap>(peek_l(reinterpret_cast<const uint8_t *>(s) + 336)); }

int row_bytes(const Screen *s) { return uint16_t(s->EcTx) >> 3; }

// n bytes at a place of a bitplane (nullptr: there is none, or they are not all in it)
uint8_t *in_plane(const Screen *s, int plane, int32_t at, int32_t n)
{
    uint32_t p = plane >= 0 && plane < 6 ? uint32_t(s->EcLogic[plane]) : 0;
    if (!p || at < 0 || n < 0 || at + n > row_bytes(s) * s->EcTy)
        return nullptr;
    return ptr<uint8_t>(p) + at;
}

// ---- the stored palettes -------------------------------------------------------------------------

uint8_t *stored(int32_t palette)
{
    if (palette < 0 || int16_t(palette) >= 8)
        fon_call();
    return state_at(Palettes + 64 * uint32_t(int16_t(palette)));
}
uint32_t colour_place(int32_t n)
{
    if (n < 0 || int16_t(n) >= 32)
        fon_call();
    return uint32_t(int16_t(n)) * 2;
}
void show_palette()
{
    Regs r;
    ec_call(ec::CopMake, r);
}

// ---- images -----------------------------------------------------------------------------------

void exchange(ContextCursor bank, int32_t a, int32_t b)
{
    uint16_t count = bank ? peek_w(bank) : 0;
    if (!uint16_t(a) || !uint16_t(b) || uint16_t(a) > count || uint16_t(b) > count)
        fon_call();
    ContextCursor p = bank + 2 + 8 * (uint16_t(a) - 1), q = bank + 2 + 8 * (uint16_t(b) - 1);
    for (int i = 0; i < 8; i += 4) {
        uint32_t t = peek_l(p + i);
        poke_l(p + i, peek_l(q + i));
        poke_l(q + i, t);
    }
}

uint32_t reserve(int32_t bank, uint32_t size, const char *name)
{
    ContextCursor b = bank_reserve(uint32_t(bank), 0, size, name);
    if (!b)
        error(24);
    return encode_context_cursor(b);
}

} // namespace

extern "C" {

// FELLIPSE x,y,rx,ry; FCIRCLE x,y,r: filled
void amcaf_fellipse(int32_t x, int32_t y, int32_t rx, int32_t ry)
{
    if (!hal::fill_ellipse(rastport(current_screen()), x, y, rx, ry))
        fon_call();
}
void amcaf_fcircle(int32_t x, int32_t y, int32_t r) { amcaf_fellipse(x, y, r, r); }

// BCIRCLE x,y,r,plane: a circle's outline by XOR in one bitplane, for the blitter to fill: two points a line, those
// past the right border on it
void amcaf_bcircle(int32_t x, int32_t y, int32_t r, int32_t plane)
{
    const Screen *s = ptr<Screen>(idata().ScOnAd);
    if (plane < 0 || int16_t(plane) >= 6 || !s || !s->EcLogic[plane] || r < 0)
        fon_call();
    if (!r)
        return;
    uint8_t *bits = ptr<uint8_t>(s->EcLogic[plane]);
    int width = int16_t(s->EcTx), row = row_bytes(s);
    auto turn = [&](int32_t px, int32_t py) {
        int16_t i = int16_t(px), j = int16_t(py);
        if (i < 0 || j < 0 || j >= int16_t(s->EcTy))
            return;
        if (i >= width)
            i = int16_t(width - 1);
        bits[j * row + (i >> 3)] ^= uint8_t(0x80 >> (i & 7));
    };
    turn(x - r, y);
    turn(x + r, y);
    uint32_t square = uint32_t(uint16_t(r)) * uint16_t(r);
    for (int32_t d = r; d >= 0; d--) {
        // the square root, by Newton's steps rounded up, until two are the same
        uint32_t n = square - uint32_t(d) * uint32_t(d), root = n;
        for (int steps = 0; n && steps < 64; steps++) {
            uint32_t before = root, sum = n / before + before;
            root = (sum >> 1) + (sum & 1);
            if (root == before)
                break;
        }
        for (int side = -1; side <= 1; side += 2) {
            turn(x - int32_t(root), y + side * d);
            turn(x + int32_t(root), y + side * d);
        }
    }
}

// BZOOM screen,x1,y1,x2,y2 To screen,x,y,factor: every pixel 1, 2, 4 or 8 times as wide (the factor's low digit) and 1 to 15
// times as high (the high one). x goes by 8 pixels, the target's by 16
void amcaf_bzoom(int32_t from, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t to, int32_t x, int32_t y,
                 int32_t factor)
{
    int high = factor >> 4 & 15, wide = factor & 15;
    if (factor < 0 || !high || (wide != 1 && wide != 2 && wide != 4 && wide != 8))
        fon_call();
    const Screen *target = screen_of(to), *source = screen_of(from);
    int first = (x1 & 0xFF8) >> 3, bytes = int16_t((x2 & 0xFF8) - (x1 & 0xFF8)) >> 3, at = (x & 0xFF0) >> 3;
    for (int32_t line = y1; line < y2; line++, y += high)
        for (int p = 0; p < int16_t(source->EcNPlan); p++) {
            const uint8_t *in = in_plane(source, p, line * row_bytes(source) + first, bytes);
            uint8_t *out = in_plane(target, p, y * row_bytes(target) + at, bytes * wide);
            if (!in || !out)
                continue;
            for (int i = 0; i < bytes; i++) {
                uint64_t bits = 0;
                for (int b = 0; b < 8; b++)
                    if (in[i] >> b & 1)
                        bits |= ((uint64_t(1) << wide) - 1) << (b * wide);
                for (int k = wide - 1; k >= 0; k--, bits >>= 8)
                    out[i * wide + k] = uint8_t(bits);
            }
            for (int k = 1; k < high; k++)
                if (uint8_t *more = in_plane(target, p, (y + k) * row_bytes(target) + at, bytes * wide))
                    for (int i = 0; i < bytes * wide; i++)
                        more[i] = out[i];
        }
}

// MASK COPY screen[,x1,y1,x2,y2] To screen[,x,y],mask[,minterm]: a copy through a mask, a bitplane of the source's size
void amcaf_mask_copy_10(int32_t from, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t to, int32_t x, int32_t y,
                        int32_t mask, int32_t minterm)
{
    const Screen *target = screen_of(to), *source = screen_of(from);
    hal::blit_masked(bitmap(source), x1, y1, rastport(target), x, y, x2 - x1, y2 - y1, uint32_t(minterm),
                     ptr<void>(uint32_t(mask)));
}
void amcaf_mask_copy_9(int32_t from, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t to, int32_t x, int32_t y,
                       int32_t mask)
{
    amcaf_mask_copy_10(from, x1, y1, x2, y2, to, x, y, mask, 0xE0);
}
void amcaf_mask_copy_3(int32_t from, int32_t to, int32_t mask)
{
    const Screen *s = screen_of(from);
    amcaf_mask_copy_10(from, 0, 0, s->EcTx, s->EcTy, to, 0, 0, mask, 0xE0);
}

// PTILE BANK bank; PASTE PTILE x,y,tile: tiles of 16 by 16 pixels, x and y in tiles
void amcaf_ptile_bank(int32_t bank) { s32(TileBank, uint32_t(bank)); }
void amcaf_paste_ptile(int32_t x, int32_t y, int32_t n)
{
    if (!s32(TileBank))
        fon_call();
    const uint8_t *bank = ptr<const uint8_t>(bank_or_address(int32_t(s32(TileBank))));
    if (int16_t(n) >= int16_t(peek_w(bank)) || n < 0)
        fon_call();
    const Screen *s = current_screen();
    int planes = peek_w(bank + 2) + 1;
    const uint8_t *tile = bank + 4 + uint32_t(n) * 32 * uint32_t(planes);
    int32_t row = row_bytes(s), at = int32_t(uint16_t(y << 4)) * row + 2 * x;
    for (int p = 0; p < planes; p++)
        for (int line = 0; line < 16; line++, tile += 2)
            if (uint8_t *to = in_plane(s, p, at + line * row, 2))
                poke_w(to, peek_w(tile));
}

// TURBO TEXT x,y,a$[,n][,planes]: a text in the window's font, 8 pixels a character, x a multiple of 8, in the bitplanes
// the mask names. A plane where the paper is 0 gets the character, else all of it is the pen's (as the library
// has it). n does nothing
void amcaf_turbo_text_5(int32_t x, int32_t y, GuestString text, int32_t, int32_t planes)
{
    if (!planes || !text.size())
        return;
    const Screen *s = ptr<Screen>(idata().ScOnAd);
    if (y < 0 || !s || uint16_t(y) > uint16_t(s->EcTy - 8) || x < 0)
        fon_call();
    if (x & 7)
        return;
    const uint8_t *font = ptr<const uint8_t>(ptr<Window>(s->EcWindow)->WiFont);
    const RastPort *rp = rastport(s);
    int32_t row = row_bytes(s), column = uint16_t(x) >> 3;
    for (int32_t i = 0; i < text.size() && column < row; i++, column++) {
        const uint8_t *glyph = font + 8 * text.at(uint32_t(i));
        for (int p = 0; p < int16_t(s->EcNPlan); p++) {
            if (!(planes >> p & 1))
                continue;
            bool paper = rp->BgPen >> p & 1, pen = rp->FgPen >> p & 1;
            for (int line = 0; line < 8; line++)
                if (uint8_t *to = in_plane(s, p, (uint16_t(y) + line) * row + column, 1))
                    *to = paper ? (pen ? 0xFF : 0) : glyph[line];
        }
    }
}
void amcaf_turbo_text_4(int32_t x, int32_t y, GuestString text, int32_t n) { amcaf_turbo_text_5(x, y, text, n, -1); }
void amcaf_turbo_text_3(int32_t x, int32_t y, GuestString text) { amcaf_turbo_text_5(x, y, text, 0, -1); }

// PAL GET SCREEN palette,screen; PAL SET SCREEN palette,screen; =PAL GET(palette,colour); PAL SET palette,colour,$RGB
void amcaf_pal_get_screen(int32_t palette, int32_t screen)
{
    const Screen *s = screen_of(screen);
    uint8_t *to = stored(palette);
    for (int i = 0; i < 32; i++)
        poke_w(to + 2 * i, s->EcPal[i]);
}
void amcaf_pal_set_screen(int32_t palette, int32_t screen)
{
    Screen *s = screen_of(screen);
    const uint8_t *from = stored(palette);
    for (int i = 0; i < 32; i++)
        s->EcPal[i] = peek_w(from + 2 * i);
    show_palette();
}
int32_t amcaf_pal_get(int32_t palette, int32_t n)
{
    uint32_t at = colour_place(n);
    return peek_w(stored(palette) + at);
}
void amcaf_pal_set(int32_t palette, int32_t n, int32_t colour)
{
    uint32_t at = colour_place(n);
    poke_w(stored(palette) + at, uint16_t(colour));
}

// PAL SPREAD colour,$RGB To colour,$RGB: the screen's colours between two
void amcaf_pal_spread(int32_t first, int32_t from, int32_t last, int32_t to)
{
    colour_place(last);
    colour_place(first);
    Screen *s = current_screen();
    if (int16_t(last) <= int16_t(first)) {
        int32_t t = first;
        first = last;
        last = t;
        t = from;
        from = to;
        to = t;
    }
    int steps = int16_t(last) - int16_t(first);
    if (!steps) {                   // (not shown until something else shows the colours)
        s->EcPal[int16_t(first)] = uint16_t(from);
        return;
    }
    for (int i = 0; i <= steps; i++) {
        uint16_t colour = 0;
        for (int shift = 0; shift < 12; shift += 4) {
            // (each end's share, twice as large, halved and rounded)
            uint32_t a = uint32_t((from >> shift & 15) * 2 * (steps - i) / steps),
                     b = uint32_t((to >> shift & 15) * 2 * i / steps);
            uint32_t v = (a >> 1) + (a & 1) + (b >> 1) + (b & 1);
            colour |= uint16_t((v > 15 ? 15 : v) << shift);
        }
        s->EcPal[int16_t(first) + i] = colour;
    }
    show_palette();
}

// EXCHANGE BOB a,b; EXCHANGE ICON a,b: two images change places
void amcaf_exchange_bob(int32_t a, int32_t b) { exchange(bank_bobs(), a, b); }
void amcaf_exchange_icon(int32_t a, int32_t b) { exchange(bank_icons(), a, b); }

// ALLOC TRANS SOURCE bank, SET TRANS SOURCE bank: 64K of pixels, a byte each, 256 to a line
void amcaf_alloc_trans_source(int32_t bank) { s32(TransSource, reserve(bank, 65536, "TransSrc")); }
void amcaf_set_trans_source(int32_t bank) { s32(TransSource, bank_or_address(bank)); }

// ALLOC TRANS MAP bank,width,height, SET TRANS MAP bank,width,height: for each pixel of the screen the place of its source,
// a word
void amcaf_alloc_trans_map(int32_t bank, int32_t width, int32_t height)
{
    s16(TransHeight, height);
    width = (width + 31) & 0xFFE0;
    s16(TransWidth, width);
    s32(TransMap, reserve(bank, uint32_t(width) * uint16_t(height) * 2, "TransMap"));
}
void amcaf_set_trans_map(int32_t bank, int32_t width, int32_t height)
{
    s16(TransHeight, height);
    s16(TransWidth, (width + 31) & 0xFFE0);
    s32(TransMap, bank_or_address(bank));
}

// ALLOC CODE BANK bank,size: for Trans Screen Dynamic
void amcaf_alloc_code_bank(int32_t bank, int32_t size)
{
    s32(1190, uint32_t(size));
    s32(1186, reserve(bank, uint32_t(size), "CodeBank"));
}

// TRANS SCREEN RUNTIME screen,plane,x,y: a bitplane made from the map: the low bit of each source pixel. The word of the map
// is signed, from the middle of the source
void amcaf_trans_screen_runtime(int32_t screen, int32_t plane, int32_t x, int32_t y)
{
    if (plane < 0 || uint16_t(plane) > 6)
        fon_call();
    const Screen *s = screen_of(screen);
    if (!s32(TransMap) || !s32(TransSource))
        fon_call();
    const uint8_t *map = ptr<const uint8_t>(s32(TransMap)), *source = ptr<const uint8_t>(s32(TransSource)) + 32768;
    int32_t row = row_bytes(s), at = int32_t(uint16_t(y)) * row + ((x & 0xFFF0) >> 3);
    int32_t longs = uint16_t(s16(TransWidth)) >> 5;
    for (int32_t line = uint16_t(s16(TransHeight)); line > 0; line--, at += row)
        for (int32_t i = 0; i < longs; i++) {
            uint32_t bits = 0;
            for (int k = 0; k < 32; k++, map += 2)
                bits = bits << 1 | (source[int16_t(peek_w(map))] & 1);
            if (uint8_t *to = in_plane(s, plane, at + 4 * i, 4))
                poke_l(to, bits);
        }
}

// TRANS SCREEN STATIC: nothing, in the library too
void amcaf_trans_screen_static(int32_t, int32_t, int32_t, int32_t) {}

// C2P CONVERT source,width,height To screen,x,y: pixels of a byte each into the screen's bitplanes. The width is a multiple of
// 32 and x one of 8, the width within the screen's, or nothing is done
void amcaf_c2p_convert(int32_t source, int32_t width, int32_t height, int32_t screen, int32_t x, int32_t y)
{
    const Screen *s = screen_of(screen);
    int planes = int16_t(s->EcNPlan);
    if (planes < 4)
        ext3::error(ext3::Id::amcaf, 18);
    width = uint16_t(width);
    height = uint16_t(height);
    int32_t row = row_bytes(s);
    if ((width & 31) || (x & 7) || !width || !height || width > row * 8)
        return;
    const uint8_t *from = ptr<const uint8_t>(uint32_t(source));
    int32_t at = int32_t(uint16_t(y)) * row + (int16_t(x) >> 3);
    for (int32_t line = 0; line < height; line++, at += row, from += width)
        for (int p = 0; p < planes && p < 6; p++) {
            uint8_t *to = in_plane(s, p, at, width / 8);
            for (int32_t i = 0; to && i < width; i += 8) {
                uint8_t b = 0;
                for (int k = 0; k < 8; k++)
                    b = uint8_t(b << 1 | (from[i + k] >> p & 1));
                *to++ = b;
            }
        }
}

// C2P SHIFT source,width,height To target,bits: every pixel's value shifted right
void amcaf_c2p_shift(int32_t source, int32_t width, int32_t height, int32_t target, int32_t bits)
{
    uint32_t n = uint32_t(uint16_t(width)) * uint16_t(height) / 4;
    const uint8_t *from = ptr<const uint8_t>(uint32_t(source));
    uint8_t *to = ptr<uint8_t>(uint32_t(target));
    int shift = bits & 63;
    uint32_t mask = shift < 8 ? (0xFFu >> shift) * 0x01010101u : 0;
    for (uint32_t i = 0; i < n; i++, from += 4, to += 4)
        poke_l(to, shift < 32 ? peek_l(from) >> shift & mask : 0);
}

// C2P FIRE source,width,height To target,less: every pixel the mean of it and its four neighbours, less so much, not below 0
void amcaf_c2p_fire(int32_t source, int32_t width, int32_t height, int32_t target, int32_t less)
{
    uint32_t n = uint32_t(uint16_t(width)) * uint16_t(height);
    int32_t row = int16_t(width);
    const uint8_t *from = ptr<const uint8_t>(uint32_t(source));
    uint8_t *to = ptr<uint8_t>(uint32_t(target));
    for (uint32_t i = 0; i < n; i++, from++, to++) {
        int sum = from[row] + from[-row] + from[-1] + from[0] + from[1];
        // (the mean, a byte, is put in the sum's word: with a high byte there it does not stop at 0)
        int mean = (sum + 2) / 5;
        int16_t v = int16_t((sum & 0xFF00) + mean - less);
        *to = v < 0 ? 0 : uint8_t(v);
    }
}

// =SCRN RASTPORT, =SCRN BITMAP, =SCRN LAYERINFO, =SCRN LAYER, =SCRN REGION: the addresses of the screen's structures
int32_t amcaf_scrn_rastport() { return int32_t(peek_l(reinterpret_cast<uint8_t *>(current_screen()) + 328)); }
int32_t amcaf_scrn_bitmap() { return int32_t(peek_l(reinterpret_cast<uint8_t *>(current_screen()) + 336)); }
int32_t amcaf_scrn_layerinfo() { return int32_t(peek_l(reinterpret_cast<uint8_t *>(current_screen()) + 320)); }
int32_t amcaf_scrn_layer() { return int32_t(peek_l(reinterpret_cast<uint8_t *>(current_screen()) + 324)); }
int32_t amcaf_scrn_region() { return int32_t(peek_l(reinterpret_cast<uint8_t *>(current_screen()) + 332)); }
}

#if !defined(__mc68000__)
#include "runtime/bindings/ext_amcaf_screen.inc"
#endif
