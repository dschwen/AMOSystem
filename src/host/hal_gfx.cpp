// hal/gfx.h on another host: graphics.library's drawing, in C++, on the
// planar bitmaps of AMOS's screens; layers with a clipping region; the
// fonts (host/fonts.cpp). The drawing follows graphics.library: the pens
// and draw modes, the write mask, the line and area patterns, the pen
// position. The structures are the NDK's, in memory below 4GB (AMOS keeps
// their addresses).

#include "core/guest_scratch.h"
#include "hal/gfx.h"
#include "hal/system.h"
#include "runtime/runtime.h"

#include <graphics/clip.h>
#include <graphics/gfx.h>
#include <graphics/layers.h>
#include <graphics/rastport.h>
#include <graphics/regions.h>
#include <graphics/text.h>
#include <diskfont/diskfont.h>
#include <graphics/view.h>

#include <stdlib.h>
#include <string.h>

using namespace amos;

namespace amos::host {
TextFont *font_open(const char *name, uint16_t size, bool disk);
TextFont *font_of_bank(const uint8_t *bank);
void font_close(TextFont *font);
}

namespace {

template <typename T> T *low_new()
{
    return static_cast<T *>(hal::allocate(sizeof(T), 0x10000));
}
template <typename T> void low_delete(T *p) { hal::release(p, sizeof(T)); }

// ---- the raster ----------------------------------------------------------------

// What becomes of a bitplane's bits: (d & keep) ^ flip. Each bit takes one of two effects, by its source's
// bit: all of the draw modes, the patterns and the blitter's functions of source and destination are that
struct Effect {
    uint64_t keep, flip;
};
constexpr Effect Leave = {~uint64_t(0), 0}, Invert = {~uint64_t(0), ~uint64_t(0)};
constexpr Effect to_bit(bool set) { return {0, set ? ~uint64_t(0) : 0}; }

uint64_t load_bits(const uint8_t *p, int bytes)
{
    uint64_t v = 0;
    memcpy(&v, p, size_t(bytes));
    return __builtin_bswap64(v);
}
void store_bits(uint8_t *p, int bytes, uint64_t v)
{
    v = __builtin_bswap64(v);
    memcpy(p, &v, size_t(bytes));
}

// 64 bits from the bit `at` of a line of so many bytes (0 outside of it)
uint64_t bits_at(const uint8_t *row, int bytes, int at)
{
    int first = at >> 3, shift = at & 7;
    if (first >= 0 && first + 9 <= bytes) {
        uint64_t v = load_bits(row + first, 8);
        return shift ? v << shift | row[first + 8] >> (8 - shift) : v;
    }
    uint64_t v = 0;
    for (int i = 0; i < 9; i++) {
        uint64_t b = first + i >= 0 && first + i < bytes ? row[first + i] : 0;
        v |= i < 8 ? b << (56 - 8 * i) << shift : b >> (8 - shift);
    }
    return v;
}

uint64_t all_bits(int) { return ~uint64_t(0); }

// A plane's bits x0 to x1 (exclusive) of a line, 64 at a time: source and cover give the 64 bits from a
// position (a multiple of 8); where cover is 0 the plane is left as it is. from_right: for a source in the
// same line further left
template <typename Source, typename Cover>
void raster(uint8_t *row, int x0, int x1, Effect off, Effect on, Source source, Cover cover, bool from_right = false)
{
    if (x0 >= x1)
        return;
    int first = x0 >> 3, bytes = ((x1 - 1) >> 3) - first + 1, chunks = (bytes + 7) / 8;
    for (int i = 0; i < chunks; i++) {
        int chunk = from_right ? chunks - 1 - i : i;
        int at = first + 8 * chunk, x = at * 8, n = bytes - 8 * chunk;
        uint64_t mask = cover(x);
        if (x < x0)
            mask &= ~uint64_t(0) >> (x0 - x);
        if (x + 64 > x1)
            mask &= ~uint64_t(0) << (x + 64 - x1);
        auto put = [&](int size) {
            uint64_t d = load_bits(row + at, size), s = source(x);
            uint64_t keep = (on.keep & s) | (off.keep & ~s), flip = (on.flip & s) | (off.flip & ~s);
            store_bits(row + at, size, (((d & keep) ^ flip) & mask) | (d & ~mask));
        };
        if (n >= 8)
            put(8);
        else
            put(n);
    }
}

// ---- drawing in a RastPort -----------------------------------------------------

// Where and how a RastPort draws, in bitmap coordinates: its clipping rectangle (the layer's ClipRect, which
// install_clip_region sets as layers.library builds it, and AMOS then changes, Ec_SetClip), the origin of
// its coordinates, and each plane's effects of the pens and the mode
struct Painter {
    int x0, y0, x1, y1;         // x1 and y1 exclusive
    int ox = 0, oy = 0;
    const BitMap *bm;
    int planes = 0;             // those drawn into
    struct Plane {
        uint8_t *bits;
        int number;
        Effect effect[2];       // of a clear and of a set bit of a pattern or a glyph
    } plane[8];
    bool inverse;               // INVERSVID: the pattern or the glyph inverted

