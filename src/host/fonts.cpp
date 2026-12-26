// The fonts on another host: topaz, the Amiga's font in ROM, taken from
// the user's Kickstart when AMOS is built (tools/extract_topaz.py: build/
// host/topaz.cpp), else AROS's topaz 8 (data/fonts/topaz8); without
// either, a stand-in of the same size (boxes). The
// fonts are TextFonts of the host (native fields), their data below 4GB.

#include "hal/files.h"
#include "hal/system.h"
#include "host/romfont.h"
#include "runtime/runtime.h"

#include <graphics/text.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace amos;



namespace {

struct Font {
    TextFont font;
    char name[32];
    int users;
};

Font *fonts[16];

// A copy below 4GB
template <typename T> T *low_copy(const void *from, size_t n)
{
    T *to = static_cast<T *>(hal::allocate(uint32_t(n), 0x10000));
    if (to && from)
        memcpy(to, from, n);
    return to;
}

Font *font_from(const host::RomFont &r, uint16_t size);

// The topaz of size, from the ROM's (build/host/topaz.cpp), as a font of
// the host
Font *rom_font(uint16_t size)
{
    for (int i = 0; i < host::rom_font_count; i++) {
        const host::RomFont &r = host::rom_fonts[i];
        if (r.ysize != size)
            continue;
        return font_from(r, size);
    }
    // (a size the ROM does not have: topaz 8's characters in its height)
    for (int i = 0; i < host::rom_font_count; i++)
        if (host::rom_fonts[i].ysize == 8)
            return font_from(host::rom_fonts[i], size);
    return nullptr;
}

Font *font_from(const host::RomFont &r, uint16_t size)
{
    {
        Font *f = low_copy<Font>(nullptr, sizeof(Font));
        TextFont &t = f->font;
        t.tf_YSize = size;
        t.tf_Style = r.style;
        t.tf_Flags = r.flags;
        t.tf_XSize = r.xsize;
        t.tf_Baseline = r.baseline;
        t.tf_BoldSmear = r.boldsmear;
        t.tf_LoChar = r.lo;
        t.tf_HiChar = r.hi;
        t.tf_Modulo = r.modulo;
        int chars = r.hi - r.lo + 2;
        uint8_t *data = low_copy<uint8_t>(nullptr, size_t(r.modulo) * size);
        memcpy(data, r.data, size_t(r.modulo) * (size < r.ysize ? size : r.ysize));
        t.tf_CharData = data;
        t.tf_CharLoc = low_copy<ULONG>(r.locs, sizeof(ULONG) * size_t(chars));
        snprintf(f->name, sizeof f->name, "topaz.font");
        t.tf_Message.mn_Node.ln_Name = f->name;
        return f;
    }
}

// Without the ROM: boxes of the size asked for
Font *stand_in(uint16_t size)
{
    Font *f = low_copy<Font>(nullptr, sizeof(Font));
    TextFont &t = f->font;
    t.tf_YSize = size;
    t.tf_XSize = 8;
    t.tf_Baseline = uint16_t(size - 2);
    t.tf_LoChar = 32;
    t.tf_HiChar = 255;
    int chars = 255 - 32 + 2;
    t.tf_Modulo = uint16_t(chars);
    uint8_t *data = low_copy<uint8_t>(nullptr, size_t(chars) * size);
    ULONG *locs = low_copy<ULONG>(nullptr, sizeof(ULONG) * size_t(chars));
    for (int c = 0; c < chars; c++) {
        locs[c] = uint32_t(c * 8) << 16 | 8;
        if (c == 0)
            continue;       // the space
        for (int y = 1; y < size - 1; y++)
            data[y * chars + c] = y == 1 || y == size - 2 ? 0x7C : 0x44;
    }
    t.tf_CharData = data;
    t.tf_CharLoc = locs;
    snprintf(f->name, sizeof f->name, "topaz.font");
    t.tf_Message.mn_Node.ln_Name = f->name;
    return f;
}

// A font from a TextFont as the Amiga has it in memory (big-endian), its parts at places the caller gives (space
// and kern may be null); its name
Font *font_from_amiga(const uint8_t *t, const char *name, const uint8_t *data, const uint8_t *loc,
                      const uint8_t *space, const uint8_t *kern)
{
    Font *f = low_copy<Font>(nullptr, sizeof(Font));
    TextFont &to = f->font;
    to.tf_YSize = peek_w(t + 20);
    to.tf_Style = t[22];
    to.tf_Flags = t[23];
    to.tf_XSize = peek_w(t + 24);
    to.tf_Baseline = peek_w(t + 26);
    to.tf_BoldSmear = peek_w(t + 28);
    to.tf_LoChar = t[32];
    to.tf_HiChar = t[33];
    to.tf_Modulo = peek_w(t + 38);
    size_t chars = size_t(to.tf_HiChar - to.tf_LoChar + 2);
    to.tf_CharData = low_copy<uint8_t>(data, size_t(to.tf_Modulo) * to.tf_YSize);
    ULONG *locs = low_copy<ULONG>(nullptr, sizeof(ULONG) * chars);
    for (size_t i = 0; i < chars; i++)
        locs[i] = peek_l(loc + 4 * i);
    to.tf_CharLoc = locs;
    auto words = [chars](const uint8_t *from) -> WORD * {
        if (!from)
            return nullptr;
        WORD *w = low_copy<WORD>(nullptr, sizeof(WORD) * chars);
        for (size_t i = 0; i < chars; i++)
            w[i] = int16_t(peek_w(from + 2 * i));
        return w;
    };
    to.tf_CharSpace = words(space);
    to.tf_CharKern = words(kern);
    snprintf(f->name, sizeof f->name, "%s", name);
    to.tf_Message.mn_Node.ln_Name = f->name;
    return f;
}

// A font of the FONTS: directory: a file NAME/SIZE, a program (one hunk of code and its relocation) that holds a
// DiskFontHeader and the font's data
Font *disk_font(const char *name, uint16_t size)
{
    char path[80];
    int n = int(strlen(name));
    if (n > 5 && !strcasecmp(name + n - 5, ".font"))
        n -= 5;
    snprintf(path, sizeof path, "%s%.*s/%d", strchr(name, ':') ? "" : "FONTS:", n, name, size);
    hal::File file = hal::open(path, hal::ModeOldFile);
    if (!file)
        return nullptr;
    hal::seek(file, 0, hal::SeekEnd);
    int32_t length = hal::seek(file, 0, hal::SeekBeginning);
    uint8_t *b = length > 200 ? static_cast<uint8_t *>(calloc(size_t(length), 1)) : nullptr;
    bool read = b && hal::read(file, b, length) == length;
    hal::close(file);
    Font *f = nullptr;
    // hunk header (no names, one hunk), its size, the code hunk: the program from there, the header after its
    // first long and its node
    if (read && peek_l(b) == 0x3F3 && !peek_l(b + 4) && peek_l(b + 8) == 1 && peek_l(b + 24) == 0x3E9) {
        const uint8_t *code = b + 32, *t = code + 4 + 14 + 2 + 2 + 4 + 32;
        uint32_t room = uint32_t(length) - 32;
        auto part = [&](int at, uint32_t bytes) {
            uint32_t from = peek_l(t + at);
            return from && from <= room && bytes <= room - from ? code + from : nullptr;
        };
        uint32_t chars = uint32_t(t[33] - t[32] + 2);
        const uint8_t *data = part(34, uint32_t(peek_w(t + 38)) * peek_w(t + 20)), *loc = part(40, chars * 4);
        if (peek_w(code + 18) == 0x0F80 && t[33] >= t[32] && data && loc)
            f = font_from_amiga(t, name, data, loc, part(44, chars * 2), part(48, chars * 2));
    }
    free(b);
    return f;
}

} // namespace

