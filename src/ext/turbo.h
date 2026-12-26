// The Turbo Plus extension's parts share these (turbo.cpp).
#pragma once

#include "core/amos.h"
#include "ext/third_party.h"
#include "lib/strings.h"

namespace amos::turbo {

// The library's own data, 1752 bytes (ExtAdr), as far as the C++ uses it
enum : uint32_t {
    MaskPalette = 920,          // word, -1
    MaskColours = 936,          // word, -1
    SceneIconBank = 952,        // word: the icon bank Scene Icon uses (2)
    ScenePalette = 956,         // long, -1: Scene Mask Palette
    PlaneMask = 1084,           // word: Set Planes (-1: all)
};
uint8_t *state_at(uint32_t at);

// Error n of the library's list
[[noreturn]] inline void fail(uint32_t n) { ext3::error(ext3::Id::turbo, n); }

// The current screen; the screen of a number, or a Logic() or Physic() value, and its bitplanes
Screen *screen();
struct Planes {
    Screen *screen;
    be_u32 *planes;
};
Planes planes_of(int32_t n);

// An image to draw: words and lines, its bitplanes one after another; the mask (or nullptr) is one bitplane
struct Picture {
    const uint8_t *data, *mask;
    int32_t words, lines, planes;
};
// One of an AMOS bank's or a block's: a header of five words, the data; and the mask after a long, if it is one's address
Picture picture(uint32_t image, uint32_t mask);
// Drawn in the logic screen with its upper left corner at x,y, what is outside left out. A plane whose bit
// in the mask is 0 is left as it is, and the image's bitplane goes to the next one. The blitter has to be the caller's
void draw_picture(const Screen *s, const Picture &p, int32_t x, int32_t y, uint32_t planes = 0xFFFFFFFFu);

// A file as a bank of data called bank_name (8 characters); 0, or the AMOS error
int32_t load_bank(GuestString file, int32_t bank, const char *bank_name);

// Each part back to its start, at each Default and at the end
void shapes_default();
void blits_default();
void icons_default();
void scenes_default();

} // namespace amos::turbo
