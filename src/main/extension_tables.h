// The extensions linked into this AMOS (main/libraries.cpp), for the host's bundler (host/game.cpp)
#pragma once

#include <stdint.h>

namespace amos::boot {

// The file of the nth of them (from 0; null after the last)
const char *extension_name(int n);
// The library's image (its file without the hunk header); null: not linked in
const uint8_t *extension_image(const char *file);
// Is the command at this place of its token table implemented?
bool extension_implements(const char *file, uint16_t offset);

} // namespace amos::boot