    explicit Painter(const RastPort *rp) : x0(0), y0(0), bm(rp->BitMap)
    {
        x1 = bm->BytesPerRow * 8;
        y1 = bm->Rows;
        auto meet = [this](const Rectangle &r) {
            x0 = r.MinX > x0 ? r.MinX : x0;
            y0 = r.MinY > y0 ? r.MinY : y0;
            x1 = r.MaxX + 1 < x1 ? r.MaxX + 1 : x1;
            y1 = r.MaxY + 1 < y1 ? r.MaxY + 1 : y1;
        };
        if (const Layer *l = rp->Layer) {
            ox = l->bounds.MinX;
            oy = l->bounds.MinY;
            meet(l->bounds);
            if (l->ClipRect)
                meet(l->ClipRect->bounds);
        }
        uint8_t mode = uint8_t(rp->DrawMode);
        inverse = mode & INVERSVID;
        for (int p = 0; p < bm->Depth && p < 8; p++) {
            if (!(rp->Mask & (1 << p)) || !bm->Planes[p])
                continue;
            Plane &to = plane[planes++];
            to.bits = bm->Planes[p];
            to.number = p;
            to.effect[1] = mode & COMPLEMENT ? Invert : to_bit(rp->FgPen >> p & 1);
            to.effect[0] = !(mode & COMPLEMENT) && (mode & JAM2) ? to_bit(rp->BgPen >> p & 1) : Leave;
        }
    }

    // a pixel (RastPort coordinates) for a set or a clear bit
    void dot(int x, int y, bool on) const
    {
        x += ox;
        y += oy;
        if (x < x0 || x >= x1 || y < y0 || y >= y1)
            return;
        uint8_t bit = uint8_t(0x80 >> (x & 7));
        uint32_t at = uint32_t(y) * bm->BytesPerRow + uint32_t(x >> 3);
        for (int i = 0; i < planes; i++) {
            const Effect &e = plane[i].effect[on != inverse];
            uint8_t &b = plane[i].bits[at];
            b = uint8_t((b & ~bit) | (((b & uint8_t(e.keep)) ^ uint8_t(e.flip)) & bit));
        }
    }

