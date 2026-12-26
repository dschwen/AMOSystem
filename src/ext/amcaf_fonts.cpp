// AMCAF: the fonts of the screen and of the windows (R08b-R091): a font of the system or of FONTS:, one kept in a bank.

#include "ext/amcaf.h"
#include "ext/third_party.h"
#include "hal/gfx.h"
#include "lib/banks.h"
#include "lib/strings.h"

#include <graphics/rastport.h>
#include <graphics/text.h>

using namespace amos;
using namespace amos::amcaf;

namespace {

RastPort *rastport() { return ptr<RastPort>(peek_l(reinterpret_cast<uint8_t *>(current_screen()) + 328)); }

// A bank font: "FONT", 0, the places of the data, of the characters' places, of their spaces and kerns (0: none), the
// TextFont, its name
constexpr uint32_t Font = 0x464F4E54, FontAt = 24, NameAt = 76, DataAt = 106;

} // namespace

extern "C" {

// CHANGE FONT name$[,height[,style]]: the font of the screen's Text
void amcaf_change_font_3(GuestString name, int32_t height, int32_t style)
{
    RastPort *rp = rastport();
    char *text = reinterpret_cast<char *>(state_at(0));
    uint32_t n = name.size();
    if (!n || n > 100)
        fon_call();
    name.copy_to(text, 0, n);
    if (n < 5 || text[n - 5] != '.') {
        for (const char *end = ".font"; *end; end++)
            text[n++] = *end;
    }
    text[n] = 0;
    TextAttr attr = {};
    attr.ta_Name = reinterpret_cast<decltype(attr.ta_Name)>(text);
    attr.ta_YSize = uint16_t(height);
    attr.ta_Style = uint8_t(style);
    attr.ta_Flags = 2;                  // (FPF_DISKFONT)
    TextFont *font = hal::open_font(&attr, true);
    if (!font)
        ext3::error(ext3::Id::amcaf, 10);
    hal::close_font(rp->Font);
    hal::set_font(rp, font);
}
void amcaf_change_font_2(GuestString name, int32_t height) { amcaf_change_font_3(name, height, 0); }
void amcaf_change_font_1(GuestString name) { amcaf_change_font_3(name, 8, 0); }

// =FONT STYLE: the flags of the screen's font
int32_t amcaf_font_style() { return rastport()->Font->tf_Flags; }

// CHANGE PRINT FONT bank: the font of the current window: 256 characters of 8 bytes
void amcaf_change_print_font(int32_t bank)
{
    uint32_t at = bank_or_address(bank);
    ptr<Window>(current_screen()->EcWindow)->WiFont = at;
}

// MAKE BANK FONT bank: the screen's font into a bank
void amcaf_make_bank_font(int32_t bank)
{
    const TextFont *f = rastport()->Font;
    uint32_t chars = uint32_t(uint8_t(f->tf_HiChar - f->tf_LoChar)) + 2, data = uint32_t(f->tf_YSize) * f->tf_Modulo;
    uint32_t size = DataAt + data + 4 * chars + (f->tf_CharSpace ? 2 * chars : 0) + (f->tf_CharKern ? 2 * chars : 0);
    ContextCursor b = bank_reserve(uint32_t(bank), BankData | BankChip, size, "BankFont");
    if (!b)
        error(24);
    uint8_t *to = bank_host_view(b), *t = to + FontAt;
    uint32_t loc = DataAt + data, space = f->tf_CharSpace ? loc + 4 * chars : 0,
             kern = f->tf_CharKern ? loc + 4 * chars + (space ? 2 * chars : 0) : 0;
    poke_l(to, Font);
    poke_l(to + 4, 0);
    poke_l(to + 8, DataAt);
    poke_l(to + 12, loc);
    poke_l(to + 16, space);
    poke_l(to + 20, kern);
    for (uint32_t i = 0; i < 52 + 30; i++)
        t[i] = 0;
    t[8] = f->tf_Message.mn_Node.ln_Type;
    poke_w(t + 18, f->tf_Message.mn_Length);
    poke_w(t + 20, f->tf_YSize);
    t[22] = f->tf_Style;
    t[23] = f->tf_Flags;
    poke_w(t + 24, f->tf_XSize);
    poke_w(t + 26, f->tf_Baseline);
    poke_w(t + 28, f->tf_BoldSmear);
    poke_w(t + 30, 9999);               // (its users: it is never thrown out)
    t[32] = f->tf_LoChar;
    t[33] = f->tf_HiChar;
    poke_w(t + 38, f->tf_Modulo);
    const char *name = f->tf_Message.mn_Node.ln_Name;
    for (uint32_t i = 0; i < 29 && name && name[i]; i++)
        to[NameAt + i] = uint8_t(name[i]);
    const uint8_t *from = static_cast<const uint8_t *>(f->tf_CharData);
    for (uint32_t i = 0; i < data; i++)
        to[DataAt + i] = from[i];
    for (uint32_t i = 0; i < chars; i++) {
        poke_l(to + loc + 4 * i, static_cast<const ULONG *>(f->tf_CharLoc)[i]);
        if (space)
            poke_w(to + space + 2 * i, uint16_t(static_cast<const WORD *>(f->tf_CharSpace)[i]));
        if (kern)
            poke_w(to + kern + 2 * i, uint16_t(static_cast<const WORD *>(f->tf_CharKern)[i]));
    }
}

// CHANGE BANK FONT bank: the screen's font from a bank
void amcaf_change_bank_font(int32_t bank)
{
    ContextCursor b = decode_context_cursor(bank_or_address(bank));
    if (peek_l(b) != Font)
        fon_call();
    hal::set_font(rastport(), hal::bank_font(bank_host_view(b)));
}
}

#if !defined(__mc68000__)
#include "runtime/bindings/ext_amcaf_fonts.inc"
#endif
