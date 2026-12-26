// The display on another host: a frame composed as the custom chips do,
// from what AMOS leaves in their registers (host/hal_chips.cpp) and in its
// memory. The copper runs its list (COP1LC) over the frame, with the beam:
// its moves, waits (8 bits of the line compared: the $FFDF wait of the
// lines after 255) and skips; a move takes effect on its line if it comes
// before the bitplanes start, else on the next one. Then each line: the
// display window (DIWSTRT/DIWSTOP), the fetch (DDFSTRT/DDFSTOP, the
// modulos), the delays of BPLCON1, lowres or hires, dual playfield, extra
// half-brite and HAM, the 8 sprites with their DMA (attached ones too) and
// their priority (BPLCON2), the 32 colours. The frame is the PAL display
// in hires pixels: 768 by 288 lines (the lines of the beam 26 to 313).

#include "hal/chips.h"
#include "runtime/runtime.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host/frame.h"
#include "host/windows_crt.h"

using namespace amos;

namespace amos::host {

constexpr int FirstLine = 26;                   // the beam's line of the frame's first
constexpr int FirstX = 0x5C;                    // the lores position of its left edge

namespace {

constexpr int Lines = 312, LineCC = 227;

uint16_t chip_w(uint32_t at) { return peek_w(ptr<void>(at & ~1u)); }

// The registers as the frame goes: the copper's writes, line by line
struct State {
    uint16_t reg[256];          // by offset / 2
    uint16_t &operator[](uint32_t offset) { return reg[offset >> 1]; }
};

struct Write {
    int line;                   // the line it takes effect on
    int at;                     // a colour's: the lores position it shows from (0: the line's start)
    uint16_t offset, value;
};
Write writes[8192];
int write_count;

void copper(State &start)
{
    write_count = 0;
    uint32_t pc = host_chip_read(0x80) << 16 | host_chip_read(0x82);
    int line = 0, cc = 0;
    auto advance = [&](int n) {
        cc += n;
        while (cc >= LineCC) {
            cc -= LineCC;
            line++;
        }
    };
    static bool dump = getenv("AMOS_COPPER");
    for (int count = 0; pc && count < 20000 && line < Lines; count++) {
        uint16_t w1 = chip_w(pc), w2 = chip_w(pc + 2);
        if (dump)
            fprintf(stderr, "%3d %3d  %04x %04x\n", line, cc, w1, w2);
        pc += 4;
        if (!(w1 & 1)) {
            // MOVE
            uint16_t reg = w1 & 0x1FE;
            if (reg == 0x88) {          // COPJMP1
                pc = start[0x80] << 16 | start[0x82];
            } else if (reg == 0x8A) {   // COPJMP2
                pc = start[0x84] << 16 | start[0x86];
            } else if (write_count < 8192) {
                // (before the bitplanes' start: this line; else the next;
                // a colour shows from where the beam is then, in this line:
                // measured on the Amiga, 4 lores pixels before 2 * cc)
                bool colour = reg >= 0x180 && reg < 0x1C0;
                if (colour && cc >= 0x30)
                    writes[write_count++] = {line, 2 * cc - 4, reg, w2};
                else
                    writes[write_count++] = {cc < 0x30 ? line : line + 1, 0, reg, w2};
                if (reg >= 0x80 && reg <= 0x86)
                    start[reg] = w2;
            }
            advance(4);
            continue;
        }
        // WAIT / SKIP: the beam against VP/HP with the masks
        int vp = w1 >> 8, hp = w1 & 0xFE, ve = (w2 >> 8 & 0x7F) | 0x80, he = w2 & 0xFE;
        auto reached = [&](int l, int c) {
            int v = l & 0xFF & ve, h = c & he;
            return v > (vp & ve) || (v == (vp & ve) && h >= (hp & he));
        };
        if (w2 & 1) {
            // SKIP: the next instruction left out if the beam is there
            if (reached(line, cc))
                pc += 4;
            advance(4);
            continue;
        }
        if (w1 == 0xFFFF && w2 == 0xFFFE)
            break;
        // to the first position that satisfies it (at most the frame's end)
        int guard = 0;
        while (!reached(line, cc) && line < Lines && guard++ < Lines * LineCC) {
            if (((line & 0xFF & ve) < (vp & ve)) || ((line & 0xFF & ve) == (vp & ve))) {
                advance(1);
            } else {
                // past it in this line's 8 bits: the next line
                advance(LineCC - cc);
            }
        }
        // (a wait for the line's end: the next instruction is on the next
        // line, as the copper's fetches take it there: the $FFDF wait)
        if ((hp & he) >= 0xDE)
            advance(LineCC - cc);
        else
            advance(4);
    }
}

uint32_t rgb(uint16_t c)
{
    uint32_t r = (c >> 8 & 15) * 17, g = (c >> 4 & 15) * 17, b = (c & 15) * 17;
    return r << 16 | g << 8 | b;
}

// The sprites of a line: each one's state of DMA
struct Sprite {
    uint32_t at;                // its list
    int vstart, vstop, hstart;
    int x;                      // the line's position and attachment (the next control
    bool attached_line;         // words come after its data)
    bool attached, armed, shown;
    uint16_t data, datb;
};

void sprite_control(Sprite &s, uint16_t pos, uint16_t ctl)
{
    s.vstart = (pos >> 8) | (ctl & 4) << 6;
    s.vstop = (ctl >> 8) | (ctl & 2) << 7;
    s.hstart = (pos & 0xFF) << 1 | (ctl & 1);
    s.attached = ctl & 0x80;
}

// Everything a line's pixels depend on, gathered as the frame's registers go. A line whose input is the one
// it was drawn from last time is not drawn again
struct Control {
    uint16_t con0, con2;
    uint16_t colours[32];       // at the line's start
    int16_t left, right;        // the display window, lores (empty: none)
    int16_t first;              // the first fetched pixel's lores position
    uint16_t words;             // fetched in a plane (0: no bitplanes)
    uint8_t depth, delay[2];
    uint8_t sprites;            // how many of `sprite` and `change`
    uint16_t changes;
};
struct SpriteBits {
    int16_t x;
    uint16_t planes[4];
    uint8_t base, pair;         // the colour before its first
};
struct Change {                 // a colour written during the line
    uint16_t at, colour, value;
};
constexpr int MaxWords = 64, MaxChanges = 256;

struct LineInput {
    Control control;
    SpriteBits sprite[8];
    Change change[MaxChanges];
    uint8_t planes[6][MaxWords * 2];
};

// The input into the one the line was drawn from; whether it was another one
bool take(LineInput &was, const LineInput &now)
{
    bool changed = false;
    auto part = [&](void *old, const void *value, size_t size) {
        if (memcmp(old, value, size)) {
            memcpy(old, value, size);
            changed = true;
        }
    };
    part(&was.control, &now.control, sizeof was.control);
    part(was.sprite, now.sprite, now.control.sprites * sizeof(SpriteBits));
    part(was.change, now.change, now.control.changes * sizeof(Change));
    for (int p = 0; p < now.control.depth; p++)
        part(was.planes[p], now.planes[p], now.control.words * 2u);
    return changed;
}

// Tables for the pixels: a byte of a bitplane as eight pixels of 0 or 1; a dual playfield's bits as the
// colour in front (1-7 playfield 1's, 9-15 playfield 2's), playfield 1 or 2 being the first
struct Tables {
    uint64_t spread[256];
    uint8_t dual[2][64];
    Tables()
    {
        for (int b = 0; b < 256; b++) {
            uint8_t pixels[8];
            for (int i = 0; i < 8; i++)
                pixels[i] = b >> (7 - i) & 1;
            memcpy(&spread[b], pixels, 8);
        }
        for (int v = 0; v < 64; v++) {
            int p1 = (v & 1) | (v >> 1 & 2) | (v >> 2 & 4), p2 = (v >> 1 & 1) | (v >> 2 & 2) | (v >> 3 & 4);
            dual[0][v] = uint8_t(p1 ? p1 : p2 ? 8 + p2 : 0);
            dual[1][v] = uint8_t(p2 ? 8 + p2 : p1);
        }
    }
};
const Tables tables;

int frame_x(int lores)
{
    int x = (lores - FirstX) * 2;
    return x < 0 ? 0 : x > FrameWidth ? FrameWidth : x;
}

// The bitplanes' value for each pixel of the frame's line (0 where nothing is fetched)
void playfield(const LineInput &in, uint8_t *pf)
{
    const Control &c = in.control;
    memset(pf, 0, FrameWidth);
    bool hires = c.con0 & 0x8000;
    // (a plane's delay moves it right, by up to 30 pixels)
    uint8_t value[MaxWords * 16 + 32] = {};
    for (int p = 0; p < c.depth; p++) {
        uint8_t *to = value + c.delay[p & 1];
        for (int i = 0; i < c.words * 2; i++, to += 8) {
            uint64_t eight;
            memcpy(&eight, to, 8);
            eight |= tables.spread[in.planes[p][i]] << p;
            memcpy(to, &eight, 8);
        }
    }
    int width = hires ? 1 : 2, x = (c.first - FirstX) * 2;
    int from = x < 0 ? (-x + width - 1) / width : 0, to = c.words * 16;
    if (x + to * width > FrameWidth)
        to = (FrameWidth - x) / width;
    if (from >= to)
        return;
    if (hires)
        memcpy(pf + x + from, value + from, size_t(to - from));
    else
        for (int i = from; i < to; i++)
            pf[x + 2 * i] = pf[x + 2 * i + 1] = value[i];
}

// A line's pixels: runs in which neither the colours nor the window change
void render(const LineInput &in, uint32_t *row)
{
    const Control &c = in.control;
    bool ham = c.con0 & 0x0800, dual = !ham && c.con0 & 0x0400;
    uint32_t colours[64];
    auto colour = [&](int n, uint16_t value) {
        colours[n] = rgb(value);
        colours[n + 32] = rgb(uint16_t(value >> 1 & 0x777));    // (extra half-brite)
    };
    for (int n = 0; n < 32; n++)
        colour(n, c.colours[n]);
    int left = frame_x(c.left), right = frame_x(c.right);
    uint8_t pf[FrameWidth];
    playfield(in, pf);
    if (dual)
        for (uint8_t &v : pf)
            v = tables.dual[c.con2 >> 6 & 1][v];

    // the sprites' pixels: at each place the first sprite that has one there, shown if it is in front of
    // the playfield's pixel
    struct {
        int16_t x;
        uint8_t colour;
    } dots[8 * 32];
    int count = 0;
    uint8_t taken[FrameWidth];
    if (c.sprites)
        memset(taken, 0, sizeof taken);
    for (int n = 0; n < c.sprites; n++) {
        const SpriteBits &s = in.sprite[n];
        for (int i = 0; i < 32; i++) {
            int x = (s.x + 1 - FirstX) * 2 + i, bit = 15 - i / 2;
            int v = (s.planes[0] >> bit & 1) | (s.planes[1] >> bit & 1) << 1 | (s.planes[2] >> bit & 1) << 2 |
                    (s.planes[3] >> bit & 1) << 3;
            if (!v || x < left || x >= right || taken[x])
                continue;
            taken[x] = 1;
            int priority = dual && pf[x] >= 8 ? c.con2 >> 3 & 7 : c.con2 & 7;
            if (!pf[x] || s.pair < priority)
                dots[count++] = {int16_t(x), uint8_t(s.base + v)};
        }
    }

    uint32_t held = colours[0];         // (hold and modify: the last pixel's colour)
    int change = 0;
    for (int x = 0; x < FrameWidth;) {
        for (; change < c.changes && frame_x(in.change[change].at) <= x; change++)
            colour(in.change[change].colour, in.change[change].value);
        int end = change < c.changes ? frame_x(in.change[change].at) : FrameWidth;
        int from = left < x ? x : left > end ? end : left, to = right > end ? end : right < from ? from : right;
        for (int i = x; i < from; i++)
            row[i] = colours[0];
        if (!ham) {
            for (int i = from; i < to; i++)
                row[i] = colours[pf[i]];
        } else {
            for (int i = from; i < to; i++) {
                uint32_t v = pf[i] & 15u;
                switch (pf[i] >> 4) {
                case 0: held = colours[v]; break;
                case 1: held = (held & 0xFFFF00) | v * 17; break;
                case 2: held = (held & 0x00FFFF) | v * 17 << 16; break;
                case 3: held = (held & 0xFF00FF) | v * 17 << 8; break;
                }
                row[i] = held;
            }
        }
        for (int i = to; i < end; i++)
            row[i] = colours[0];
        for (int i = 0; i < count; i++)
            if (dots[i].x >= x && dots[i].x < end)
                row[dots[i].x] = colours[dots[i].colour];
        x = end;
    }
}

} // namespace

struct Display::Inputs {
    LineInput line[FrameHeight];
};

Display::Display() : inputs(new Inputs()) {}
Display::~Display() { delete inputs; }

// The frame as the registers and the memory are now. The lines that are not as they were in the last one
// are drawn; the first and the last of them (none: false)
bool Display::draw(int &first_changed, int &last_changed)
{
    first_changed = FrameHeight;
    last_changed = -1;
    State st;
    for (uint32_t o = 0; o < 0x200; o += 2)
        st[o] = host_chip_read(o);
    State copper_start = st;
    copper(copper_start);
    uint16_t dma = host_chip_read(0x02);
    uint32_t planes[6];
    for (int p = 0; p < 6; p++)
        planes[p] = uint32_t(st[0xE0 + 4 * p]) << 16 | st[0xE2 + 4 * p];
    Sprite sprites[8] = {};
    for (int n = 0; n < 8; n++) {
        sprites[n].at = uint32_t(st[0x120 + 4 * n]) << 16 | st[0x122 + 4 * n];
        sprites[n].vstart = sprites[n].vstop = -1;
    }
    static LineInput in;
    bool vdisplay = false;
    int w = 0;
    for (int line = 0; line < Lines; line++) {
        Control &c = in.control;
        memset(&c, 0, sizeof c);
        // the writes for this line (the colours later in it: later)
        int later = w;
        for (; w < write_count && writes[w].line <= line; w++) {
            uint16_t o = writes[w].offset, v = writes[w].value;
            if (writes[w].at) {
                if (c.changes < MaxChanges)
                    in.change[c.changes++] = {uint16_t(writes[w].at), uint16_t((o - 0x180) >> 1), v};
                continue;
            }
            if (o == 0x96) {            // DMACON through the copper
                host_chip_write(o, v);
                dma = host_chip_read(0x02);
                continue;
            }
            st[o] = v;
            if (o >= 0xE0 && o < 0xF8) {
                int p = (o - 0xE0) >> 2;
                planes[p] = uint32_t(st[0xE0 + 4 * p]) << 16 | st[0xE2 + 4 * p];
            }
            if (o >= 0x120 && o < 0x140) {
                int n = (o - 0x120) >> 2;
                sprites[n].at = uint32_t(st[0x120 + 4 * n]) << 16 | st[0x122 + 4 * n];
                sprites[n].vstart = -1;
            }
            if (o >= 0x140 && o < 0x180 && (o & 7) == 0) {
                // SPRxPOS/CTL written by the CPU or the copper
                int n = (o - 0x140) >> 3;
                sprite_control(sprites[n], st[0x140 + 8 * n], st[0x142 + 8 * n]);
            }
        }
        for (int n = 0; n < 32; n++)
            c.colours[n] = st[0x180 + 2 * n];
        for (; later < w; later++)
            if (writes[later].at)
                st[writes[later].offset] = writes[later].value;

        uint16_t diwstrt = st[0x8E], diwstop = st[0x90];
        int vstart = diwstrt >> 8, vstop = diwstop >> 8;
        if (!(vstop & 0x80))
            vstop |= 0x100;
        if (line == vstart)
            vdisplay = true;
        if (line == vstop)
            vdisplay = false;
        if (vdisplay) {
            c.left = diwstrt & 0xFF;
            c.right = (diwstop & 0xFF) | 0x100;
        }
        c.con0 = st[0x100];
        c.con2 = st[0x104];
        // the bitplanes' words (DMAEN, BPLEN)
        int depth = c.con0 >> 12 & 7;
        if (depth > 6)
            depth = 6;
        if ((dma & 0x0300) == 0x0300 && vdisplay && depth) {
            bool hires = c.con0 & 0x8000;
            int ddfstrt = st[0x92] & 0xFC, ddfstop = st[0x94] & 0xFC;
            int words = hires ? (ddfstop - ddfstrt) / 4 + 2 : (ddfstop - ddfstrt) / 8 + 1;
            if (words > 0 && words <= MaxWords) {
                c.words = uint16_t(words);
                c.depth = uint8_t(depth);
                c.first = int16_t(ddfstrt * 2 + (hires ? 9 : 17));
                for (int i = 0; i < 2; i++)
                    c.delay[i] = uint8_t((st[0x102] >> 4 * i & 15) << hires);
                for (int p = 0; p < depth; p++) {
                    memcpy(in.planes[p], ptr<void>(planes[p] & ~1u), size_t(words) * 2);
                    planes[p] += uint32_t(words * 2 + int16_t(p & 1 ? st[0x10A] : st[0x108]));
                }
            }
        }
        // the sprites of the line
        if ((dma & 0x0220) == 0x0220) {
            for (Sprite &s : sprites) {
                s.shown = false;
                if (!s.at)
                    continue;
                if (s.vstart < 0) {
                    // the control words at the start of the list
                    sprite_control(s, chip_w(s.at), chip_w(s.at + 2));
                    s.at += 4;
                    s.armed = true;
                }
                if (line < s.vstart || line >= s.vstop || !s.armed)
                    continue;
                s.data = chip_w(s.at);
                s.datb = chip_w(s.at + 2);
                s.at += 4;
                s.shown = true;
                s.x = s.hstart;
                s.attached_line = s.attached;
                if (line == s.vstop - 1) {
                    // the next control words: the sprite again further down, or the end
                    uint16_t pos = chip_w(s.at), ctl = chip_w(s.at + 2);
                    s.at += 4;
                    if (!pos && !ctl)
                        s.armed = false;
                    else
                        sprite_control(s, pos, ctl);
                }
            }
            for (int n = 0; n < 8; n++) {
                const Sprite &s = sprites[n];
                bool odd = n & 1;
                if (!s.shown || (odd && s.attached_line))
                    continue;               // (an attached one with its even partner)
                SpriteBits bits = {int16_t(s.x), {s.data, s.datb, 0, 0}, uint8_t(16 + (n >> 1) * 4), uint8_t(n >> 1)};
                if (!odd && sprites[n + 1].shown && sprites[n + 1].attached_line) {
                    bits.planes[2] = sprites[n + 1].data;
                    bits.planes[3] = sprites[n + 1].datb;
                    bits.base = 16;
                }
                in.sprite[c.sprites++] = bits;
            }
        }
        int y = line - FirstLine;
        if (y < 0 || y >= FrameHeight)
            continue;
        if (take(inputs->line[y], in) || !drawn) {
            render(in, pixels + y * FrameWidth);
            if (y < first_changed)
                first_changed = y;
            last_changed = y;
        }
    }
    drawn = true;
    return last_changed >= 0;
}

// The frame as a PPM file (AMOS_SHOT: when AMOS ends)
void display_save(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        return;
    Display *display = new Display();
    int first, last;
    display->draw(first, last);
    fprintf(f, "P6\n%d %d\n255\n", FrameWidth, FrameHeight);
    for (uint32_t p : display->pixels) {
        uint8_t c[3] = {uint8_t(p >> 16), uint8_t(p >> 8), uint8_t(p)};
        fwrite(c, 1, 3, f);
    }
    fclose(f);
    delete display;
}

} // namespace amos::host
