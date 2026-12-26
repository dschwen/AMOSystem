// Generated in the defining TU: the compiler sees the real signature.
#include "runtime/typed_call.h"
#include "interp/interp.h"
namespace amos {
namespace boot {}
namespace dbl {}
namespace dev {}
namespace ed {}
namespace ffp {}
namespace host {}
namespace interp {}
namespace menu {}
namespace monitor {}
namespace music {}
namespace verif {}
namespace w {}
}
namespace amos::host {
using namespace ::amos;
using namespace ::amos::boot;
using namespace ::amos::dbl;
using namespace ::amos::dev;
using namespace ::amos::ed;
using namespace ::amos::ffp;
using namespace ::amos::interp;
using namespace ::amos::menu;
using namespace ::amos::monitor;
using namespace ::amos::music;
using namespace ::amos::verif;
using namespace ::amos::w;
extern "C" {
uint64_t amos_typed_amcaf_convert_grey(const uint32_t* words) { return typed_library_call<&amcaf_convert_grey, 2, 0>(words); }
uint64_t amos_typed_amcaf_ham_fade_out(const uint32_t* words) { return typed_library_call<&amcaf_ham_fade_out, 1, 0>(words); }
uint64_t amos_typed_amcaf_ham_point(const uint32_t* words) { return typed_library_call<&amcaf_ham_point, 2, 4>(words); }
uint64_t amos_typed_amcaf_make_pix_mask(const uint32_t* words) { return typed_library_call<&amcaf_make_pix_mask, 6, 0>(words); }
uint64_t amos_typed_amcaf_pix_brighten_7(const uint32_t* words) { return typed_library_call<&amcaf_pix_brighten_7, 7, 0>(words); }
uint64_t amos_typed_amcaf_pix_brighten_8(const uint32_t* words) { return typed_library_call<&amcaf_pix_brighten_8, 8, 0>(words); }
uint64_t amos_typed_amcaf_pix_darken_7(const uint32_t* words) { return typed_library_call<&amcaf_pix_darken_7, 7, 0>(words); }
uint64_t amos_typed_amcaf_pix_darken_8(const uint32_t* words) { return typed_library_call<&amcaf_pix_darken_8, 8, 0>(words); }
uint64_t amos_typed_amcaf_pix_shift_down_7(const uint32_t* words) { return typed_library_call<&amcaf_pix_shift_down_7, 7, 0>(words); }
uint64_t amos_typed_amcaf_pix_shift_down_8(const uint32_t* words) { return typed_library_call<&amcaf_pix_shift_down_8, 8, 0>(words); }
uint64_t amos_typed_amcaf_pix_shift_up_7(const uint32_t* words) { return typed_library_call<&amcaf_pix_shift_up_7, 7, 0>(words); }
uint64_t amos_typed_amcaf_pix_shift_up_8(const uint32_t* words) { return typed_library_call<&amcaf_pix_shift_up_8, 8, 0>(words); }
uint64_t amos_typed_amcaf_rain_fade_2a(const uint32_t* words) { return typed_library_call<&amcaf_rain_fade_2a, 2, 0>(words); }
uint64_t amos_typed_amcaf_rain_fade_2b(const uint32_t* words) { return typed_library_call<&amcaf_rain_fade_2b, 2, 0>(words); }
uint64_t amos_typed_amcaf_set_rain_colour(const uint32_t* words) { return typed_library_call<&amcaf_set_rain_colour, 2, 0>(words); }
uint64_t amos_typed_amcaf_set_sprite_priority(const uint32_t* words) { return typed_library_call<&amcaf_set_sprite_priority, 1, 0>(words); }
uint64_t amos_typed_amcaf_shade_bob_down(const uint32_t* words) { return typed_library_call<&amcaf_shade_bob_down, 4, 0>(words); }
uint64_t amos_typed_amcaf_shade_bob_mask(const uint32_t* words) { return typed_library_call<&amcaf_shade_bob_mask, 1, 0>(words); }
uint64_t amos_typed_amcaf_shade_bob_planes(const uint32_t* words) { return typed_library_call<&amcaf_shade_bob_planes, 1, 0>(words); }
uint64_t amos_typed_amcaf_shade_bob_up(const uint32_t* words) { return typed_library_call<&amcaf_shade_bob_up, 4, 0>(words); }
uint64_t amos_typed_amcaf_shade_pix_2(const uint32_t* words) { return typed_library_call<&amcaf_shade_pix_2, 2, 0>(words); }
uint64_t amos_typed_amcaf_shade_pix_3(const uint32_t* words) { return typed_library_call<&amcaf_shade_pix_3, 3, 0>(words); }
uint64_t amos_typed_amcaf_x_raster(const uint32_t* words) { return typed_library_call<&amcaf_x_raster, 0, 4>(words); }
uint64_t amos_typed_amcaf_y_raster(const uint32_t* words) { return typed_library_call<&amcaf_y_raster, 0, 4>(words); }
}
}
