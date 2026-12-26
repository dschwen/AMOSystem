// The Turbo Plus extension's parts share these (turbo.cpp).
#pragma once

#include "core/amos.h"
#include "ext/third_party.h"

namespace amos::turbo {

// The library's own data, 1752 bytes (ExtAdr), as far as the C++ uses it
enum : uint32_t {
    MaskPalette = 920,          // word, -1
    MaskColours = 936,          // word, -1
    SceneIconBank = 952,        // word: the icon bank Scene Icon uses (2)
    Unknown956 = 956,           // long, -1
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

// Each part back to its start, at each Default and at the end
void shapes_default();
void blits_default();

} // namespace amos::turbo
