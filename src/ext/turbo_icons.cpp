// Turbo Plus: icons, blocks and static blocks drawn straight into the logic screen by the blitter (R052-R060, R093).

#include "ext/turbo.h"
#include "hal/chips.h"
#include "hal/gfx.h"
#include "hal/system.h"
#include "lib/banks.h"

using namespace amos;
using namespace amos::turbo;

namespace {

constexpr uint32_t ClearedPublic = 0x10001;

// STATIC BLOCK: the image and the mask of block 1, 2...
struct StaticBlock {
    be_u32 image, mask;
};
StaticBlock *static_blocks;
int32_t static_count;

void free_static_blocks()
{
    if (static_blocks)
        hal::release(static_blocks, uint32_t(static_count) * sizeof(StaticBlock));
    static_blocks = nullptr;
    static_count = 0;
}

// AMOS's list of blocks (Get Block), as in w/bobs.cpp
struct Block {
    be_u32 previous, next;
    be_u16 number, x, y, mask, con, planes;
    be_u32 image, image_mask;
};
static_assert(sizeof(Block) == 28);

// Image n of bank 2, the icons
Picture icon(int32_t n)
{
    if (n <= 0)
        fon_call();
    ContextCursor bank = bank_icons();
    if (!bank)
        error(36);
    if (n > peek_w(bank))
        error(74);
    ContextCursor entry = bank + (2 + uint32_t(n - 1) * 8);
    uint32_t image = peek_l(entry);
    if (!image)
        error(74);
    return picture(image, peek_l(entry + 4));
}

void draw(const Picture &p, int32_t x, int32_t y, uint32_t planes = 0xFFFFFFFFu)
{
    hal::own_blitter();
    draw_picture(screen(), p, x, y, planes);
    hal::wait_blit();
    hal::disown_blitter();
}

// F PASTE ICON, F PUT BLOCK: at a multiple of 16; nothing with a place left of or above the screen
void paste(const Picture &p, int32_t x, int32_t y)
{
    if (x >= 0 && y >= 0)
        draw(p, x & ~15, y);
}

// F 16PROC ICON, F 32PROC ICON: a square image without its mask, by the processor, at multiples of 16
void by_processor(Picture p, int32_t x, int32_t y, int32_t size)
{
    x &= ~15;
    y &= ~15;
    if (x < 0 || y < 0)
        return;
    const Screen *s = screen();
    if (x >= s->EcTx || y >= s->EcTy)
        return;
    int32_t row = s->EcTLigne, bytes = size / 8;
    // (at the right border the original goes on in the next line)
    int32_t shown = row - x / 8 < bytes ? row - x / 8 : bytes;
    for (int i = 0; i < p.planes && i < s->EcNPlan && i < 6; i++) {
        uint8_t *to = ptr<uint8_t>(s->EcLogic[i]) + y * row + x / 8;
        const uint8_t *from = p.data + i * size * bytes;
        for (int32_t line = 0; line < size && y + line < s->EcTy; line++, to += row, from += bytes)
            for (int32_t b = 0; b < shown; b++)
                to[b] = from[b];
    }
}

} // namespace

namespace amos::turbo {

Picture picture(uint32_t image, uint32_t mask)
{
    const be_u16 *header = ptr<be_u16>(image);
    const uint8_t *data = reinterpret_cast<const uint8_t *>(header) + 10;
    return {data, int32_t(mask) > 0 ? ptr<uint8_t>(mask) + 4 : nullptr, header[0], header[1], header[2]};
}

void draw_picture(const Screen *s, const Picture &p, int32_t x, int32_t y, uint32_t planes)
{
    int32_t top = y < 0 ? -y : 0;
    int32_t bottom = y + p.lines > s->EcTy ? s->EcTy - y : p.lines;
    if (bottom <= top)
        return;
    int32_t row = s->EcTLigne / 2;                  // all in words from here on
    int32_t column = x >> 4, shift = x & 15;
    // the words of the image that are fetched, first up to end; a shifted image is in a word more on the screen
    int32_t first = column < 0 ? -column : 0;
    int32_t end = p.words + (shift ? 1 : 0);
    if (column + end > row)
        end = row - column;
    if (end <= first)
        return;
    uint16_t first_mask = 0xFFFF, last_mask = 0xFFFF;
    if (shift) {
        if (first) {                                // the bits that go on from the word left of the screen
            first--;
            first_mask = uint16_t((1 << shift) - 1);
        }
        // (what the last word shifts out would go into the next line's first)
        last_mask = end > p.words ? 0 : uint16_t(0xFFFF << shift);
    }
    int32_t width = end - first;
    uint16_t image_modulo = uint16_t((p.words - width) * 2), screen_modulo = uint16_t((row - width) * 2);
    uint32_t skipped = uint32_t(top * p.words + first) * 2;
    int32_t place = ((y + top) * row + column + first) * 2;
    uint32_t plane_size = uint32_t(p.words * p.lines) * 2;
    bool copied = !shift && !p.mask;

    volatile struct Custom &c = hal::custom();
    const uint8_t *image = p.data + skipped;
    for (int i = 0; i < p.planes && i < s->EcNPlan && i < 6; i++) {
        if (!(planes >> i & 1))
            continue;
        uint8_t *to = ptr<uint8_t>(s->EcLogic[i]) + place;
        hal::wait_blit();
        c.bltafwm = first_mask;
        c.bltalwm = last_mask;
        c.bltdmod = screen_modulo;
        if (copied) {
            c.bltcon0 = 0x09F0;
            c.bltcon1 = 0;
            c.bltamod = image_modulo;
            c.bltapt = const_cast<uint8_t *>(image);
        } else {                                    // through the mask, or a rectangle
            c.bltcon0 = uint16_t(shift << 12 | (p.mask ? 0x0FCA : 0x07CA));
            c.bltcon1 = uint16_t(shift << 12);
            c.bltbmod = image_modulo;
            c.bltcmod = screen_modulo;
            if (p.mask) {
                c.bltamod = image_modulo;
                c.bltapt = const_cast<uint8_t *>(p.mask + skipped);
            } else {
                c.bltadat = 0xFFFF;
            }
            c.bltbpt = const_cast<uint8_t *>(image);
            c.bltcpt = to;
        }
        c.bltdpt = to;
        hal::blit(uint16_t((bottom - top) << 6 | width));
        image += plane_size;
    }
}

void icons_default() { free_static_blocks(); }

} // namespace amos::turbo

