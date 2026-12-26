// Turbo Plus: scenes, maps of icons in a bank (R061-R07c, R08b, R094, R097, R098, R09a-R0a1): a word of the width
// and one of the height, then a word for each place, the image's number in the Scene Icon Bank - 1.

#include "ext/turbo.h"
#include "hal/files.h"
#include "hal/gfx.h"
#include "hal/system.h"
#include "lib/banks.h"
#include "lib/dos.h"
#include "lib/strings.h"

using namespace amos;
using namespace amos::turbo;

namespace {

constexpr uint32_t ClearedPublic = 0x10001;
constexpr char SceneName[] = "Scenery ";

struct Map {
    be_u16 *cells;
    int32_t width, height;
};
Map map_of(int32_t bank)
{
    ContextCursor b = bank > 0 ? bank_find(uint32_t(bank)) : ContextCursor{};
    if (!b)
        error(36);
    be_u16 *words = reinterpret_cast<be_u16 *>(bank_host_view(b));
    Map m = {words + 2, words[0], words[1]};
    // (of a bank too small for its size, a file cut short, the lines that are there)
    int32_t there = bank_size(b) < 4 || !m.width ? 0 : int32_t((bank_size(b) - 4) / (uint32_t(m.width) * 2));
    if (m.height > there)
        m.height = there;
    return m;
}

int32_t scene_bank;                                 // SCENE BANK's, 0: none
Map scene()
{
    if (!scene_bank)
        fail(22);
    return map_of(scene_bank);
}

// The Scene Icon Bank, or another, if it is one of images
ContextCursor image_bank(int32_t number)
{
    ContextCursor bank = number > 0 ? bank_find(uint32_t(number)) : ContextCursor{};
    if (!bank)
        error(36);
    uint32_t name = peek_l(bank - 8);
    if (name != 0x49636F6E && name != 0x53707269)   // "Icon", "Spri"
        fail(26);
    return bank;
}

// The place x,y of the current scene, in units of so many pixels; nullptr just after its last column or line (where
// the original still reads, and writes)
be_u16 *cell(int32_t x, int32_t y, int32_t size)
{
    if (x < 0 || y < 0)
        fon_call();
    Map m = scene();
    x /= size;
    y /= size;
    if (x > m.width || y > m.height)
        fon_call();
    int32_t at = y * m.width + x;
    return at < m.width * m.height ? &m.cells[at] : nullptr;
}
int32_t check(int32_t x, int32_t y, int32_t size)
{
    const be_u16 *c = cell(x, y, size);
    return c ? *c : 0;
}
void change(int32_t x, int32_t y, int32_t to, int32_t size)
{
    if (be_u16 *c = cell(x, y, size))
        *c = uint16_t(to);
}

// A part of a scene on a screen: columns and rows of images of `size` pixels from x,y on
struct Part {
    int32_t size, columns, rows;
    int32_t map_x, map_y;
    int32_t x, y;
};

// The part drawn on the current screen, the map repeated at its borders
void draw(const Part &p)
{
    Map m = scene();
    if (!m.width || !m.height)
        return;
    ContextCursor bank = image_bank(peek_w(state_at(SceneIconBank)));
    int32_t images = peek_w(bank);
    const Screen *s = screen();
    hal::own_blitter();
    for (int32_t row = 0; row < p.rows; row++) {
        const be_u16 *line = m.cells + (p.map_y + row) % m.height * m.width;
        for (int32_t column = 0; column < p.columns; column++) {
            int32_t n = line[(p.map_x + column) % m.width];
            if (n >= images)
                continue;
            ContextCursor entry = bank + (2 + uint32_t(n) * 8);
            uint32_t image = peek_l(entry);
            if (!image)
                continue;
            Picture picture = turbo::picture(image, peek_l(entry + 4));
            picture.words = p.size / 16;
            picture.lines = p.size;
            draw_picture(s, picture, p.x + column * p.size, p.y + row * p.size);
        }
    }
    hal::wait_blit();
    hal::disown_blitter();
}

// SCENE 16 DRAW's, SCENE 16 DEF's part: what is in the screen and in the map of the one asked for
Part part(const Screen *s, int32_t map_x, int32_t map_y, int32_t columns, int32_t rows, int32_t x, int32_t y,
          int32_t size)
{
    if (x < 0 || y < 0 || columns <= 0 || rows <= 0 || map_x < 0 || map_y < 0)
        fon_call();
    x &= ~15;
    int32_t width = s->EcTLigne * 8;
    if (y >= s->EcTy || x >= width)
        fon_call();
    Map m = scene();
    auto least = [](int32_t &n, int32_t limit) {
        if (n > limit)
            n = limit;
        if (n <= 0)
            fon_call();
    };
    least(columns, (width - x) / size);
    least(rows, (s->EcTy - y) / size);
    least(columns, m.width - map_x);
    least(rows, m.height - map_y);
    return {size, columns, rows, map_x, map_y, x, y};
}

// SCENE 16 DEF
struct Definition {
    Part part;
    int32_t screen;
    bool set;
};
Definition *definitions;
int32_t definition_count;

void free_definitions()
{
    if (definitions)
        hal::release(definitions, uint32_t(definition_count) * sizeof(Definition));
    definitions = nullptr;
    definition_count = 0;
}
Definition &definition(int32_t n)
{
    if (n <= 0 || n > definition_count)
        fon_call();
    return definitions[n - 1];
}

// SCENE 16 VIEW, SCENE 32 VIEW: the window for Do, Top, Bottom, Left and Right; the screen's number for both
struct View {
    int32_t columns, rows;                          // (0: not defined)
    int32_t x, y, last_x, last_y;                   // of the first and of the last images
    int32_t screen;
} view16, view32;

void set_view(View &v, int32_t size, int32_t n, int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    const Screen *s = planes_of(n).screen;
    scene();
    if (x1 < 0 || y1 < 0 || x2 <= x1 || y2 <= y1 || x2 > s->EcTx || y2 > s->EcTy)
        fon_call();
    int32_t columns = (x2 - x1) / size, rows = (y2 - y1) / size;
    if (!columns || !rows)
        fon_call();
    v = {columns, rows, x1 & ~15, y1, (x2 - size) & ~15, y2 - size, n};
}

enum class Side { all, top, bottom, left, right };

void draw_view(const View &v, int32_t size, Side side, int32_t map_x, int32_t map_y)
{
    Map m = scene();
    const Screen *s = screen();
    if (!v.columns || v.screen != int32_t(s->EcNumber))
        fail(20);
    if (!m.width || !m.height)
        return;
    Part p = {size, v.columns, v.rows, map_x, map_y, v.x, v.y};
    if (side == Side::bottom) {
        p.map_y += v.rows - 1;
        p.y = v.last_y;
    }
    if (side == Side::right) {
        p.map_x += v.columns - 1;
        p.x = v.last_x;
    }
    if (side == Side::top || side == Side::bottom)
        p.rows = 1;
    if (side == Side::left || side == Side::right)
        p.columns = 1;
    auto wrapped = [](int32_t n, int32_t limit) { return n % limit < 0 ? n % limit + limit : n % limit; };
    p.map_x = wrapped(p.map_x, m.width);
    p.map_y = wrapped(p.map_y, m.height);
    draw(p);
}

// SCENE SCAN X, SCENE SCAN Y: the steps from x,y until the image n is there (below 0: until -n is not), -1: none
int32_t scan(int32_t x, int32_t y, int32_t step, int32_t n, bool down)
{
    if (!step || x < 0 || y < 0)
        fon_call();
    Map m = scene();
    if (x > m.width || y > m.height)
        fon_call();
    bool other = n < 0;
    uint16_t wanted = uint16_t(other ? -n : n);
    int32_t &along = down ? y : x;
    for (int32_t steps = 0;; steps++) {
        if (x < 0 || y < 0 || x >= m.width || y >= m.height)
            return -1;
        if ((m.cells[y * m.width + x] == wanted) != other)
            return steps;
        along += step;
    }
}

// A rectangle of a map from x,y on: its first place; the size cut to what there is
be_u16 *rectangle(const Map &m, int32_t x, int32_t y, int32_t &width, int32_t &height)
{
    if (x < 0 || y < 0 || width <= 0 || height <= 0 || x >= m.width || y >= m.height)
        fon_call();
    if (width > m.width - x)
        width = m.width - x;
    if (height > m.height - y)
        height = m.height - y;
    return m.cells + y * m.width + x;
}

ContextCursor reserve(int32_t bank, int32_t width, int32_t height)
{
    if (bank <= 0 || bank >= 65536 || width <= 0 || height <= 0 || width > 0xFFFF || height > 0xFFFF)
        fon_call();
    uint64_t size = uint64_t(uint32_t(width)) * uint32_t(height) * 2 + 4;
    if (size > 0x7FFFFFFF)
        error(24);
    ContextCursor b = bank_reserve(uint32_t(bank), BankData, uint32_t(size), SceneName);
    if (!b)
        error(24);
    poke_w(b, uint16_t(width));
    poke_w(b + 2, uint16_t(height));
    return b;
}

} // namespace

