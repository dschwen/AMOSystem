// The size of the host's picture (display.cpp draws it, sdl.cpp shows it, overlay.cpp draws into it)
#pragma once

namespace amos::host {

// in hires pixels: 768 by 288 lines (the lines of the beam 26 to 313)
constexpr int FrameWidth = 768, FrameHeight = 288;

} // namespace amos::host
