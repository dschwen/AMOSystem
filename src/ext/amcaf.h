// The AMCAF extension's data (the state the library keeps in its 9,142 bytes at ExtAdr), as far as the
// commands in C++ use it. Offsets are the library's own.
#pragma once

#include "core/amos.h"

namespace amos::amcaf {

enum : uint32_t {
    MouseShift = 750,           // word: the second mouse's scale (a shift)
    MouseOldX = 752,            // words: the counters of JOY1DAT as they were
    MouseOldY = 754,
    MouseX = 756,               // words: its position
    MouseY = 758,
    MouseMinX = 760,            // words: the limits (before the shift)
    MouseMinY = 762,
    MouseMaxX = 764,
    MouseMaxY = 766,
    VblMode = 662,              // word: 0 the player ticks from a CIA timer, -1 from the vertical blank
    VblInstalled = 696,         // word: the player's vertical blank routine is in (-1)
    CiaInstalled = 698,         // word: its CIA timer is in (-1)
    Module = 700,               // long: the module (Pt Play, Pt Bank)
    ModuleBank = 704,           // long: the number it was given as
    SampleBank = 708,           // long: Pt Sam Bank's sample bank
    CiaConstant = 712,          // long: the clock the timer's period is made from (the tempo divides it)
    Player = 716,               // long: the player's block (Pt Data Base)
    SampleVolume = 720,         // word: the volume of Pt Sam Play and Pt Raw Play (64)
    Stars = 586,                // long: Td Stars Bank's stars (12 bytes each)
    StarsMinX = 590,            // words: their limits, 64ths of a pixel
    StarsMinY = 592,
    StarsMaxX = 594,
    StarsMaxY = 596,
    StarsX = 598,               // words: where they come from
    StarsY = 600,
    StarsGravityX = 602,
    StarsGravityY = 604,
    StarsAccelerate = 606,      // word: not 0, they accelerate
    StarsPlane1 = 608,          // words: the two bitplanes * 4
    StarsPlane2 = 610,
    StarsLast = 612,            // word: their number - 1
    Coords = 614,               // long: the coordinates' bank
    Splinters = 618,            // long: Splinters Bank's splinters (22 bytes each)
    SplintersMinX = 622,        // words: their limits, 16ths of a pixel
    SplintersMinY = 624,
    SplintersMaxX = 626,
    SplintersMaxY = 628,
    SplintersGravityX = 630,
    SplintersGravityY = 632,
    SplintersColour = 634,      // word: the colour left behind
    SplintersPlanes = 636,      // word: the bitplanes - 1
    SplintersFuel = 638,        // word: the moves a splinter has
    SplintersLast = 640,        // word: their number - 1
    SplintersMax = 642,         // word: new ones in a move
    ShadeMask = 644,            // word: Shade Bob Mask
    ShadePlanes = 646,          // word: Shade Bob Planes - 1
    VecX = 768,                 // words: Vec Rot Pos
    VecY = 770,
    VecZ = 772,
    VecAngleZ = 774,            // words: Vec Rot Angles * 2
    VecAngleY = 776,
    VecAngleX = 778,
    VecRotX = 780,              // words: the last results
    VecRotY = 782,
    VecRotZ = 784,
    VecMatrix = 798,            // nine words
    DateTime = 896,             // Current Date's DateStamp
    Notation = 722,             // word: Red Val and the others' colours, 4 (12 bits) or 8 (24 bits)
    TileBank = 864,             // long: Ptile Bank
    TransSource = 1174,         // long: the transitions' source (64K), their map, its size
    TransMap = 1178,
    TransWidth = 1182,
    TransHeight = 1184,
    Palettes = 1194,            // Pal Get Screen's 8 palettes of 32 colours
    CopyX = 856,                // words: the limits of Blitter Copy (a word's x, y, its width in words, its height)
    CopyY = 858,
    CopyWords = 860,
    CopyHeight = 862,
    AudioLocked = 1168,         // word: Audio Lock done (-1)
    Silence = 9138,             // long: four bytes of chip memory of zeros: what a sample effect ends on
};

uint8_t *state();
uint8_t *state_at(uint32_t at);
inline int16_t s16(uint32_t at) { return int16_t(peek_w(state_at(at))); }
inline void s16(uint32_t at, int32_t v) { poke_w(state_at(at), uint16_t(v)); }
inline uint32_t s32(uint32_t at) { return peek_l(state_at(at)); }
inline void s32(uint32_t at, uint32_t v) { poke_l(state_at(at), v); }

// R183, R1e26: the commands' state at each Default
void particles_default();

// The screen of a number, or of a Logic() or Physic() value (GetEc: error 47 if there is none), and the
// current one (the same error)
Screen *screen_of(int32_t n);
Screen *current_screen();

// The extension's sine: 1024 words, 256 the peak (amcaf_math.cpp)
const int16_t *sine_table();

} // namespace amos::amcaf
