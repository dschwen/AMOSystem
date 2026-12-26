// Turbo Plus: areas of a screen moved by the blitter, at once or stored and done later or in the vertical blank (R02b-
// R030, R044/R045, R08d-R092, R139, R13c/R13d, R145), and a screen's bitplanes exchanged, turned round and
// moved (R04d-R051).

#include "ext/turbo.h"
#include "ext/vbl.h"
#include "hal/chips.h"
#include "hal/gfx.h"
#include "hal/system.h"

#include <graphics/rastport.h>

using namespace amos;
using namespace amos::turbo;

namespace {

// A blit from the A channel to the D one, the same for each bitplane but for the places
struct Blit {
    uint16_t planes;                    // (0: none)
    uint16_t first_mask, last_mask, modulo, con0, con1, size;
    uint32_t from[6], to[6];
};
constexpr int Stored = 96;
Blit store[Stored];
struct {
    bool on, runs;                      // Blit Int On; Blit Int Wait 0: it works
    int first, last;
} interrupt;

// Those bitplanes that Set Planes, or the pens' mask, leaves on
void run(const Blit &b)
{
    volatile struct Custom &c = hal::custom();
    uint8_t mask = ptr<RastPort>(wdata().RastPort)->Mask;
    hal::own_blitter();
    for (int p = 0; p < b.planes; p++) {
        if (!(mask >> p & 1))
            continue;
        hal::wait_blit();
        c.bltafwm = b.first_mask;
        c.bltalwm = b.last_mask;
        c.bltamod = b.modulo;
        c.bltdmod = b.modulo;
        c.bltcon0 = b.con0;
        c.bltcon1 = b.con1;
        c.bltapt = ptr<uint8_t>(b.from[p]);
        c.bltdpt = ptr<uint8_t>(b.to[p]);
        hal::blit(b.size);
    }
    hal::wait_blit();
    hal::disown_blitter();
}

// The area of whole words x1,y1 to x2,y2 of a screen
struct Area {
    Planes of;
    int32_t row, at, width, height;     // the bytes of a line, the place, the area's bytes and lines
    int32_t y1, y2;
};
Area area(int32_t n, int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    Planes p = planes_of(n);
    int32_t row = p.screen->EcTLigne;
    x1 = int16_t(x1 & ~15);
    x2 = int16_t(x2 & ~15);
    if (uint16_t(y2) > uint16_t(p.screen->EcTy) || y1 < 0 || x1 < 0 || x1 >= x2 || int16_t(y1) >= int16_t(y2))
        fon_call();
    if (x2 > row * 8)
        x2 = row * 8;
    if (x1 >= x2)
        fon_call();
    return {p, row, y1 * row + x1 / 8, (x2 - x1) / 8, y2 - y1, y1, y2};
}

// The area moved by so many bytes in its bitplanes, the last ones first if back
Blit blit(const Area &a, int32_t by, bool back)
{
    Blit b = {};
    b.planes = a.of.screen->EcNPlan;
    b.first_mask = b.last_mask = 0xFFFF;
    b.modulo = uint16_t(a.row - a.width);
    b.con0 = 0x09F0;
    b.con1 = back ? 2 : 0;
    b.size = uint16_t((a.height << 6) + a.width / 2);
    int32_t at = a.at + (back ? (a.height - 1) * a.row + a.width - 2 : 0);
    for (int p = 0; p < b.planes && p < 6; p++) {
        b.from[p] = a.of.planes[p] + uint32_t(at);
        b.to[p] = b.from[p] + uint32_t(by);
    }
    return b;
}

// BLIT LEFT: an area shifted in itself by 1 to 15 pixels: to the right, or (below 0) to the left
Blit sideways(const Area &a, int32_t shift)
{
    bool left = shift < 0;
    int n = (left ? -shift : shift) & 15;
    if (!n)
        fon_call();
    Blit b = blit(a, 0, left);
    b.con0 = uint16_t(b.con0 | n << 12);
    b.last_mask = uint16_t(left ? 0xFFFF >> n : 0xFFFF << n);
    return b;
}

// BLIT UP: an area moved by lines: down, or (below 0) up; not out of the screen
Blit upright(const Area &a, int32_t lines)
{
    if (!lines)
        fon_call();
    int32_t height = a.of.screen->EcTy, by = lines;
    if (lines > 0 && a.y2 + lines > height)
        by = height - a.y2;
    if (lines < 0 && a.y1 + lines < 0)
        by = -a.y1;
    return blit(a, by * a.row, lines > 0);
}

Blit &stored(int32_t n)
{
    if (n <= 0 || n > Stored)
        fon_call();
    return store[n - 1];
}

void range(int32_t first, int32_t last)
{
    if (int16_t(last) < int16_t(first) || int16_t(first) < 1 || int16_t(last) > Stored)
        fon_call();
}

// BLIT INT ON: the stored blits of the range in each vertical blank
void blit_interrupt()
{
    if (!interrupt.on || !interrupt.runs)
        return;
    for (int i = interrupt.first; i <= interrupt.last; i++)
        if (store[i].planes)
            run(store[i]);
}

// PLANE OFFSET's bytes for each screen's bitplanes
int32_t offsets[8][6];

int plane_number(const Screen *s, int32_t n)
{
    if (n <= 0 || int16_t(n) > int16_t(s->EcNPlan))
        fon_call();
    return int16_t(n) - 1;
}
// f with each of the screen's three lists of bitplanes
template <typename F> void each_list(Screen *s, F f)
{
    f(s->EcLogic);
    f(s->EcPhysic);
    f(s->EcCurrent);
}

} // namespace

