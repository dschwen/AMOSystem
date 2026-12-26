// AMCAF: Td Stars (R130-R13f, R183/R184), Splinters (R120-R12f, R181/R182), the coordinates they come from
// (R05d-R05f) and Count Pixels (R05c). The stars and the splinters are records in a bank, moved in 64ths and
// 16ths of a pixel; their pixels go into the bitplanes of the current screen's logic. Their chances come from
// the beam's position, as in the library.

#include "ext/amcaf.h"
#include "ext/amcaf_pixels.h"
#include "ext/third_party.h"
#include "hal/chips.h"
#include "lib/banks.h"

using namespace amos;
using namespace amos::amcaf;

namespace {

int16_t get(const uint8_t *p, uint32_t at) { return int16_t(peek_w(p + at)); }
void put(uint8_t *p, uint32_t at, int32_t v) { poke_w(p + at, uint16_t(v)); }

// The beam added up: the library's chance
struct Chance {
    uint16_t sum;
    Chance() : sum(beam()) {}
    static uint16_t beam() { return hal::custom().vhposr; }
    uint16_t next() { return sum = uint16_t(sum + beam()); }
};

// A bank of records of so many bytes: its address into the state, their number - 1
void reserve(int32_t bank, int32_t count, uint32_t size, const char *name, uint32_t where, uint32_t last)
{
    if (!count)
        fon_call();
    s16(last, count - 1);
    ContextCursor b = bank_reserve(uint32_t(bank), 0, uint32_t(uint16_t(count)) * size, name);
    if (!b)
        error(24);
    s32(where, encode_context_cursor(b));
}

// ---- Td Stars ------------------------------------------------------------------------

// A star: x, y, where it was, its speed
constexpr uint32_t StarSize = 12;
enum : uint32_t { SX = 0, SY = 2, SWas = 4, SDx = 8, SDy = 10 };

template <typename F> void each_star(F f)
{
    if (!s32(Stars))
        fon_call();
    uint8_t *star = ptr<uint8_t>(s32(Stars));
    for (int n = uint16_t(s16(StarsLast)); n >= 0; n--, star += StarSize)
        f(star);
}

// R183: a star back to where they come from, with a speed that is not too small
void start_star(uint8_t *star, Chance &chance)
{
    put(star, SX, s16(StarsX));
    put(star, SY, s16(StarsY));
    int16_t dx, dy;
    auto size = [](int16_t v) { return v < 0 ? ~v : v; };
    do {
        dx = int16_t((chance.next() & 127) - 63);
        dy = int16_t((chance.next() & 127) - 63);
    } while (size(dx) + size(dy) < 16);
    put(star, SDx, dx);
    put(star, SDy, dy);
}

// R184: a star moved
void move_star(uint8_t *star, Chance &chance)
{
    poke_l(star + SWas, peek_l(star));
    uint16_t x = uint16_t(get(star, SX) + get(star, SDx)), y = uint16_t(get(star, SY) + get(star, SDy));
    if (x < uint16_t(s16(StarsMinX)) || y < uint16_t(s16(StarsMinY)) || x >= uint16_t(s16(StarsMaxX)) ||
        y >= uint16_t(s16(StarsMaxY))) {
        start_star(star, chance);
        return;
    }
    put(star, SX, x);
    put(star, SY, y);
    put(star, SDx, get(star, SDx) + s16(StarsGravityX));
    put(star, SDy, get(star, SDy) + s16(StarsGravityY));
    if (!s16(StarsAccelerate))
        return;
    // (a sixteenth faster)
    for (uint32_t at = SDx; at <= SDy; at += 2) {
        int16_t v = get(star, at);
        put(star, at, v < 0 ? v - (int16_t(~v) >> 4) : v + (v >> 4));
    }
}

struct StarScreen {
    Pixels pixels;
    int plane1, plane2;
    StarScreen() : pixels(current_screen()), plane1(s16(StarsPlane1) / 4), plane2(s16(StarsPlane2) / 4)
    {
        if (int16_t(pixels.screen->EcNPlan) < 2)
            ext3::error(ext3::Id::amcaf, 15);
    }
    uint32_t at(uint16_t x, uint16_t y) const { return pixels.at(x >> 6, y >> 6); }
    void put(uint32_t at, bool first, bool second) const
    {
        pixels.set(plane1, at, first);
        pixels.set(plane2, at, second);
    }
};

void delete_stars(uint32_t place)
{
    if (!s32(Stars))
        fon_call();
    StarScreen to;
    each_star([&](uint8_t *star) {
        to.put(to.at(uint16_t(get(star, place)), uint16_t(get(star, place + 2))), false, false);
    });
}

void sort2(int32_t &low, int32_t &high)
{
    if (uint16_t(high) <= uint16_t(low)) {
        int32_t t = low;
        low = high;
        high = t;
    }
}

// ---- Splinters -------------------------------------------------------------------------

// A splinter: x, y, its pixel and the one before, its speed; its colour (-1: it is not there), what is under
// it now and what was before, whether it is new (-1, then 1 with double buffering), the moves it has left
constexpr uint32_t SplinterSize = 22;
enum : uint32_t { PX = 0, PY = 2, PAt = 4, PWas = 8, PDx = 12, PDy = 14, PColour = 16, PUnder = 17, PUnderWas = 18,
                  PNew = 19, PFuel = 20 };

template <typename F> void each_splinter(F f)
{
    if (!s32(Splinters))
        fon_call();
    uint8_t *p = ptr<uint8_t>(s32(Splinters));
    for (int n = uint16_t(s16(SplintersLast)); n >= 0; n--, p += SplinterSize)
        f(p);
}

// R181: a splinter from the next coordinate of the bank, if there is one and new ones are left in this move
void start_splinter(uint8_t *p, uint8_t *coords, const Screen *s, int16_t &left, Chance &chance)
{
    if (!left || peek_w(coords) == peek_w(coords + 2)) {
        p[PColour] = 0xFF;
        p[PUnder] = 0xFF;
        return;
    }
    left--;
    put(coords, 2, get(coords, 2) + 1);
    uint32_t next = peek_l(coords + 4);
    poke_l(p, peek_l(coords + next));
    poke_l(p + PAt, uint32_t(uint16_t(get(p, PY)) >> 4) * s->EcTx + (uint16_t(get(p, PX)) >> 4));
    poke_l(coords + 4, next + 4);
    p[PColour] = 0;
    p[PNew] = 0xFF;
    p[PUnder] = 0xFF;
    put(p, PFuel, s16(SplintersFuel));
    for (uint32_t at = PDx; at <= PDy; at += 2) {
        uint16_t v;
        while (!(v = chance.next() & 63))
            ;
        put(p, at, v - 31);
    }
}

// R182: a splinter moved; one that is used up, or leaves the limits, starts again
void move_splinter(uint8_t *p, uint8_t *coords, const Screen *s, int16_t &left, Chance &chance)
{
    poke_l(p + PWas, peek_l(p + PAt));
    p[PUnderWas] = p[PUnder];
    if (p[PColour] != 0xFF) {
        if (p[PNew])
            return;
        if (get(p, PFuel)) {
            put(p, PFuel, get(p, PFuel) - 1);
            int16_t x = int16_t(get(p, PX) + get(p, PDx)), y = int16_t(get(p, PY) + get(p, PDy));
            auto below = [](int16_t a, int16_t b) { return int16_t(a - b) < 0; };
            if (!below(x, s16(SplintersMinX)) && !below(y, s16(SplintersMinY)) && below(x, s16(SplintersMaxX)) &&
                below(y, s16(SplintersMaxY))) {
                put(p, PX, x);
                put(p, PY, y);
                poke_l(p + PAt, uint32_t(uint16_t(y) >> 4) * s->EcTx + (uint16_t(x) >> 4));
                put(p, PDx, get(p, PDx) + s16(SplintersGravityX));
                put(p, PDy, get(p, PDy) + s16(SplintersGravityY));
                return;
            }
        }
    }
    start_splinter(p, coords, s, left, chance);
}

int splinter_planes() { return s16(SplintersPlanes) + 1; }

} // namespace