namespace amos::turbo {

void scenes_default()
{
    // (Scene Bank and the views stay, as with the library)
    free_definitions();
}

int32_t load_bank(GuestString name, int32_t bank, const char *bank_name)
{
    uint16_t length = str_len(name);
    if (length < 1 || length > 128)
        fon_call();
    char *path = ptr<char>(idata().Name1);
    name.copy_to(path, 0, length);
    path[length] = 0;
    path_it();
    hal::File file = hal::open(path, hal::ModeOldFile);
    if (!file)
        return 94;
    hal::seek(file, 0, hal::SeekEnd);
    int32_t size = hal::seek(file, 0, hal::SeekBeginning);
    ContextCursor b = bank_reserve(uint32_t(bank), BankData, uint32_t(size), bank_name);
    int32_t got = b ? hal::read(file, bank_host_view(b), size) : 0;
    hal::close(file);
    return !b ? 24 : got != size ? 23 : 0;
}

} // namespace amos::turbo

extern "C" {

// SCENE BANK n (R061); SCENE ICON BANK n (R094): where its images are (2 at the start)
void turbo_scene_bank(int32_t n)
{
    map_of(n);
    image_bank(peek_w(state_at(SceneIconBank)));
    scene_bank = n;
}
void turbo_scene_icon_bank(int32_t n)
{
    image_bank(n);
    poke_w(state_at(SceneIconBank), uint16_t(n));
}

// =SCENE X, =SCENE Y (R07b, R07c): the size
int32_t turbo_scene_x() { return scene().width; }
int32_t turbo_scene_y() { return scene().height; }

// =SCENE CHECK(x,y), =SCENE 16 CHECK(x,y), =SCENE 32 CHECK(x,y) (R062, R063, R06a): the number at a place, or at a pixel
// of the whole scene drawn; SCENE CHANGE x,y,n, SCENE 16 CHANGE, SCENE 32 CHANGE (R064, R065, R06b): another there
int32_t turbo_scene_check(int32_t x, int32_t y) { return check(x, y, 1); }
int32_t turbo_scene_16_check(int32_t x, int32_t y) { return check(x, y, 16); }
int32_t turbo_scene_32_check(int32_t x, int32_t y) { return check(x, y, 32); }
void turbo_scene_change(int32_t x, int32_t y, int32_t n) { change(x, y, n, 1); }
void turbo_scene_16_change(int32_t x, int32_t y, int32_t n) { change(x, y, n, 16); }
// (the original puts the number in the word's high byte, as in the older scenes of bytes)
void turbo_scene_32_change(int32_t x, int32_t y, int32_t n) { change(x, y, n, 32); }

// SCENE 16 DRAW, SCENE 32 DRAW map x,map y,columns,rows,x,y (R066, R06c)
void turbo_scene_16_draw(int32_t map_x, int32_t map_y, int32_t columns, int32_t rows, int32_t x, int32_t y)
{
    draw(part(screen(), map_x, map_y, columns, rows, x, y, 16));
}
void turbo_scene_32_draw(int32_t map_x, int32_t map_y, int32_t columns, int32_t rows, int32_t x, int32_t y)
{
    draw(part(screen(), map_x, map_y, columns, rows, x, y, 32));
}

// SCENE 16 LIMIT n (R069): room for definitions 1 to n, 0: none; SCENE 16 DEF screen,n,map x,map y,columns,rows,x,y (R067):
// a part kept for SCENE 16 RESTORE n (R068), which draws it
void turbo_scene_16_limit(int32_t n)
{
    if (n < 0)
        fon_call();
    if (n > 32000)
        fail(16);
    if (!n) {
        if (!definitions)
            fail(15);
        free_definitions();
        return;
    }
    if (definitions)
        fail(14);
    definitions = static_cast<Definition *>(hal::allocate(uint32_t(n) * sizeof(Definition), ClearedPublic));
    if (!definitions)
        error(24);
    definition_count = n;
}
void turbo_scene_16_def(int32_t screen, int32_t n, int32_t map_x, int32_t map_y, int32_t columns, int32_t rows,
                        int32_t x, int32_t y)
{
    Definition &d = definition(n);
    const Screen *s = planes_of(screen).screen;
    d.part = part(s, map_x, map_y, columns, rows, x, y, 16);
    d.screen = screen;
    d.set = true;
}
void turbo_scene_16_restore(int32_t n)
{
    const Definition &d = definition(n);
    if (!d.set)
        fail(19);
    if (d.screen != int32_t(screen()->EcNumber))
        fail(21);
    draw(d.part);
}

// SCENE 16 VIEW, SCENE 32 VIEW screen,x1,y1 To x2,y2 (R06d, R06e): the part of the screen the next ones fill with the
// scene from map x,map y on; the scene goes round: SCENE 16 DO, SCENE 16 TOP... and SCENE 32 DO... (R06f-R07a)
void turbo_scene_16_view(int32_t n, int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    set_view(view16, 16, n, x1, y1, x2, y2);
}
void turbo_scene_32_view(int32_t n, int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    set_view(view32, 32, n, x1, y1, x2, y2);
}
void turbo_scene_16_do(int32_t x, int32_t y) { draw_view(view16, 16, Side::all, x, y); }
void turbo_scene_32_do(int32_t x, int32_t y) { draw_view(view32, 32, Side::all, x, y); }
void turbo_scene_16_top(int32_t x, int32_t y) { draw_view(view16, 16, Side::top, x, y); }
void turbo_scene_32_top(int32_t x, int32_t y) { draw_view(view32, 32, Side::top, x, y); }
void turbo_scene_16_bottom(int32_t x, int32_t y) { draw_view(view16, 16, Side::bottom, x, y); }
void turbo_scene_32_bottom(int32_t x, int32_t y) { draw_view(view32, 32, Side::bottom, x, y); }
void turbo_scene_16_left(int32_t x, int32_t y) { draw_view(view16, 16, Side::left, x, y); }
void turbo_scene_32_left(int32_t x, int32_t y) { draw_view(view32, 32, Side::left, x, y); }
void turbo_scene_16_right(int32_t x, int32_t y) { draw_view(view16, 16, Side::right, x, y); }
void turbo_scene_32_right(int32_t x, int32_t y) { draw_view(view32, 32, Side::right, x, y); }

// SCENE PALETTE n (R097): the colours of a bank of images, those of SCENE MASK PALETTE (R098, a bit each)
void turbo_scene_palette(int32_t n)
{
    if (n <= 0)
        fon_call();
    ContextCursor bank = image_bank(n);
    ContextCursor palette = bank + (2 + peek_w(bank) * 8u);
    uint32_t mask = peek_l(state_at(ScenePalette));
    be_u16 *to = ptr<be_u16>(idata().Buffer);
    for (uint32_t i = 0; i < 32; i++)
        to[i] = mask >> i & 1 ? peek_w(palette + i * 2) : uint16_t(0xFFFF);
    Regs r = {};
    r.a[1] = address(to);
    ec_call(ec::SPal, r);
}
void turbo_scene_mask_palette(int32_t mask) { poke_l(state_at(ScenePalette), uint32_t(mask)); }

// =SCENE SCAN X(x,y,step,n), =SCENE SCAN Y (R09a, R09b)
int32_t turbo_scene_scan_x(int32_t x, int32_t y, int32_t step, int32_t n) { return scan(x, y, step, n, false); }
int32_t turbo_scene_scan_y(int32_t x, int32_t y, int32_t step, int32_t n) { return scan(x, y, step, n, true); }

// SCENE COPY bank,x,y,columns,rows To bank,x,y (R09c)
void turbo_scene_copy(int32_t from, int32_t x1, int32_t y1, int32_t columns, int32_t rows, int32_t to, int32_t x2,
                      int32_t y2)
{
    Map source = map_of(from), target = map_of(to);
    be_u16 *put = rectangle(target, x2, y2, columns, rows);
    const be_u16 *get = rectangle(source, x1, y1, columns, rows);
    for (int32_t y = 0; y < rows; y++, put += target.width, get += source.width)
        for (int32_t x = 0; x < columns; x++)
            put[x] = get[x];
}

// SCENE FILL bank,x,y,columns,rows,n (R09d); SCENE REPLACE bank,x,y,columns,rows,old,new (R0a1)
void turbo_scene_fill(int32_t bank, int32_t x, int32_t y, int32_t columns, int32_t rows, int32_t n)
{
    if (n < 0)
        fon_call();
    Map m = map_of(bank);
    be_u16 *put = rectangle(m, x, y, columns, rows);
    for (int32_t j = 0; j < rows; j++, put += m.width)
        for (int32_t i = 0; i < columns; i++)
            put[i] = uint16_t(n);
}
void turbo_scene_replace(int32_t bank, int32_t x, int32_t y, int32_t columns, int32_t rows, int32_t old, int32_t by)
{
    if (old < 0 || by < 0)
        fon_call();
    Map m = map_of(bank);
    be_u16 *put = rectangle(m, x, y, columns, rows);
    for (int32_t j = 0; j < rows; j++, put += m.width)
        for (int32_t i = 0; i < columns; i++)
            if (put[i] == uint16_t(old))
                put[i] = uint16_t(by);
}

// RESERVE SCENE bank,columns,rows (R09e)
void turbo_reserve_scene(int32_t bank, int32_t columns, int32_t rows) { reserve(bank, columns, rows); }

// SCENE CONVERT from To to (R0a0): an older scene, of a byte for each place, as one of words in another bank
void turbo_scene_convert(int32_t from, int32_t to)
{
    ContextCursor source = from > 0 ? bank_find(uint32_t(from)) : ContextCursor{};
    if (!source)
        error(36);
    if (from == to)                                 // (the original reads the bank it has just freed)
        fon_call();
    int32_t width = peek_w(source), height = peek_w(source + 2);
    uint32_t count = uint32_t(width) * uint32_t(height), there = bank_size(source) - 4;
    const uint8_t *get = bank_host_view(source) + 4;
    be_u16 *put = reinterpret_cast<be_u16 *>(bank_host_view(reserve(to, width, height) + 4));
    for (uint32_t i = 0; i < count; i++)
        put[i] = i < there ? get[i] : 0;
}

// SCENE LOAD name$,bank (R13a): the bytes of a file in a bank called "Scenery "
void turbo_scene_load(GuestString name, int32_t bank)
{
    if (bank >= 65536 || bank <= 0)
        fon_call();
    if (int32_t failed = load_bank(name, bank, SceneName))
        error(failed);
}
}

#if !defined(__mc68000__)
#include "runtime/bindings/ext_turbo_scenes.inc"
#endif
