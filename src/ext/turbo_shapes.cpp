// Turbo Plus: checks (areas with numbers), drawing from the graphic cursor (R ...), objects (drawings kept as steps),
// 3-D lines, stars, F Circle, F Draw. The library's routines are R00e-R04a and R140-R151.

#include "core/guest_scratch.h"
#include "ext/turbo.h"
#include "ext/vbl.h"
#include "hal/chips.h"
#include "hal/files.h"
#include "hal/gfx.h"
#include "hal/system.h"
#include "lib/strings.h"

#include <graphics/rastport.h>

using namespace amos;
using namespace amos::turbo;

namespace {

RastPort *rastport() { return ptr<RastPort>(wdata().RastPort); }

// Memory of the system, cleared; error 24 without
template <typename T> T *allocate(uint32_t count)
{
    T *p = static_cast<T *>(hal::allocate(count * uint32_t(sizeof(T)), 0x10001));
    if (!p)
        error(24);
    return p;
}
template <typename T> void release(T *&p, uint32_t count)
{
    if (p)
        hal::release(p, count * uint32_t(sizeof(T)));
    p = nullptr;
}

// ---- checks ---------------------------------------------------------------------------------

struct Check {
    int16_t number, x1, x2, y1, y2;     // (number -1: reset)
};
Check *checks;
uint32_t check_count;

// The first area from first to last that has the point: its number, 0 if there is none
int32_t check(int32_t first, int32_t last, int32_t x, int32_t y)
{
    if (!check_count)
        fail(1);
    if (int16_t(last) > int16_t(check_count) || int16_t(first) < 1 || int16_t(last) < int16_t(first))
        fon_call();
    for (int i = int16_t(first) - 1; i < int16_t(last); i++) {
        const Check &c = checks[i];
        if (c.number >= 0 && int16_t(x) <= c.x2 && int16_t(x) >= c.x1 && int16_t(y) <= c.y2 && int16_t(y) >= c.y1)
            return c.number;
    }
    return 0;
}
void erase_checks()
{
    release(checks, check_count);
    check_count = 0;
}

// The zone of AMOS's Set Zone at hardware coordinates, or at the current screen's
int32_t zone(int function, int32_t x, int32_t y)
{
    Regs r;
    r.d[1] = uint32_t(x);
    r.d[2] = uint32_t(y);
    r.d[3] = 0;
    r.d[5] = 8;
    sy_call(function, r);
    return uint16_t(r.d[1]);
}

// ---- objects -------------------------------------------------------------------------------------

enum : int16_t { Draw = 0, Stop = 1, Attributes = 2, Move = -1 };
struct Step {
    int16_t kind, a, b;
};
struct Object {
    Step *steps;
    uint32_t count;
};
Object *objects;
uint32_t object_limit;

Object &object(int32_t n)
{
    if (int16_t(n) > int16_t(object_limit))
        fail(18);
    if (int16_t(n) < 1)
        fail(3);
    return objects[int16_t(n) - 1];
}

// DEFINE ...: a step of an object (error `many`: it has fewer)
void define(int32_t n, int32_t step, Step s, uint32_t many)
{
    if (step <= 0)
        fon_call();
    Object &o = object(n);
    if (int16_t(step) > int16_t(o.count))
        fail(many);
    if (!o.steps)
        fail(3);
    o.steps[int16_t(step) - 1] = s;
}

// The steps drawn, each place through at(a, b)
template <typename F> void draw_object(int32_t n, F at)
{
    if (n <= 0)
        fon_call();
    const Object &o = object(n);
    if (!o.steps)
        fail(3);
    RastPort *rp = rastport();
    for (uint32_t i = 0; i < o.count; i++) {
        Step s = o.steps[i];
        if (s.kind == Stop)
            return;
        if (s.kind > 0) {
            hal::set_a_pen(rp, uint32_t(int32_t(s.a)));
            hal::set_draw_mode(rp, uint32_t(int32_t(s.b)));
            continue;
        }
        at(s.a, s.b);
        if (s.kind < 0) {
            rp->cp_x = s.a;
            rp->cp_y = s.b;
        } else {
            hal::draw(rp, s.a, s.b);
        }
    }
}

// OBJECT MAG DRAW's size: so many times as large, or (below 0) as small
int16_t magnified(int16_t v, int32_t size)
{
    int16_t s = int16_t(size);
    if (size >= 0)
        return int16_t(int32_t(v) * s);
    s = int16_t(-s);
    return s ? int16_t(v / s) : v;
}

void erase_object(Object &o)
{
    release(o.steps, o.count);
    o.count = 0;
}
void forget_objects()
{
    for (uint32_t i = 0; i < object_limit; i++)
        erase_object(objects[i]);
    release(objects, object_limit);
    object_limit = 0;
}

constexpr uint32_t ObjectFile = 0x4F424A45;     // "OBJE"

// A file's name as it is given (error 21: over 80 characters)
void file_name(GuestString name, char *to)
{
    if (name.size() > 80)
        error(21);
    name.copy_to(to, 0, name.size());
    to[name.size()] = 0;
}

// ---- Line 3d ------------------------------------------------------------------------------------------

int16_t eye_x = 160, eye_y = 100;

// (v * 128 / z, the quotient's word; the dividend's if it does not fit)
int16_t projected(int32_t v, int32_t z, int16_t eye)
{
    int32_t dividend = int32_t(uint32_t(v) << 7);
    int16_t divisor = int16_t(z);
    if (!divisor)
        error(20);
    int64_t q = int64_t(dividend) / divisor;
    return int16_t((q > 32767 || q < -32768 ? int16_t(dividend) : int16_t(q)) + eye);
}

// ---- stars ---------------------------------------------------------------------------------------------

struct Star {
    int16_t x, y, dx, dy;
};
struct Stars {
    Star *star;
    uint32_t count;
    int16_t x0, y0, x1, y1;             // where they may be
    const Screen *screen;               // the one they were reserved in: those of the interrupt
    bool interrupt, clears;             // Stars Int On; its parameter: the bitplane cleared first
} stars;

void need_stars()
{
    if (!stars.count)
        fon_call();
}

// A star a step further, round at the borders. (Past the first one the library adds the place to the last border's own
// register: the stars after it in the same move go round there)
void move_star(Star &s, Stars &borders, bool down)
{
    auto step = [](int16_t &v, int16_t by, int16_t low, int16_t &high) {
        if (!by)
            return;
        int16_t to = int16_t(v + by);
        if (to >= high)
            to = int16_t(to - high);
        else if (to < low)
            to = high = int16_t(high + to);
        v = to;
    };
    step(s.x, s.dx, borders.x0, borders.x1);
    if (down)
        step(s.y, s.dy, borders.y0, borders.y1);
}
void plot(const Screen *s, int16_t x, int16_t y)
{
    int32_t row = s->EcTLigne, at = y * row + (x >> 3);
    if (y >= 0 && at >= 0 && at < row * s->EcTy)
        ptr<uint8_t>(s->EcLogic[0])[at] |= uint8_t(0x80 >> (x & 7));
}

// STARS INT ON: in the vertical blank. Only from side to side
void stars_interrupt()
{
    if (!stars.interrupt || !stars.count)
        return;
    const Screen *s = stars.screen;
    if (stars.clears) {
        uint8_t *plane = ptr<uint8_t>(s->EcLogic[0]);
        for (uint32_t i = 0, n = uint32_t(s->EcTLigne) * s->EcTy; i < n; i++)
            plane[i] = 0;
    }
    Stars borders = stars;
    for (uint32_t i = 0; i < stars.count; i++) {
        Star was = stars.star[i];
        move_star(stars.star[i], borders, false);
        plot(s, was.x, was.y);
    }
}

void erase_stars()
{
    stars.interrupt = false;
    ext3::vbl_remove(stars_interrupt);
    release(stars.star, stars.count);
    stars.count = 0;
}

// ---- F Draw ------------------------------------------------------------------------------------------------

struct Point {
    int16_t x, y;
};

// The point of a line at x (or y) = border, found by halving it
Point cut(Point a, Point b, int16_t border, bool upright)
{
    for (int i = 0; i < 64; i++) {
        Point m = {int16_t(int16_t(a.x + b.x) >> 1), int16_t(int16_t(a.y + b.y) >> 1)};
        int16_t at = upright ? m.x : m.y;
        if (at == border)
            return m;
        (at < border ? a : b) = m;
    }
    return a;
}

// R04b: a line of the pen in all the bitplanes, within the screen's clipping, by the blitter's line mode; the graphic
// cursor at its end
void draw_line(Point a, Point b)
{
    RastPort *rp = rastport();
    const Screen *s = screen();
    rp->cp_x = b.x;
    rp->cp_y = b.y;
    int16_t x0 = int16_t(s->EcClipX0), y0 = int16_t(s->EcClipY0), x1 = int16_t(s->EcClipX1 - 1),
            y1 = int16_t(s->EcClipY1 - 1);
    auto exchange = [&] {
        Point t = a;
        a = b;
        b = t;
    };
    if (a.x > b.x)
        exchange();
    if (b.x > x1) {
        if (a.x > x1)
            return;
        b = cut(a, b, x1, true);
    }
    if (a.x < x0) {
        if (b.x <= x0)
            return;
        a = cut(a, b, x0, true);
    }
    if (a.y > b.y)
        exchange();
    if (b.y > y1) {
        if (a.y > y1)
            return;
        b = cut(a, b, y1, false);
    }
    if (a.y < y0) {
        if (b.y <= y0)
            return;
        a = cut(a, b, y0, false);
    }
    // the octant (BLTCON1), the longer side
    int dx = b.x - a.x, dy = b.y - a.y;
    bool left = dx < 0, up = dy < 0;
    dx = left ? -dx : dx;
    dy = up ? -dy : dy;
    bool flat = int16_t(dx - dy) >= 0;
    uint16_t octant = uint16_t(flat ? (left ? (up ? 29 : 21) : up ? 25 : 17) : left ? (up ? 13 : 9) : up ? 5 : 1);
    int longer = flat ? dx : dy, shorter = flat ? dy : dx;
    int first = 4 * shorter - 2 * longer;
    if (first < 0)
        octant |= 64;
    uint16_t row = s->EcTLigne, shift = uint16_t((a.x & 15) << 12);
    uint32_t place = uint32_t(uint16_t(a.y)) * row + uint32_t(uint16_t(a.x) >> 4) * 2;
    volatile struct Custom &c = hal::custom();
    hal::own_blitter();
    for (int p = 0; p < s->EcNPlan && p < 6; p++) {
        hal::wait_blit();
        uint8_t *at = ptr<uint8_t>(s->EcLogic[p] + place);
        c.bltafwm = 0xFFFF;
        c.bltalwm = 0xFFFF;
        c.bltcmod = row;
        c.bltdmod = row;
        c.bltbmod = uint16_t(4 * shorter);
        c.bltamod = uint16_t(first - 2 * longer);
        c.bltadat = 0x8000;
        c.bltcon0 = uint16_t(shift | (uint8_t(rp->FgPen) >> p & 1 ? 0x0BFA : 0x0B0A));
        c.bltcon1 = octant;
        c.bltcpt = at;
        c.bltdpt = at;
        hal::custom_word(0x52) = uint16_t(first);
        hal::blit(uint16_t(((longer + 1) << 6) + 2));
    }
    hal::wait_blit();
    hal::disown_blitter();
}

} // namespace