    // the pixels from to to (exclusive) of a line (bitmap coordinates), by the bits of source(plane)(x)
    template <typename Source, typename Cover>
    void run(int from, int to, int y, Source source, Cover cover) const
    {
        if (y < y0 || y >= y1)
            return;
        from = from < x0 ? x0 : from;
        to = to > x1 ? x1 : to;
        for (int i = 0; i < planes; i++)
            raster(plane[i].bits + uint32_t(y) * bm->BytesPerRow, from, to, plane[i].effect[0], plane[i].effect[1],
                   source(plane[i].number), cover);
    }
};

// The dots of the blitter's line from (x0,y0) to (x1,y1) (measured on
// Kickstart 3.1): one for each step of the major axis, a step of the
// minor one where the error 2*minor - major... is not negative
template <typename Plot> void line_dots(int x0, int y0, int x1, int y1, Plot plot)
{
    int dx = abs(x1 - x0), dy = abs(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    bool steep = dy > dx;
    int major = steep ? dy : dx, minor = steep ? dx : dy;
    int e = 2 * minor - major;
    for (int i = 0; i <= major; i++) {
        plot(i, x0, y0);
        if (e >= 0) {
            if (steep)
                x0 += sx;
            else
                y0 += sy;
            e -= 2 * major;
        }
        if (steep)
            y0 += sy;
        else
            x0 += sx;
        e += 2 * minor;
    }
}

// The line from (x0,y0) to (x1,y1) (RastPort coordinates), as Draw does it:
// the pattern's bit linpatcnt & 15 for the first dot, one less for each
// next, linpatcnt down by the length; in COMPLEMENT mode the first dot only
// with FRST_DOT (a line drawn on from the last one does not complement
// their common dot twice)
void line(RastPort *rp, int x0, int y0, int x1, int y1)
{
    Painter p(rp);
    uint16_t pattern = rp->LinePtrn;
    int count = rp->linpatcnt;
    bool first = (rp->Flags & FRST_DOT) || !(rp->DrawMode & COMPLEMENT);
    line_dots(x0, y0, x1, y1, [&](int i, int x, int y) {
        if (i || first)
            p.dot(x, y, pattern >> ((count - i) & 15) & 1);
    });
    int dx = abs(x1 - x0), dy = abs(y1 - y0);
    rp->linpatcnt = int8_t(rp->linpatcnt - (dx > dy ? dx : dy));
    rp->Flags &= ~FRST_DOT;
}

// The pixels from to to (exclusive) of a line (bitmap coordinates) where cover is set, with the area pattern
template <typename Cover> void area(const Painter &p, const RastPort *rp, int from, int to, int y, Cover cover)
{
    const uint8_t *pattern = reinterpret_cast<const uint8_t *>(rp->AreaPtrn);
    // (a pattern of colours: a pattern per plane, each plane's bit the pens' (the blitter's minterm, the pens
    // 255 and 0 for the pattern's own colours); JAM1 leaves the planes where it is 0, INVERSVID does nothing)
    bool colours = pattern && rp->AreaPtSz < 0;
    int rows = 1 << (rp->AreaPtSz < 0 ? -rp->AreaPtSz : rp->AreaPtSz);
    p.run(from, to, y, [&](int plane) {
        uint16_t w = 0xFFFF;
        if (pattern) {                      // (in AMOS's memory: big-endian)
            const uint8_t *row = pattern + 2 * ((colours ? plane * rows : 0) + (y & (rows - 1)));
            w = uint16_t(row[0] << 8 | row[1]);
        }
        if (p.inverse && !colours)
            w = uint16_t(~w);
        uint64_t even = w * uint64_t(0x0001000100010001), odd = even << 8 | even >> 56;
        return [even, odd](int x) { return x & 8 ? odd : even; };
    }, cover);
}

void fill_rect(RastPort *rp, int x0, int y0, int x1, int y1)
{
    Painter p(rp);
    if (x0 > x1) {
        int t = x0;
        x0 = x1;
        x1 = t;
    }
    x0 += p.ox;
    x1 += p.ox + 1;
    y0 += p.oy;
    y1 += p.oy + 1;
    for (int y = y0 < p.y0 ? p.y0 : y0; y < y1 && y < p.y1; y++)
        area(p, rp, x0, x1, y, all_bits);
}

// A polygon filled as AreaEnd does it with the blitter (measured on
// Kickstart 3.1): its edges drawn in their direction, one dot a line, all
// but the lowest, exclusive-or into a mask; the mask filled inclusively
// from the right (between pairs of dots, their own included: the parity of
// the dots so far); the edges' dots added; the mask drawn with the area pattern
void fill_polygon(RastPort *rp, const int *xs, const int *ys, int n)
{
    if (n < 2)
        return;
    int x0 = xs[0], x1 = xs[0], y0 = ys[0], y1 = ys[0];
    for (int i = 1; i < n; i++) {
        x0 = xs[i] < x0 ? xs[i] : x0;
        x1 = xs[i] > x1 ? xs[i] : x1;
        y0 = ys[i] < y0 ? ys[i] : y0;
        y1 = ys[i] > y1 ? ys[i] : y1;
    }
    // (the mask's lines, then the dots': a bit for each pixel, a line's in 64s)
    int h = y1 - y0 + 1, bytes = ((x1 - x0) / 64 + 1) * 8;
    uint8_t *mask = static_cast<uint8_t *>(calloc(size_t(bytes) * size_t(h), 2));
    if (!mask)
        return;
    uint8_t *edges = mask + size_t(bytes) * size_t(h);
    for (int i = 0; i < n; i++) {
        int ax = xs[i], ay = ys[i], bx = xs[(i + 1) % n], by = ys[(i + 1) % n];
        int low = ay > by ? ay : by, last_y = INT32_MIN;
        line_dots(ax, ay, bx, by, [&](int, int x, int y) {
            size_t at = size_t(y - y0) * size_t(bytes) + size_t((x - x0) >> 3);
            uint8_t bit = uint8_t(0x80 >> ((x - x0) & 7));
            edges[at] |= bit;
            if (ay == by || y == low || y == last_y)
                return;
            last_y = y;
            mask[at] ^= bit;
        });
    }
    Painter p(rp);
    int left = x0 + p.ox;
    for (int y = 0; y < h; y++) {
        uint8_t *row = mask + size_t(y) * size_t(bytes), *dots = edges + size_t(y) * size_t(bytes);
        uint64_t carry = 0;
        for (int at = bytes - 8; at >= 0; at -= 8) {
            uint64_t in = load_bits(row + at, 8), parity = in;
            for (int shift = 1; shift < 64; shift *= 2)
                parity ^= parity << shift;
            parity ^= carry;
            carry = 0 - (parity >> 63);
            store_bits(row + at, 8, in | parity | load_bits(dots + at, 8));
        }
        area(p, rp, left, x1 + p.ox + 1, y0 + y + p.oy, [&](int x) { return bits_at(row, bytes, x - left); });
    }
    free(mask);
}

// The ellipse's points in the quarter right and below its centre, as DrawEllipse's (measured on Kickstart 3.1): from
// the side to the end of the other axis, each time the neighbour nearest to the curve
template <typename Plot> void ellipse_points(int32_t a, int32_t b, Plot plot)
{
    const int64_t a2 = int64_t(a) * a, b2 = int64_t(b) * b;
    auto off = [&](int64_t x, int64_t y) {
        int64_t f = b2 * x * x + a2 * y * y - a2 * b2;
        return f < 0 ? -f : f;
    };
    int64_t x = a, y = 0;
    plot(int(x), int(y));
    while (x > 0 || y < b) {
        int64_t in = x > 0 ? off(x - 1, y) : INT64_MAX, both = x > 0 && y < b ? off(x - 1, y + 1) : INT64_MAX,
                down = y < b ? off(x, y + 1) : INT64_MAX;
        if (in <= both && in <= down) {
            x--;
        } else if (both <= down) {
            x--;
            y++;
        } else {
            y++;
        }
        plot(int(x), int(y));
    }
}

// ---- text ----------------------------------------------------------------------

// The glyph of character c: its bits' offset and width, its spacing and kerning
struct Glyph {
    int offset, width, space, kern;
};

Glyph glyph(const TextFont *f, uint8_t c)
{
    if (c < f->tf_LoChar || c > f->tf_HiChar)
        c = uint8_t(f->tf_HiChar + 1);          // the "unknown" glyph after the last
    int i = c - f->tf_LoChar;
    const ULONG *loc = static_cast<const ULONG *>(f->tf_CharLoc);
    Glyph g = {int(loc[i] >> 16), int(loc[i] & 0xFFFF), f->tf_XSize, 0};
    if (f->tf_CharSpace)
        g.space = static_cast<const WORD *>(f->tf_CharSpace)[i];
    if (f->tf_CharKern)
        g.kern = static_cast<const WORD *>(f->tf_CharKern)[i];
    g.space += g.kern;              // (a character's advance is both)
    return g;
}

// Text as graphics.library draws it (measured on Kickstart 3.1): the
// string's glyphs into rows as wide as its advances, bold ORing each row
// shifted by the font's smear, underlined the row below the baseline, italic
// shifting each row right by (baseline - row) / 2 (rounded down: the rows
// under the baseline go left); the box of all that drawn, its background
// too in JAM2
void draw_text(RastPort *rp, const uint8_t *s, uint32_t n)
{
    const TextFont *f = rp->Font;
    if (!f || !n)
        return;
    Painter p(rp);
    const uint8_t *data = static_cast<const uint8_t *>(f->tf_CharData);
    bool bold = rp->AlgoStyle & FSF_BOLD, underlined = rp->AlgoStyle & FSF_UNDERLINED,
         italic = rp->AlgoStyle & FSF_ITALIC;
    int smear = bold ? (f->tf_BoldSmear ? f->tf_BoldSmear : 1) : 0;
    int width = 0;
    for (uint32_t i = 0; i < n; i++)
        width += glyph(f, s[i]).space + rp->TxSpacing;
    int ysize = f->tf_YSize, baseline = f->tf_Baseline;
    auto shear = [&](int row) { return italic ? (baseline - row) >> 1 : 0; };
    int left = -shear(ysize - 1) > 0 ? -shear(ysize - 1) : 0, right = shear(0) > 0 ? shear(0) : 0;
    int cells = width + smear + 16, bytes = (cells + 7) >> 3;
    uint8_t *bits = cells > 0 ? static_cast<uint8_t *>(malloc(size_t(bytes))) : nullptr;
    if (!bits)
        return;
    int x0 = rp->cp_x + p.ox, top = rp->cp_y - baseline + p.oy;
    for (int row = 0; row < ysize; row++) {
        memset(bits, 0, size_t(bytes));
        const uint8_t *line = data + row * f->tf_Modulo;
        int x = 0;
        for (uint32_t i = 0; i < n; i++) {
            Glyph g = glyph(f, s[i]);
            int at = x + g.kern, end = at + g.width;
            raster(bits, at < 0 ? 0 : at, end > cells ? cells : end, Leave, to_bit(true),
                   [&](int from) { return bits_at(line, f->tf_Modulo, g.offset + from - at); }, all_bits);
            x += g.space + rp->TxSpacing;
        }
        for (int k = 0; k < smear; k++)
            for (int at = bytes - 1; at >= 0; at--)
                bits[at] |= uint8_t(bits[at] >> 1 | (at ? bits[at - 1] << 7 : 0));
        if (underlined && row == baseline + 1)
            raster(bits, 0, width + smear, Leave, to_bit(true), all_bits, all_bits);
        // (JAM2 fills the box, JAM1 only the glyphs: the mode's effect of a clear bit)
        int from = x0 + shear(row);
        p.run(x0 - left, x0 + width + smear + right, top + row, [&](int) {
            return [&](int at) { return bits_at(bits, bytes, at - from) ^ (p.inverse ? ~uint64_t(0) : 0); };
        }, all_bits);
    }
    free(bits);
    rp->cp_x = int16_t(rp->cp_x + width);
}

} // namespace

namespace amos::hal {

// (SetAPen and SetBPen also start the line pattern again, as Move)
void set_a_pen(RastPort *rp, uint32_t pen)
{
    rp->FgPen = int8_t(pen);
    rp->linpatcnt = 15;
    rp->Flags |= FRST_DOT;
}
void set_b_pen(RastPort *rp, uint32_t pen)
{
    rp->BgPen = int8_t(pen);
    rp->linpatcnt = 15;
    rp->Flags |= FRST_DOT;
}
void set_draw_mode(RastPort *rp, uint32_t mode) { rp->DrawMode = int8_t(mode); }

void move(RastPort *rp, int32_t x, int32_t y)
{
    rp->cp_x = int16_t(x);
    rp->cp_y = int16_t(y);
    rp->linpatcnt = 15;
    rp->Flags |= FRST_DOT;
}

void draw(RastPort *rp, int32_t x, int32_t y)
{
    line(rp, rp->cp_x, rp->cp_y, x, y);
    rp->cp_x = int16_t(x);
    rp->cp_y = int16_t(y);
}

// (points: words of AMOS's memory, big-endian)
void poly_draw(RastPort *rp, int32_t count, const int16_t *points)
{
    const uint8_t *p = reinterpret_cast<const uint8_t *>(points);
    for (int32_t i = 0; i < count; i++, p += 4)
        draw(rp, int16_t(p[0] << 8 | p[1]), int16_t(p[2] << 8 | p[3]));
}

void draw_ellipse(RastPort *rp, int32_t cx, int32_t cy, int32_t a, int32_t b)
{
    Painter p(rp);
    auto plot4 = [&](int x, int y) {
        p.dot(cx + x, cy + y, true);
        if (x)
            p.dot(cx - x, cy + y, true);
        if (y) {
            p.dot(cx + x, cy - y, true);
            if (x)
                p.dot(cx - x, cy - y, true);
        }
    };
    if (a <= 0 || b <= 0) {
        line(rp, cx - a, cy - b, cx + a, cy + b);
        return;
    }
    ellipse_points(a, b, plot4);
}

bool fill_ellipse(RastPort *rp, int32_t cx, int32_t cy, int32_t a, int32_t b)
{
    if (a <= 0 || b <= 0)
        return false;
    int *half = static_cast<int *>(calloc(size_t(b) + 1, sizeof(int)));
    if (!half)
        return false;
    ellipse_points(a, b, [&](int x, int y) {
        if (x > half[y])
            half[y] = x;
    });
    Painter p(rp);
    for (int32_t y = -b; y <= b; y++) {
        int w = half[y < 0 ? -y : y];
        area(p, rp, cx - w + p.ox, cx + w + p.ox + 1, cy + y + p.oy, all_bits);
    }
    free(half);
    return true;
}

// (with AREAOUTLINE, its border in the outline pen as Draw draws it, the
// line pattern going on: from the top left corner down, then right, up and
// left, measured)
void rect_fill(RastPort *rp, int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    fill_rect(rp, x1, y1, x2, y2);
    if (!(rp->Flags & AREAOUTLINE))
        return;
    int8_t pen = rp->FgPen;
    rp->FgPen = rp->AOlPen;
    line(rp, x1, y1, x1, y2);
    line(rp, x1, y2, x2, y2);
    line(rp, x2, y2, x2, y1);
    line(rp, x2, y1, x1, y1);
    rp->FgPen = pen;
}

void write_pixel(RastPort *rp, int32_t x, int32_t y)
{
    Painter p(rp);
    p.dot(x, y, true);
}

int32_t read_pixel(RastPort *rp, int32_t x, int32_t y)
{
    const BitMap *bm = rp->BitMap;
    if (rp->Layer) {
        x += rp->Layer->bounds.MinX;
        y += rp->Layer->bounds.MinY;
    }
    if (x < 0 || y < 0 || x >= bm->BytesPerRow * 8 || y >= bm->Rows)
        return -1;
    uint32_t at = uint32_t(y) * bm->BytesPerRow + uint32_t(x >> 3);
    int pen = 0;
    for (int p = 0; p < bm->Depth && p < 8; p++)
        if (bm->Planes[p] && (bm->Planes[p][at] & (0x80 >> (x & 7))))
            pen |= 1 << p;
    return pen;
}

// Filled polygons: the vertices into the AreaInfo's table (native words)
void init_area(AreaInfo *area, void *buffer, int32_t vertices)
{
    area->VctrTbl = area->VctrPtr = static_cast<WORD *>(buffer);
    area->FlagTbl = area->FlagPtr = reinterpret_cast<BYTE *>(static_cast<WORD *>(buffer) + 2 * vertices);
    area->Count = 0;
    area->MaxCount = int16_t(vertices);
    area->FirstX = area->FirstY = 0;
}

void area_move(RastPort *rp, int32_t x, int32_t y)
{
    AreaInfo *a = rp->AreaInfo;
    if (!a || a->Count >= a->MaxCount)
        return;
    a->VctrTbl[2 * a->Count] = int16_t(x);
    a->VctrTbl[2 * a->Count + 1] = int16_t(y);
    a->FlagTbl[a->Count] = 1;           // a polygon starts
    a->Count++;
    a->FirstX = int16_t(x);
    a->FirstY = int16_t(y);
}

void area_draw(RastPort *rp, int32_t x, int32_t y)
{
    AreaInfo *a = rp->AreaInfo;
    if (!a || a->Count >= a->MaxCount)
        return;
    a->VctrTbl[2 * a->Count] = int16_t(x);
    a->VctrTbl[2 * a->Count + 1] = int16_t(y);
    a->FlagTbl[a->Count] = 0;
    a->Count++;
}

void area_end(RastPort *rp)
{
    AreaInfo *a = rp->AreaInfo;
    if (!a)
        return;
    // each polygon from its AreaMove; then the outline if asked
    int start = 0;
    while (start < a->Count) {
        int end = start + 1;
        while (end < a->Count && !a->FlagTbl[end])
            end++;
        int n = end - start;
        int *xs = static_cast<int *>(malloc(sizeof(int) * size_t(n))), *ys = static_cast<int *>(malloc(sizeof(int) * size_t(n)));
        for (int i = 0; i < n; i++) {
            xs[i] = a->VctrTbl[2 * (start + i)];
            ys[i] = a->VctrTbl[2 * (start + i) + 1];
        }
        fill_polygon(rp, xs, ys, n);
        if (rp->Flags & AREAOUTLINE) {
            int8_t pen = rp->FgPen;
            rp->FgPen = rp->AOlPen;
            uint16_t pattern = rp->LinePtrn, flags = rp->Flags;
            int8_t count = rp->linpatcnt;
            rp->LinePtrn = 0xFFFF;
            for (int i = 0; i < n; i++)
                line(rp, xs[i], ys[i], xs[(i + 1) % n], ys[(i + 1) % n]);
            rp->LinePtrn = pattern;
            rp->linpatcnt = count;
            rp->Flags = flags;
            rp->FgPen = pen;
        }
        free(xs);
        free(ys);
        start = end;
    }
    a->Count = 0;
    a->VctrPtr = a->VctrTbl;
    a->FlagPtr = a->FlagTbl;
}

void init_tmp_ras(TmpRas *t, void *buffer, int32_t length)
{
    t->RasPtr = static_cast<BYTE *>(buffer);
    t->Size = length;
}

void text(RastPort *rp, const char *s, uint32_t length) { draw_text(rp, reinterpret_cast<const uint8_t *>(s), length); }

uint32_t text_length(RastPort *rp, const char *s, uint32_t length)
{
    const TextFont *f = rp->Font;
    if (!f)
        return 0;
    uint32_t w = 0;
    for (uint32_t i = 0; i < length; i++)
        w += uint32_t(glyph(f, uint8_t(s[i])).space + rp->TxSpacing);
    return w;
}

void set_font(RastPort *rp, TextFont *font)
{
    if (!font)
        return;
    rp->Font = font;
    rp->TxHeight = font->tf_YSize;
    rp->TxWidth = font->tf_XSize;
    rp->TxBaseline = font->tf_Baseline;
}

TextFont *open_font(TextAttr *attr, bool disk)
{
    return host::font_open(reinterpret_cast<const char *>(attr->ta_Name), attr->ta_YSize, disk);
}
TextFont *bank_font(uint8_t *bank) { return host::font_of_bank(bank); }

void close_font(TextFont *font) { host::font_close(font); }

void init_bitmap(BitMap *bm, int32_t planes, int32_t width, int32_t height)
{
    memset(bm, 0, sizeof *bm);
    bm->BytesPerRow = uint16_t(((width + 15) >> 4) << 1);
    bm->Rows = uint16_t(height);
    bm->Depth = uint8_t(planes);
}

// BltBitMap: the rectangle with the minterm, for the planes of mask
int32_t blit_bitmap(BitMap *from, int32_t x1, int32_t y1, BitMap *to, int32_t x2, int32_t y2, int32_t width,
                    int32_t height, uint32_t minterm, uint32_t mask, void *)
{
    if (width <= 0 || height <= 0)
        return 0;
    // the rectangle within both bitmaps
    auto within = [](int32_t &a, int32_t &b, int32_t &size, int32_t limit_a, int32_t limit_b) {
        int32_t before = a < b ? a : b;
        if (before < 0) {
            a -= before;
            b -= before;
            size += before;
        }
        size = limit_a - a < size ? limit_a - a : size;
        size = limit_b - b < size ? limit_b - b : size;
    };
    within(x1, x2, width, from->BytesPerRow * 8, to->BytesPerRow * 8);
    within(y1, y2, height, from->Rows, to->Rows);
    // the minterm's bit ABC: A is all ones (the mask), B the source, C the destination ($CC: a copy); so for
    // a clear and a set bit of the source, what a clear and a set one of the destination become
    auto effect = [&](int index) {
        uint64_t clear = minterm >> index & 1 ? ~uint64_t(0) : 0, set = minterm >> (index + 1) & 1 ? ~uint64_t(0) : 0;
        return Effect{clear ^ set, clear};
    };
    Effect off = effect(4), on = effect(6);
    int planes = from->Depth < to->Depth ? from->Depth : to->Depth;
    int n = 0;
    for (int p = 0; p < planes; p++) {
        if (!(mask & (1 << p)) || !from->Planes[p] || !to->Planes[p])
            continue;
        n++;
        // the same plane (two BitMaps can share them): from the end when
        // the rectangle moves down or right
        bool back = from->Planes[p] == to->Planes[p] && (y2 > y1 || (y2 == y1 && x2 > x1));
        for (int j = 0; j < height; j++) {
            int y = back ? height - 1 - j : j;
            const uint8_t *source = from->Planes[p] + (y1 + y) * from->BytesPerRow;
            raster(to->Planes[p] + (y2 + y) * to->BytesPerRow, x2, x2 + width, off, on,
                   [&](int x) { return bits_at(source, from->BytesPerRow, x - x2 + x1); }, all_bits, back);
        }
    }
    return n;
}

void blit_masked(BitMap *from, int32_t x1, int32_t y1, RastPort *to, int32_t x2, int32_t y2, int32_t width,
                 int32_t height, uint32_t minterm, void *mask)
{
    // (the minterm with the mask set: $E0 copies the source, $20 its inverse)
    bool inverse = !(minterm & 0xC0);
    Painter p(to);
    int bytes = from->BytesPerRow;
    for (int32_t y = 0; y < height; y++) {
        int32_t sy = y1 + y, dy = y2 + p.oy + y;
        if (sy < 0 || sy >= from->Rows || dy < p.y0 || dy >= p.y1)
            continue;
        int32_t dx = x2 + p.ox, x0 = dx < p.x0 ? p.x0 : dx, x9 = dx + width > p.x1 ? p.x1 : dx + width;
        const uint8_t *cut = static_cast<const uint8_t *>(mask) + sy * bytes;
        for (int plane = 0; plane < from->Depth && plane < to->BitMap->Depth && plane < 8; plane++) {
            if (!(to->Mask & (1 << plane)) || !from->Planes[plane] || !to->BitMap->Planes[plane])
                continue;
            const uint8_t *source = from->Planes[plane] + sy * bytes;
            raster(to->BitMap->Planes[plane] + dy * to->BitMap->BytesPerRow, x0, x9, to_bit(inverse), to_bit(!inverse),
                   [&](int x) { return bits_at(source, bytes, x - dx + x1); },
                   [&](int x) { return bits_at(cut, bytes, x - dx + x1); });
        }
    }
}

ColorMap *get_color_map(int32_t entries)
{
    ColorMap *cm = low_new<ColorMap>();
    if (cm) {
        cm->Count = uint16_t(entries);
        cm->ColorTable = hal::allocate(uint32_t(entries) * 2, 0x10000);
    }
    return cm;
}

void free_color_map(ColorMap *map)
{
    if (!map)
        return;
    hal::release(map->ColorTable, uint32_t(map->Count) * 2);
    low_delete(map);
}

void set_rgb4_cm(ColorMap *map, int32_t n, uint32_t r, uint32_t g, uint32_t b)
{
    if (map && n >= 0 && n < map->Count)
        static_cast<UWORD *>(map->ColorTable)[n] = uint16_t((r & 15) << 8 | (g & 15) << 4 | (b & 15));
}

Region *new_region() { return low_new<Region>(); }

bool or_rect_region(Region *region, Rectangle *rect)
{
    RegionRectangle *rr = low_new<RegionRectangle>();
    if (!rr)
        return false;
    // (the rectangles as they are, not relative to the region's bounds as
    // graphics.library keeps them: only install_clip_region reads them)
    rr->bounds = *rect;
    rr->Next = region->RegionRectangle;
    if (rr->Next)
        rr->Next->Prev = rr;
    region->RegionRectangle = rr;
    if (!rr->Next) {
        region->bounds = *rect;
    } else {
        if (rect->MinX < region->bounds.MinX)
            region->bounds.MinX = rect->MinX;
        if (rect->MinY < region->bounds.MinY)
            region->bounds.MinY = rect->MinY;
        if (rect->MaxX > region->bounds.MaxX)
            region->bounds.MaxX = rect->MaxX;
        if (rect->MaxY > region->bounds.MaxY)
            region->bounds.MaxY = rect->MaxY;
    }
    return true;
}

void dispose_region(Region *region)
{
    if (!region)
        return;
    for (RegionRectangle *rr = region->RegionRectangle; rr;) {
        RegionRectangle *next = rr->Next;
        low_delete(rr);
        rr = next;
    }
    low_delete(region);
}

Layer_Info *new_layer_info() { return low_new<Layer_Info>(); }
void dispose_layer_info(Layer_Info *info) { low_delete(info); }

Layer *create_upfront_layer(Layer_Info *info, BitMap *bm, int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                            uint32_t flags, BitMap *super)
{
    Layer *l = low_new<Layer>();
    RastPort *rp = low_new<RastPort>();
    if (!l || !rp)
        return nullptr;
    l->bounds = {int16_t(x0), int16_t(y0), int16_t(x1), int16_t(y1)};
    l->Flags = uint16_t(flags);
    l->SuperBitMap = super;
    l->LayerInfo = info;
    l->rp = rp;
    l->Width = int16_t(x1 - x0 + 1);
    // one ClipRect: the whole layer (AMOS sets its bounds for its clipping)
    ClipRect *cr = low_new<ClipRect>();
    if (!cr)
        return nullptr;
    cr->bounds = l->bounds;
    l->ClipRect = cr;
    l->Height = int16_t(y1 - y0 + 1);
    // InitRastPort's values
    rp->Layer = l;
    rp->BitMap = bm;
    rp->Mask = 0xFF;
    rp->FgPen = -1;
    rp->AOlPen = -1;
    rp->DrawMode = JAM2;
    rp->LinePtrn = 0xFFFF;
    rp->linpatcnt = 15;
    rp->Flags = FRST_DOT;
    return l;
}

void delete_layer(Layer *layer)
{
    if (!layer)
        return;
    low_delete(layer->ClipRect);
    low_delete(layer->rp);
    low_delete(layer);
}

// The new region; the old one. The layer's ClipRect becomes the region's
// part of the layer (the bounds of its rectangles: AMOS's have one), or the
// whole layer without a region
Region *install_clip_region(Layer *layer, Region *region)
{
    Region *old = layer->ClipRegion;
    layer->ClipRegion = region;
    Rectangle b = layer->bounds;
    if (region && region->RegionRectangle) {
        Rectangle r = region->bounds;
        b = {int16_t(r.MinX + layer->bounds.MinX), int16_t(r.MinY + layer->bounds.MinY),
             int16_t(r.MaxX + layer->bounds.MinX), int16_t(r.MaxY + layer->bounds.MinY)};
    }
    if (layer->ClipRect)
        layer->ClipRect->bounds = b;
    return old;
}

// AvailFonts: the fonts of the ROM (topaz 8 and 9, in memory), as the
// Amiga's list (big-endian): their number, then for each its type and
// its TextAttr (name, height, style, flags); the bytes missing
int32_t avail_fonts(char *buffer, int32_t size, uint32_t types)
{
    static const char topaz[] = "topaz.font";
    int n = types & AFF_MEMORY ? 2 : 0;
    int32_t need = 2 + 10 * n;
    if (size < need)
        return need - size;
    uint8_t *p = reinterpret_cast<uint8_t *>(buffer);
    poke_w(p, uint16_t(n));
    for (int i = 0; i < n; i++) {
        uint8_t *e = p + 2 + 10 * i;
        poke_w(e, AFF_MEMORY);
        poke_l(e + 2, guest_constant(topaz, sizeof topaz));
        poke_w(e + 6, uint16_t(8 + i));
        e[8] = 0;
        e[9] = FPF_ROMFONT;
    }
    return 0;
}
void own_blitter() {}
void disown_blitter() {}
void wait_blit() {}
void load_view(View *) {}

// GfxFunc's functions: the registers of graphics.library's calls
void gfx_call(int16_t lvo, AllRegs &r)
{
    RastPort *rp = ptr<RastPort>(r.a[1]);
    int32_t d0 = int32_t(r.d[0]), d1 = int32_t(r.d[1]), d2 = int32_t(r.d[2]), d3 = int32_t(r.d[3]);
    switch (lvo) {
    case -60:   // Text(rp, a0 string, d0 count)
        text(rp, ptr<char>(r.a[0]), uint32_t(uint16_t(d0)));
        return;
    case -180:  // DrawEllipse(rp, d0 cx, d1 cy, d2 a, d3 b)
        draw_ellipse(rp, int16_t(d0), int16_t(d1), int16_t(d2), int16_t(d3));
        return;
    case -240:  // Move
        move(rp, int16_t(d0), int16_t(d1));
        return;
    case -246:  // Draw(rp, d0, d1)
        draw(rp, int16_t(d0), int16_t(d1));
        return;
    case -306:  // RectFill(rp, d0..d3)
        rect_fill(rp, int16_t(d0), int16_t(d1), int16_t(d2), int16_t(d3));
        return;
    case -324:  // WritePixel(rp, d0, d1)
        write_pixel(rp, int16_t(d0), int16_t(d1));
        r.d[0] = 0;
        return;
    case -336:  // PolyDraw(rp, d0 count, a0 points)
        poly_draw(rp, int16_t(d0), ptr<int16_t>(r.a[0]));
        return;
    }
    host::missing("graphics.library function", reinterpret_cast<const void *>(intptr_t(lvo)));
}

uint32_t system_copper() { return 0; }
uint16_t system_bplcon0() { return 0x0200; }

} // namespace amos::hal
