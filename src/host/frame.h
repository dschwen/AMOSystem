// The size of the host's picture (display.cpp draws it, sdl.cpp shows it, overlay.cpp draws into it)
#pragma once

#include <stdint.h>

namespace amos::host {

// in hires pixels: 768 by 288 lines (the lines of the beam 26 to 313)
constexpr int FrameWidth = 768, FrameHeight = 288;

// A picture of the display (display.cpp), kept from one frame to the next: 0x00RRGGBB
class Display {
public:
    Display();
    ~Display();
    Display(const Display &) = delete;
    Display &operator=(const Display &) = delete;

    bool draw(int &first_changed, int &last_changed);

    uint32_t pixels[FrameWidth * FrameHeight];

private:
    struct Inputs;              // what each line was drawn from
    Inputs *inputs;
    bool drawn = false;
};

} // namespace amos::host