namespace amos::turbo {

void blits_default()
{
    interrupt = {};
    ext3::vbl_remove(blit_interrupt);
    for (Blit &b : store)
        b.planes = 0;
    for (auto &screen : offsets)
        for (int32_t &o : screen)
            o = 0;
}

} // namespace amos::turbo

extern "C" {

// BLIT LEFT screen,x1,y1 To x2,y2,shift; BLIT UP screen,x1,y1 To x2,y2,lines
void turbo_blit_left(int32_t n, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t shift)
{
    // (0: the library copies the area to itself)
    Area a = area(n, x1, y1, x2, y2);
    if (shift & 15)
        run(sideways(a, shift));
}
void turbo_blit_up(int32_t n, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t lines)
{
    // (downwards it comes out at the left border of the screen, as with the library)
    Area a = area(n, x1, y1, x2, y2);
    if (!lines)
        return;
    Blit b = upright(a, lines);
    for (uint32_t &to : b.to)
        if (lines > 0 && to)
            to -= uint32_t(a.at % a.row);
    run(b);
}

// BLIT STORE LEFT, BLIT STORE UP screen,n,x1,y1 To x2,y2,...: kept as number n (1 to 96) for Multi Blit and Blit Int On
void turbo_blit_store_left(int32_t screen, int32_t n, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t shift)
{
    Blit &b = stored(n);
    if (b.planes)
        fail(11);
    b = sideways(area(screen, x1, y1, x2, y2), shift);
}
void turbo_blit_store_up(int32_t screen, int32_t n, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t lines)
{
    Blit &b = stored(n);
    if (b.planes)
        fail(11);
    b = upright(area(screen, x1, y1, x2, y2), lines);
}

// MULTI BLIT first To last; BLIT ERASE n (below 0: all); BLIT SPEED n,shift: another shift for a Blit Store Left
void turbo_multi_blit(int32_t first, int32_t last)
{
    range(first, last);
    for (int i = int16_t(first) - 1; i < int16_t(last); i++) {
        if (!store[i].planes)
            fail(12);
        run(store[i]);
    }
}
void turbo_blit_erase(int32_t n)
{
    if (n >= 0) {
        stored(n).planes = 0;
        return;
    }
    for (Blit &b : store)
        b.planes = 0;
}
void turbo_blit_speed(int32_t n, int32_t shift)
{
    shift &= 15;
    if (!shift || n < 1 || n > Stored)
        fon_call();
    Blit &b = store[n - 1];
    if (!b.planes)
        fail(12);
    if (b.last_mask & 1)
        b.last_mask = uint16_t(0xFFFF >> shift);
    else if (b.last_mask & 0x8000)
        b.last_mask = uint16_t(0xFFFF << shift);
    else
        return;
    b.con0 = uint16_t(0x09F0 | shift << 12);
}

// BLIT CLEAR plane: a bitplane of the current screen; below 0: all those the mask leaves on
void turbo_blit_clear(int32_t plane)
{
    const Screen *s = screen();
    if (!plane || (plane > 0 && int16_t(plane) > int16_t(s->EcNPlan)))
        fon_call();
    uint8_t mask = plane < 0 ? uint8_t(ptr<RastPort>(wdata().RastPort)->Mask) : uint8_t(1 << (plane - 1));
    volatile struct Custom &c = hal::custom();
    hal::own_blitter();
    for (int p = 0; p < s->EcNPlan && p < 6; p++) {
        if (!(mask >> p & 1))
            continue;
        hal::wait_blit();
        c.bltadat = 0;
        c.bltdmod = 0;
        c.bltafwm = 0xFFFF;
        c.bltalwm = 0xFFFF;
        c.bltcon0 = 0x01F0;
        c.bltcon1 = 0;
        c.bltdpt = ptr<uint8_t>(s->EcLogic[p]);
        hal::blit(uint16_t((s->EcTy << 6) + s->EcTLigne / 2));
    }
    hal::wait_blit();
    hal::disown_blitter();
}

// BLIT INT ON first To last; BLIT INT CHANGE first To last; BLIT INT WAIT n: 0 it starts, else it waits; BLIT INT OFF
void turbo_blit_int_on(int32_t first, int32_t last)
{
    range(first, last);
    if (interrupt.on)
        fail(13);
    interrupt.on = true;
    interrupt.first = int16_t(first) - 1;
    interrupt.last = int16_t(last) - 1;
    ext3::vbl_add(blit_interrupt);
}
void turbo_blit_int_change(int32_t first, int32_t last)
{
    range(first, last);
    if (!interrupt.on)
        fail(23);
    interrupt.first = int16_t(first) - 1;
    interrupt.last = int16_t(last) - 1;
}
void turbo_blit_int_wait(int32_t n) { interrupt.runs = n == 0; }
void turbo_blit_int_off()
{
    interrupt.on = false;
    ext3::vbl_remove(blit_interrupt);
}

// PLANE SWAP screen,plane,plane; PLANE SHIFT UP, PLANE SHIFT DOWN screen,first To last: the bitplanes in another order
void turbo_plane_swap(int32_t n, int32_t a, int32_t b)
{
    Screen *s = planes_of(n).screen;
    if (s->EcNPlan == 1)
        fon_call();
    int p = plane_number(s, a), q = plane_number(s, b);
    each_list(s, [&](be_u32 *list) {
        uint32_t t = list[p];
        list[p] = list[q];
        list[q] = t;
    });
}
void turbo_plane_shift_up(int32_t n, int32_t first, int32_t last)
{
    if (first <= 0 || int16_t(last) <= int16_t(first))
        fon_call();
    Screen *s = planes_of(n).screen;
    int p = plane_number(s, first), q = plane_number(s, last);
    each_list(s, [&](be_u32 *list) {
        uint32_t t = list[q];
        for (int i = q; i > p; i--)
            list[i] = list[i - 1];
        list[p] = t;
    });
}
void turbo_plane_shift_down(int32_t n, int32_t first, int32_t last)
{
    if (first <= 0 || int16_t(last) <= int16_t(first))
        fon_call();
    Screen *s = planes_of(n).screen;
    int p = plane_number(s, first), q = plane_number(s, last);
    each_list(s, [&](be_u32 *list) {
        uint32_t t = list[p];
        for (int i = p; i < q; i++)
            list[i] = list[i + 1];
        list[q] = t;
    });
}

// PLANE OFFSET screen,plane,x,y: x bytes and y lines more for a bitplane, for Plane Update (0,0: none; plane below 0: none
// for all); PLANE UPDATE screen: the display made with them, the screen left as it was
void turbo_plane_offset(int32_t n, int32_t plane, int32_t x, int32_t y)
{
    const Screen *s = planes_of(n).screen;
    if (n < 0 || n > 7)
        fon_call();
    if (int16_t(plane) < 0) {
        for (int32_t &o : offsets[n])
            o = 0;
        return;
    }
    int p = plane_number(s, int16_t(plane));
    int32_t by = int32_t(int16_t(y)) * s->EcTLigne + x;
    offsets[n][p] = by ? offsets[n][p] + by : 0;
}
void turbo_plane_update(int32_t n)
{
    Screen *s = planes_of(n).screen;
    if (n < 0 || n > 7)
        fon_call();
    be_u32 *lists = reinterpret_cast<be_u32 *>(s);          // (the three lists of six, the screen's first fields)
    uint32_t kept[18];
    for (int i = 0; i < 18; i++)
        kept[i] = lists[i];
    each_list(s, [&](be_u32 *list) {
        for (int p = 0; p < s->EcNPlan && p < 6; p++)
            list[p] = list[p] + uint32_t(offsets[n][p]);
    });
    Regs r;
    ec_call(ec::CopForce, r);
    for (int i = 0; i < 18; i++)
        lists[i] = kept[i];
}
}

#if !defined(__mc68000__)
#include "runtime/bindings/ext_turbo_blits.inc"
#endif