namespace amos::amcaf {

void particles_default()
{
    s32(Stars, 0);
    s16(StarsGravityX, 0);
    s16(StarsGravityY, 0);
    s16(StarsAccelerate, 0xFF00);
    s16(StarsPlane1, 0);
    s16(StarsPlane2, 4);
    s32(Coords, 0);
    s32(Splinters, 0);
    s16(SplintersColour, 0);
    s16(SplintersFuel, -1);
    s16(SplintersGravityX, 0);
    s16(SplintersGravityY, 3);
    s16(SplintersMax, 2);
    s16(ShadeMask, 0);
    s16(ShadePlanes, 6);
}

} // namespace amos::amcaf

extern "C" {

// TD STARS BANK bank,stars
void amcaf_td_stars_bank(int32_t bank, int32_t stars) { reserve(bank, stars, StarSize, "Stars   ", Stars, StarsLast); }

// TD STARS LIMIT [x1,y1 To x2,y2]: where they may be (all of the screen), their origin the middle of it
void amcaf_td_stars_limit_0()
{
    const Screen *s = current_screen();
    uint16_t width = uint16_t(s->EcTx << 6), height = uint16_t(s->EcTy << 6);
    s16(StarsMinX, 0);
    s16(StarsMinY, 0);
    s16(StarsMaxX, width - 1);
    s16(StarsMaxY, height - 1);
    s16(StarsX, width >> 1);
    s16(StarsY, height >> 1);
}
void amcaf_td_stars_limit_4(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    x1 = uint16_t(x1 << 6);
    y1 = uint16_t(y1 << 6);
    x2 = uint16_t((x2 << 6) - 1);
    y2 = uint16_t((y2 << 6) - 1);
    sort2(x1, x2);
    sort2(y1, y2);
    s16(StarsMinX, x1);
    s16(StarsMinY, y1);
    s16(StarsMaxX, x2);
    s16(StarsMaxY, y2);
    // (the library's middle: of x1 and y1, and of x2 and y2)
    s16(StarsX, uint16_t(x1 + y1) >> 1);
    s16(StarsY, uint16_t(x2 + y2) >> 1);
}

// TD STARS ORIGIN x,y; TD STARS GRAVITY x,y; TD STARS ACCELERATE ON / OFF
void amcaf_td_stars_origin(int32_t x, int32_t y)
{
    s16(StarsX, x << 6);
    s16(StarsY, y << 6);
}
void amcaf_td_stars_gravity(int32_t x, int32_t y)
{
    s16(StarsGravityX, x);
    s16(StarsGravityY, y);
}
void amcaf_td_stars_accelerate_on() { s16(StarsAccelerate, s16(StarsAccelerate) | 0xFF00); }
void amcaf_td_stars_accelerate_off() { s16(StarsAccelerate, 0); }

// TD STARS PLANES first,second
void amcaf_td_stars_planes(int32_t first, int32_t second)
{
    int16_t planes = int16_t(current_screen()->EcNPlan);
    if (planes < 2)
        ext3::error(ext3::Id::amcaf, 15);
    // (a negative one passed in the library, and wrote anywhere)
    if (int16_t(first) >= planes || int16_t(second) >= planes || int16_t(first) < 0 || int16_t(second) < 0)
        fon_call();
    s16(StarsPlane1, first * 4);
    s16(StarsPlane2, second * 4);
}

// TD STARS INIT: each at its origin, already up to 31 moves away
void amcaf_td_stars_init()
{
    Chance chance;
    uint16_t moves = 0;
    each_star([&](uint8_t *star) {
        start_star(star, chance);
        poke_l(star + SWas, 0);
        moves = (moves + Chance::beam()) & 31;
        for (; ; moves--) {
            move_star(star, chance);
            if (!moves)
                break;
        }
        moves = 0xFFFF;             // (as the library's counter is left)
    });
}

// TD STARS MOVE [star]
void amcaf_td_stars_move_0()
{
    Chance chance;
    each_star([&](uint8_t *star) { move_star(star, chance); });
}
void amcaf_td_stars_move_1(int32_t n)
{
    // (16 bytes a star in the library, whose stars have 12: the star at 16 * n, if there is one)
    uint32_t at = uint32_t(uint16_t(n)) << 4;
    if (!s32(Stars) || int16_t(n) > s16(StarsLast) || at + StarSize > (uint16_t(s16(StarsLast)) + 1u) * StarSize)
        fon_call();
    Chance chance;
    move_star(ptr<uint8_t>(s32(Stars)) + at, chance);
}

// TD STARS SINGLE DEL, TD STARS DOUBLE DEL: the stars' pixels cleared, those of the last move with double
// buffering
void amcaf_td_stars_single_del() { delete_stars(SX); }
void amcaf_td_stars_double_del() { delete_stars(SWas); }

// TD STARS DRAW: colour 1, 2 or 3 of the two planes by the speed
void amcaf_td_stars_draw()
{
    if (!s32(Stars))
        fon_call();
    StarScreen to;
    each_star([&](uint8_t *star) {
        int16_t dx = get(star, SDx), dy = get(star, SDy);
        int16_t sum = int16_t((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy));
        int16_t speed = int16_t(uint16_t(sum) >> 6);
        to.put(to.at(uint16_t(get(star, SX)), uint16_t(get(star, SY))), speed < 2 || speed >= 3, speed >= 2);
    });
}

// TD STARS SINGLE DO, TD STARS DOUBLE DO
void amcaf_td_stars_single_do()
{
    amcaf_td_stars_single_del();
    amcaf_td_stars_move_0();
    amcaf_td_stars_draw();
}
void amcaf_td_stars_double_do()
{
    amcaf_td_stars_double_del();
    amcaf_td_stars_move_0();
    amcaf_td_stars_draw();
}

// SPLINTERS BANK bank,splinters; SPLINTERS MAX new; SPLINTERS FUEL moves; SPLINTERS GRAVITY x,y
void amcaf_splinters_bank(int32_t bank, int32_t count)
{
    reserve(bank, count, SplinterSize, "Splinter", Splinters, SplintersLast);
}
void amcaf_splinters_max(int32_t n) { s16(SplintersMax, n); }
void amcaf_splinters_fuel(int32_t n) { s16(SplintersFuel, n); }
void amcaf_splinters_gravity(int32_t x, int32_t y)
{
    s16(SplintersGravityX, x);
    s16(SplintersGravityY, y);
}

// SPLINTERS LIMIT [x1,y1 To x2,y2]
void amcaf_splinters_limit_0()
{
    const Screen *s = current_screen();
    s16(SplintersMinX, 0);
    s16(SplintersMinY, 0);
    s16(SplintersMaxX, (s->EcTx << 4) - 1);
    s16(SplintersMaxY, (s->EcTy << 4) - 1);
}
void amcaf_splinters_limit_4(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    x1 = uint16_t(x1 << 4);
    y1 = uint16_t(y1 << 4);
    x2 = uint16_t((x2 << 4) - 1);
    y2 = uint16_t((y2 << 4) - 1);
    sort2(x1, x2);
    sort2(y1, y2);
    s16(SplintersMinX, x1);
    s16(SplintersMinY, y1);
    s16(SplintersMaxX, x2);
    s16(SplintersMaxY, y2);
}

// SPLINTERS COLOUR background,planes
void amcaf_splinters_colour(int32_t colour, int32_t planes)
{
    int16_t last = int16_t(planes - 1);
    if (int16_t(current_screen()->EcNPlan) <= last || last < 0)
        fon_call();
    s16(SplintersPlanes, last);
    s16(SplintersColour, colour);
}

// SPLINTERS INIT: none there
void amcaf_splinters_init()
{
    each_splinter([](uint8_t *p) { poke_l(p + PColour, 0xFFFFFFFF); });
}

// SPLINTERS SINGLE DEL, SPLINTERS DOUBLE DEL: what was under them put back; the background where new ones
// were taken from
void amcaf_splinters_single_del()
{
    if (!s32(Splinters))
        fon_call();
    Pixels to(current_screen());
    int planes = splinter_planes();
    each_splinter([&](uint8_t *p) {
        if (p[PUnder] != 0xFF && !p[PNew])
            to.colour(planes, peek_l(p + PAt), p[PUnder]);
    });
    each_splinter([&](uint8_t *p) {
        if (!p[PNew] || p[PUnder] == 0xFF)
            return;
        p[PNew] = 0;
        to.colour(planes, peek_l(p + PAt), uint8_t(s16(SplintersColour)));
    });
}
void amcaf_splinters_double_del()
{
    if (!s32(Splinters))
        fon_call();
    Pixels to(current_screen());
    int planes = splinter_planes();
    each_splinter([&](uint8_t *p) {
        if (p[PUnderWas] != 0xFF)
            to.colour(planes, peek_l(p + PWas), p[PUnderWas]);
    });
    each_splinter([&](uint8_t *p) {
        if (p[PUnder] == 0xFF || !p[PNew])
            return;
        p[PNew] = p[PNew] == 0xFF ? 1 : 0;
        to.colour(planes, peek_l(p + PAt), uint8_t(s16(SplintersColour)));
    });
}

// SPLINTERS MOVE
void amcaf_splinters_move()
{
    if (!s32(Splinters) || !s32(Coords))
        fon_call();
    uint8_t *coords = ptr<uint8_t>(s32(Coords));
    const Screen *s = current_screen();
    int16_t left = s16(SplintersMax);
    Chance chance;
    each_splinter([&](uint8_t *p) { move_splinter(p, coords, s, left, chance); });
}

// SPLINTERS BACK: what is under them kept (a new one has the colour that was there)
void amcaf_splinters_back()
{
    if (!s32(Splinters))
        fon_call();
    Pixels from(current_screen());
    int planes = splinter_planes();
    each_splinter([&](uint8_t *p) {
        if (p[PColour] == 0xFF)
            return;
        p[PUnder] = from.colour(planes, peek_l(p + PAt));
        if (p[PNew] == 0xFF)
            p[PColour] = p[PUnder];
    });
}

// SPLINTERS DRAW
void amcaf_splinters_draw()
{
    if (!s32(Splinters))
        fon_call();
    Pixels to(current_screen());
    int planes = splinter_planes();
    each_splinter([&](uint8_t *p) {
        if (p[PColour] != 0xFF)
            to.colour(planes, peek_l(p + PAt), p[PColour]);
    });
}

// SPLINTERS SINGLE DO, SPLINTERS DOUBLE DO
void amcaf_splinters_single_do()
{
    amcaf_splinters_single_del();
    amcaf_splinters_move();
    amcaf_splinters_back();
    amcaf_splinters_draw();
}
void amcaf_splinters_double_do()
{
    amcaf_splinters_double_del();
    amcaf_splinters_move();
    amcaf_splinters_back();
    amcaf_splinters_draw();
}

// =SPLINTERS ACTIVE: those there, or still to be deleted
int32_t amcaf_splinters_active()
{
    int32_t n = 0;
    each_splinter([&](uint8_t *p) { n += peek_w(p + PColour) != 0xFFFF || p[PUnderWas] != 0xFF; });
    return n;
}

// COORDS BANK bank[,coordinates]: the number there is room for, the next one, its place, then x and y in 16ths
void amcaf_coords_bank_1(int32_t bank) { s32(Coords, bank_or_address(bank)); }
void amcaf_coords_bank_2(int32_t bank, int32_t count)
{
    if (!count)
        fon_call();
    ContextCursor b = bank_reserve(uint32_t(bank), 0, uint32_t(uint16_t(count)) * 4 + 8, "Coords  ");
    if (!b)
        error(24);
    s32(Coords, encode_context_cursor(b));
    poke_w(b, uint16_t(count));
    poke_w(b + 2, 0);
    poke_l(b + 4, 8);
}

// COORDS READ screen,colour,x1,y1 To x2,y2,bank,mode: the pixels of other colours; mode 1: shuffled
void amcaf_coords_read(int32_t screen, int32_t colour, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t bank,
                       int32_t mode)
{
    uint8_t *to = ptr<uint8_t>(bank_or_address(bank));
    Area area(screen, x1, y1, x2, y2);
    uint32_t count = 0;
    area.others(uint8_t(colour), [&](int32_t x, int32_t y) {
        if (peek_w(to) == uint16_t(count))
            return false;
        put(to, 8 + 4 * count, x << 4);
        put(to, 10 + 4 * count, y << 4);
        count++;
        return true;
    });
    put(to, 0, int32_t(count));
    if (!int16_t(mode))
        return;
    Chance chance;
    chance.sum = 0;
    for (uint32_t i = 0; i < count; i++) {
        uint8_t *other = to + 8 + 4 * (uint32_t(chance.next()) * uint16_t(count) >> 16), *here = to + 8 + 4 * i;
        uint32_t t = peek_l(other);
        poke_l(other, peek_l(here));
        poke_l(here, t);
    }
}

// =COUNT PIXELS(screen,colour,x1,y1 To x2,y2): those of other colours
int32_t amcaf_count_pixels(int32_t screen, int32_t colour, int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    int32_t n = 0;
    Area(screen, x1, y1, x2, y2).others(uint8_t(colour), [&](int32_t, int32_t) {
        n++;
        return true;
    });
    return n;
}
}

#if !defined(__mc68000__)
#include "runtime/bindings/ext_amcaf_particles.inc"
#endif