namespace amos::host {

TextFont *font_of_bank(const uint8_t *bank)
{
    auto part = [bank](int at) { return peek_l(bank + at) ? bank + peek_l(bank + at) : nullptr; };
    char name[31] = {};
    memcpy(name, bank + 76, 30);
    return &font_from_amiga(bank + 24, name, part(8), part(12), part(16), part(20))->font;
}

TextFont *font_open(const char *name, uint16_t size, bool disk)
{
    if (!name)
        return nullptr;
    if (strcasecmp(name, "topaz.font") || (disk && size != 8 && size != 9)) {
        for (Font *f : fonts)
            if (f && f->font.tf_YSize == size && !strcasecmp(f->name, name)) {
                f->users++;
                return &f->font;
            }
        Font *f = disk ? disk_font(name, size) : nullptr;
        if (f)
            for (Font *&slot : fonts)
                if (!slot) {
                    slot = f;
                    break;
                }
        if (f || strcasecmp(name, "topaz.font"))
            return f ? &f->font : nullptr;
    }
    if (size != 9)
        size = 8;
    for (Font *f : fonts)
        if (f && f->font.tf_YSize == size && !strcasecmp(f->name, "topaz.font")) {
            f->users++;
            return &f->font;
        }
    Font *f = rom_font(size);
    if (!f) {
        static bool told;
        if (!told)
            fprintf(stderr, "amos: built without a Kickstart's topaz: boxes instead\n");
        told = true;
        f = stand_in(size);
    }
    for (Font *&slot : fonts)
        if (!slot) {
            slot = f;
            break;
        }
    f->users = 1;
    return &f->font;
}

void font_close(TextFont *) {}

} // namespace amos::host