extern "C" {

// F PASTE ICON x,y,n (R052)
void turbo_f_paste_icon(int32_t x, int32_t y, int32_t n) { paste(icon(n), x, y); }

// F 32 ICON, F 16 ICON x,y,n (R053, R054): an icon 32 or 16 pixels wide anywhere, clipped at each side; the
// 16 wide ones only in the bitplanes of Set Planes
void turbo_f_32_icon(int32_t x, int32_t y, int32_t n)
{
    Picture p = icon(n);
    p.words = 2;
    draw(p, x, y);
}
void turbo_f_16_icon(int32_t x, int32_t y, int32_t n)
{
    Picture p = icon(n);
    p.words = 1;
    draw(p, x, y, peek_w(state_at(PlaneMask)));
}
void turbo_f_16proc_icon(int32_t x, int32_t y, int32_t n) { by_processor(icon(n), x, y, 16); }
void turbo_f_32proc_icon(int32_t x, int32_t y, int32_t n) { by_processor(icon(n), x, y, 32); }

// =X ICON(n), =Y ICON(n), =PLANES ICON(n) (R057-R059): the words, lines and bitplanes of an icon
int32_t turbo_x_icon(int32_t n) { return icon(n).words; }
int32_t turbo_y_icon(int32_t n) { return icon(n).lines; }
int32_t turbo_planes_icon(int32_t n) { return icon(n).planes; }

// =ICON CHECK(n) (R093): image n of the Scene Icon Bank: 0 there is none, 1 it has a mask, -1 it has not
int32_t turbo_icon_check(int32_t n)
{
    ContextCursor bank = bank_find(peek_w(state_at(SceneIconBank)));
    if (n <= 0)
        fon_call();
    if (!bank)
        error(36);
    if (n > int16_t(peek_w(bank)))
        return 0;
    ContextCursor entry = bank + (2 + uint32_t(n - 1) * 8);
    if (!peek_l(entry))
        return 0;
    return int32_t(peek_l(entry + 4)) > 0 ? 1 : -1;
}

// F PUT BLOCK n,x,y (R05c): a block of AMOS's Get Block
void turbo_f_put_block(int32_t n, int32_t x, int32_t y)
{
    if (x < 0 || y < 0)
        return;
    if (n <= 0)
        fon_call();
    for (Block *b = ptr<Block>(wdata().AdBlocs); b; b = ptr<Block>(b->next))
        if (b->number == uint16_t(n)) {
            paste(picture(b->image, b->image_mask), x, y);
            return;
        }
    error(36);
}

// RESERVE STATIC BLOCK n (R05d): a table for blocks 1 to n; BUILD STATIC BLOCK (R05f): AMOS's blocks put in it;
// F PUT STATIC BLOCK n,x,y (R060): drawn without a search for it; STATIC BLOCK ERASE (R05e)
void turbo_reserve_static_block(int32_t n)
{
    if (static_blocks || n <= 0 || n > 32000)
        fon_call();
    static_blocks = static_cast<StaticBlock *>(hal::allocate(uint32_t(n) * sizeof(StaticBlock), ClearedPublic));
    if (!static_blocks)
        error(24);
    static_count = n;
}
void turbo_static_block_erase()
{
    if (!static_blocks)
        fon_call();
    free_static_blocks();
}
void turbo_build_static_block()
{
    for (Block *b = ptr<Block>(wdata().AdBlocs); b; b = ptr<Block>(b->next)) {
        // (the original writes over other memory with no table, or a block's number after its end)
        if (!b->number || b->number > static_count)
            fon_call();
        static_blocks[b->number - 1] = {b->image, b->image_mask};
    }
}
void turbo_f_put_static_block(int32_t n, int32_t x, int32_t y)
{
    if (x < 0 || y < 0)
        return;
    if (n <= 0 || n > static_count || !static_blocks[n - 1].image)
        fon_call();
    paste(picture(static_blocks[n - 1].image, static_blocks[n - 1].mask), x, y);
}
}

#if !defined(__mc68000__)
#include "runtime/bindings/ext_turbo_icons.inc"
#endif