namespace amos::turbo {

void shapes_default()
{
    erase_stars();
    forget_objects();
    erase_checks();
}

} // namespace amos::turbo

extern "C" {

// RESERVE CHECK n, CHECK ERASE, SET CHECK n,x1,y1 To x2,y2, RESET CHECK n
void turbo_reserve_check(int32_t n)
{
    if (n > 32000 || n < 0)
        fon_call();
    if (check_count)
        fail(0);
    checks = allocate<Check>(uint32_t(n));
    check_count = uint32_t(n);
}
void turbo_check_erase()
{
    if (!check_count)
        fail(1);
    erase_checks();
}
void turbo_set_check(int32_t n, int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    if (n <= 0 || x1 < 0 || y1 < 0 || x2 < 0 || y2 < 0 || uint16_t(n) > check_count || !uint16_t(n))
        fon_call();
    checks[uint16_t(n) - 1] = {int16_t(n), int16_t(x1), int16_t(x2), int16_t(y1), int16_t(y2)};
}
void turbo_reset_check(int32_t n)
{
    if (!check_count)
        fail(1);
    if (uint16_t(n) < 1 || uint16_t(n) > check_count)
        fon_call();
    checks[uint16_t(n) - 1].number = -1;
}

// =CHECK(first To last,x,y), =HIT SPR CHECK(first To last,x,y,sprite), =HIT BOB CHECK(first To last,x,y,bob): the
// area of a point, of a sprite's or a bob's place moved by x,y
int32_t turbo_check(int32_t first, int32_t last, int32_t x, int32_t y) { return check(first, last, x, y); }
int32_t turbo_hit_spr_check(int32_t first, int32_t last, int32_t x, int32_t y, int32_t sprite)
{
    if (!check_count)
        fail(1);
    Regs r;
    r.d[1] = uint32_t(sprite);
    sy_call(sy::XYSp, r);
    r.d[1] += uint32_t(x);
    r.d[2] += uint32_t(y);
    r.d[3] = 0;
    sy_call(sy::XyScr, r);
    return check(first, last, int16_t(r.d[1]), int16_t(r.d[2]));
}
int32_t turbo_hit_bob_check(int32_t first, int32_t last, int32_t x, int32_t y, int32_t bob)
{
    if (!check_count)
        fail(1);
    Regs r;
    r.d[1] = uint32_t(bob);
    sy_call(sy::XYBob, r);
    return check(first, last, int32_t(r.d[1]) + x, int32_t(r.d[2]) + y);
}

// =HIT SPR ZONE(x,y,sprite), =HIT BOB ZONE(x,y,bob): the same with AMOS's zones
int32_t turbo_hit_spr_zone(int32_t x, int32_t y, int32_t sprite)
{
    if (sprite < 0 || uint16_t(sprite) >= 64)
        fon_call();
    const be_u16 *entry = &wdata().HsTAct[4 * uint16_t(sprite)];
    return zone(sy::ZoHd, int32_t(entry[1]) + x, int32_t(entry[2]) + y);
}
int32_t turbo_hit_bob_zone(int32_t x, int32_t y, int32_t bob)
{
    Regs r;
    r.d[1] = uint32_t(bob);
    sy_call(sy::XYBob, r);
    return zone(sy::ZoGr, int32_t(r.d[1]) + x, int32_t(r.d[2]) + y);
}

// R MOVE x,y; R HOME x,y; R DRAW x,y; R BOX w,h; R BAR w,h: from the graphic cursor
void turbo_r_move(int32_t x, int32_t y)
{
    RastPort *rp = rastport();
    rp->cp_x = int16_t(rp->cp_x + x);
    rp->cp_y = int16_t(rp->cp_y + y);
}
void turbo_r_home(int32_t x, int32_t y)
{
    RastPort *rp = rastport();
    rp->cp_x = int16_t(x);
    rp->cp_y = int16_t(y);
}
void turbo_r_draw(int32_t x, int32_t y)
{
    RastPort *rp = rastport();
    hal::draw(rp, int16_t(rp->cp_x + x), int16_t(rp->cp_y + y));
}
void turbo_r_box(int32_t w, int32_t h)
{
    RastPort *rp = rastport();
    int16_t x = rp->cp_x, y = rp->cp_y, right = int16_t(x + w), low = int16_t(y + h);
    hal::draw(rp, right, y);
    hal::draw(rp, right, low);
    hal::draw(rp, x, low);
    hal::draw(rp, x, y);
}
void turbo_r_bar(int32_t w, int32_t h)
{
    if (w < 0 || h < 0)
        fon_call();
    RastPort *rp = rastport();
    hal::rect_fill(rp, rp->cp_x, rp->cp_y, int16_t(rp->cp_x + w), int16_t(rp->cp_y + h));
}

// OBJECT LIMIT n: the objects there can be (0: none any more, all erased before)
void turbo_object_limit(int32_t n)
{
    if (n < 0)
        fon_call();
    if (n > 32000)
        fail(16);
    if (n) {
        if (object_limit)
            fail(14);
        objects = allocate<Object>(uint32_t(n));
        object_limit = uint32_t(n);
        return;
    }
    if (!object_limit)
        fail(15);
    for (uint32_t i = 0; i < object_limit; i++)
        if (objects[i].steps)
            fail(17);
    forget_objects();
}

// RESERVE OBJECT object,steps; OBJECT ERASE object (below 0: all of them)
void turbo_reserve_object(int32_t n, int32_t steps)
{
    if (steps <= 0)
        fon_call();
    if (int16_t(n) > int16_t(object_limit))
        fail(18);
    if (int16_t(n) < 1)
        fon_call();
    Object &o = object(n);
    if (o.steps)
        fail(2);
    o.steps = allocate<Step>(uint16_t(steps));
    o.count = uint16_t(steps);
}
void turbo_object_erase(int32_t n)
{
    if (n < 0) {
        for (uint32_t i = 0; i < object_limit; i++)
            erase_object(objects[i]);
        return;
    }
    if (n > 32000)
        fon_call();
    if (int16_t(n) > int16_t(object_limit))
        fail(18);
    if (!n)
        fon_call();
    Object &o = object(n);
    if (!o.steps)
        fail(3);
    erase_object(o);
}

// DEFINE DRAW object,step To x,y; DEFINE MOVE object,step To x,y; DEFINE ATTR object,step To pen,mode; DEFINE STOP object,step
void turbo_define_draw(int32_t n, int32_t step, int32_t x, int32_t y) { define(n, step, {Draw, int16_t(x), int16_t(y)}, 4); }
void turbo_define_move(int32_t n, int32_t step, int32_t x, int32_t y) { define(n, step, {Move, int16_t(x), int16_t(y)}, 5); }
void turbo_define_attr(int32_t n, int32_t step, int32_t pen, int32_t mode)
{
    define(n, step, {Attributes, int16_t(pen), int16_t(mode)}, 6);
}
void turbo_define_stop(int32_t n, int32_t step) { define(n, step, {Stop, 0, 0}, 5); }

// OBJECT DRAW object; R OBJECT DRAW object,x,y; OBJECT MAG DRAW object,size; R OBJECT MAG DRAW object,x,y,size
void turbo_object_draw(int32_t n)
{
    draw_object(n, [](int16_t &, int16_t &) {});
}
void turbo_r_object_draw(int32_t n, int32_t x, int32_t y)
{
    draw_object(n, [&](int16_t &a, int16_t &b) {
        a = int16_t(a + x);
        b = int16_t(b + y);
    });
}
void turbo_object_mag_draw(int32_t n, int32_t size)
{
    draw_object(n, [&](int16_t &a, int16_t &b) {
        a = magnified(a, size);
        b = magnified(b, size);
    });
}
void turbo_r_object_mag_draw(int32_t n, int32_t x, int32_t y, int32_t size)
{
    draw_object(n, [&](int16_t &a, int16_t &b) {
        a = int16_t(magnified(a, size) + x);
        b = int16_t(magnified(b, size) + y);
    });
}

// OBJECT SAVE name$,first To last: "OBJE", their number - 1, then each one's number of steps and its steps
void turbo_object_save(GuestString name, int32_t first, int32_t last)
{
    char text[84];
    file_name(name, text);
    hal::File file = hal::open(text, hal::ModeNewFile);
    if (!file)
        return;
    uint8_t head[6];
    poke_l(head, ObjectFile);
    poke_w(head + 4, uint16_t(last - first));
    hal::write(file, head, 6);
    for (int32_t n = int16_t(first); n >= 1 && n <= int16_t(last) && n <= int32_t(object_limit); n++) {
        const Object &o = objects[n - 1];
        if (!o.steps)
            continue;
        poke_w(head, uint16_t(o.count));
        hal::write(file, head, 2);
        for (uint32_t i = 0; i < o.count; i++) {
            poke_w(head, uint16_t(o.steps[i].kind));
            poke_w(head + 2, uint16_t(o.steps[i].a));
            poke_w(head + 4, uint16_t(o.steps[i].b));
            hal::write(file, head, 6);
        }
    }
    hal::close(file);
}

// OBJECT LOAD name$,first: a file's objects, from the first one on, until one is there already
void turbo_object_load(GuestString name, int32_t first)
{
    char text[84];
    file_name(name, text);
    hal::File file = hal::open(text, hal::ModeOldFile);
    if (!file)
        return;
    uint8_t b[6];
    uint32_t problem = 0;
    if (hal::read(file, b, 6) == 6) {
        int32_t n = int16_t(first), last = n + int16_t(peek_w(b + 4));
        if (peek_l(b) != ObjectFile)
            problem = 7;
        else if (n < 1 || last > int32_t(object_limit))
            problem = 18;
        for (; !problem && n <= last && hal::read(file, b, 2) == 2 && !objects[n - 1].steps; n++) {
            uint32_t count = peek_w(b);
            Step *steps = static_cast<Step *>(hal::allocate(count * uint32_t(sizeof(Step)), 0x10001));
            if (!steps) {
                hal::close(file);
                error(24);
            }
            objects[n - 1] = {steps, count};
            for (uint32_t i = 0; i < count && hal::read(file, b, 6) == 6; i++)
                steps[i] = {int16_t(peek_w(b)), int16_t(peek_w(b + 2)), int16_t(peek_w(b + 4))};
        }
    }
    hal::close(file);
    if (problem)
        fail(problem);
}

// EYE 3D x,y; LINE 3D x1,y1,z1 To x2,y2,z2
void turbo_eye_3d(int32_t x, int32_t y)
{
    eye_x = int16_t(x);
    eye_y = int16_t(y);
}
void turbo_line_3d(int32_t x1, int32_t y1, int32_t z1, int32_t x2, int32_t y2, int32_t z2)
{
    if (!z1 || !z2)
        error(20);
    RastPort *rp = rastport();
    hal::move(rp, projected(x1, z1, eye_x), projected(y1, z1, eye_y));
    hal::draw(rp, projected(x2, z2, eye_x), projected(y2, z2, eye_y));
}

// RESERVE STARS n; STARS ERASE; DEFINE STAR star,x,y,dx,dy; STARS CLIP x1,y1,x2,y2; STARS SPEED first To last,dx,dy
void turbo_reserve_stars(int32_t n)
{
    if (n <= 0 || n > 4000)
        fon_call();
    if (stars.count)
        fail(8);
    const Screen *s = screen();
    stars = {allocate<Star>(uint32_t(n)), uint32_t(n), 0, 0, int16_t(s->EcTx - 1), int16_t(s->EcTy - 1), s, false, false};
}
void turbo_stars_erase() { erase_stars(); }
void turbo_define_star(int32_t n, int32_t x, int32_t y, int32_t dx, int32_t dy)
{
    if (x < 0 || y < 0 || n <= 0)
        fon_call();
    if (!stars.count)
        fail(9);
    if (n > int32_t(stars.count))
        fon_call();
    stars.star[n - 1] = {int16_t(x), int16_t(y), int16_t(dx), int16_t(dy)};
}
void turbo_stars_clip(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    const Screen *s = screen();
    int16_t width = int16_t(s->EcTLigne << 3), height = int16_t(s->EcTy);
    if (x1 < 0 || y1 < 0 || int16_t(x2) <= int16_t(x1) || int16_t(y2) <= int16_t(y1) || int16_t(x1) >= width ||
        int16_t(y1) >= height)
        fon_call();
    stars.x0 = int16_t(x1);
    stars.y0 = int16_t(y1);
    stars.x1 = int16_t(x2) < width ? int16_t(x2) : int16_t(width - 1);
    stars.y1 = int16_t(y2) < height ? int16_t(y2) : int16_t(height - 1);
}
void turbo_stars_speed(int32_t first, int32_t last, int32_t dx, int32_t dy)
{
    if (!first || int16_t(last) <= int16_t(first) || int16_t(first) < 1 || int16_t(last) > int16_t(stars.count))
        fon_call();
    for (int i = int16_t(first) - 1; i < int16_t(last); i++) {
        stars.star[i].dx = int16_t(dx);
        stars.star[i].dy = int16_t(dy);
    }
}

// DISPLAY STARS: drawn (colour 1, in the first bitplane), then moved; STARS DRAW and STARS COMPUTE first To last, each by itself
void turbo_display_stars()
{
    need_stars();
    const Screen *s = screen();
    Stars borders = stars;
    for (uint32_t i = 0; i < stars.count; i++) {
        Star was = stars.star[i];
        move_star(stars.star[i], borders, true);
        plot(s, was.x, was.y);
    }
}
void turbo_stars_draw()
{
    need_stars();
    for (uint32_t i = 0; i < stars.count; i++)
        plot(screen(), stars.star[i].x, stars.star[i].y);
}
void turbo_stars_compute(int32_t first, int32_t last)
{
    if (!last || !first || int16_t(last) > int16_t(stars.count) || int16_t(first) < 1)
        fon_call();
    Stars borders = stars;
    int i = int16_t(first) - 1;
    do
        move_star(stars.star[i], borders, true);
    while (++i < int16_t(last));
}

// STARS INT ON clear; STARS INT OFF
void turbo_stars_int_on(int32_t clear)
{
    if (!stars.count)
        fail(9);
    if (stars.interrupt)
        fail(10);
    stars.interrupt = true;
    stars.clears = clear != 0;
    ext3::vbl_add(stars_interrupt);
}
void turbo_stars_int_off()
{
    stars.interrupt = false;
    ext3::vbl_remove(stars_interrupt);
}

// F CIRCLE x,y,r,colour: an outline, eight points at once
void turbo_f_circle(int32_t x, int32_t y, int32_t r, int32_t colour)
{
    if (colour < 0 || r <= 0)
        fon_call();
    const Screen *s = screen();
    int planes = int16_t(s->EcNPlan);
    int32_t row = s->EcTLigne;
    auto dot = [&](int32_t px, int32_t py) {
        int16_t i = int16_t(px), j = int16_t(py);
        if (i < 0 || j < 0 || i >= int16_t(s->EcTx) || j >= int16_t(s->EcTy))
            return;
        uint8_t bit = uint8_t(0x80 >> (i & 7));
        for (int p = 0; p < planes && p < 6; p++) {
            uint8_t &b = ptr<uint8_t>(s->EcLogic[p])[j * row + (i >> 3)];
            b = uint8_t(colour >> p & 1 ? b | bit : b & ~bit);
        }
    };
    // (r / the square root of 2: the last of an eighth)
    uint32_t radius = uint16_t(r), eighth = (radius << 8) / 362;
    if (eighth)
        eighth++;
    for (int32_t a = int32_t(eighth); a >= 0; a--) {
        // the square root, a bit at a time, in words as the library has them, and rounded up
        int16_t left = int16_t(radius * radius - uint32_t(a) * uint32_t(a));
        uint16_t root = 0;
        for (uint16_t bit = 0x4000; bit; bit >>= 2) {
            uint16_t sum = uint16_t(root + bit);
            root >>= 1;
            if (left > int16_t(sum)) {
                left = int16_t(left - sum);
                root |= bit;
            }
        }
        if (left >= int16_t(root))
            root++;
        int32_t b = root;
        for (int sx = -1; sx <= 1; sx += 2)
            for (int sy = -1; sy <= 1; sy += 2) {
                dot(x + sx * a, y + sy * b);
                dot(x + sx * b, y + sy * a);
            }
    }
}

// F DRAW x1,y1 To x2,y2; F DRAW x,y (from the graphic cursor)
void turbo_f_draw_4(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    draw_line({int16_t(x1), int16_t(y1)}, {int16_t(x2), int16_t(y2)});
}
void turbo_f_draw_2(int32_t x, int32_t y)
{
    const RastPort *rp = rastport();
    draw_line({rp->cp_x, rp->cp_y}, {int16_t(x), int16_t(y)});
}
}

#if !defined(__mc68000__)
#include "runtime/bindings/ext_turbo_shapes.inc"
#endif
