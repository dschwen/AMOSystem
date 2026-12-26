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
uint64_t amos_typed_turbo_reserve_scene(const uint32_t* words) { return typed_library_call<&turbo_reserve_scene, 3, 0>(words); }
uint64_t amos_typed_turbo_scene_16_bottom(const uint32_t* words) { return typed_library_call<&turbo_scene_16_bottom, 2, 0>(words); }
uint64_t amos_typed_turbo_scene_16_change(const uint32_t* words) { return typed_library_call<&turbo_scene_16_change, 3, 0>(words); }
uint64_t amos_typed_turbo_scene_16_check(const uint32_t* words) { return typed_library_call<&turbo_scene_16_check, 2, 4>(words); }
uint64_t amos_typed_turbo_scene_16_def(const uint32_t* words) { return typed_library_call<&turbo_scene_16_def, 8, 0>(words); }
uint64_t amos_typed_turbo_scene_16_do(const uint32_t* words) { return typed_library_call<&turbo_scene_16_do, 2, 0>(words); }
uint64_t amos_typed_turbo_scene_16_draw(const uint32_t* words) { return typed_library_call<&turbo_scene_16_draw, 6, 0>(words); }
uint64_t amos_typed_turbo_scene_16_left(const uint32_t* words) { return typed_library_call<&turbo_scene_16_left, 2, 0>(words); }
uint64_t amos_typed_turbo_scene_16_limit(const uint32_t* words) { return typed_library_call<&turbo_scene_16_limit, 1, 0>(words); }
uint64_t amos_typed_turbo_scene_16_restore(const uint32_t* words) { return typed_library_call<&turbo_scene_16_restore, 1, 0>(words); }
uint64_t amos_typed_turbo_scene_16_right(const uint32_t* words) { return typed_library_call<&turbo_scene_16_right, 2, 0>(words); }
uint64_t amos_typed_turbo_scene_16_top(const uint32_t* words) { return typed_library_call<&turbo_scene_16_top, 2, 0>(words); }
uint64_t amos_typed_turbo_scene_16_view(const uint32_t* words) { return typed_library_call<&turbo_scene_16_view, 5, 0>(words); }
uint64_t amos_typed_turbo_scene_32_bottom(const uint32_t* words) { return typed_library_call<&turbo_scene_32_bottom, 2, 0>(words); }
uint64_t amos_typed_turbo_scene_32_change(const uint32_t* words) { return typed_library_call<&turbo_scene_32_change, 3, 0>(words); }
uint64_t amos_typed_turbo_scene_32_check(const uint32_t* words) { return typed_library_call<&turbo_scene_32_check, 2, 4>(words); }
uint64_t amos_typed_turbo_scene_32_do(const uint32_t* words) { return typed_library_call<&turbo_scene_32_do, 2, 0>(words); }
uint64_t amos_typed_turbo_scene_32_draw(const uint32_t* words) { return typed_library_call<&turbo_scene_32_draw, 6, 0>(words); }
uint64_t amos_typed_turbo_scene_32_left(const uint32_t* words) { return typed_library_call<&turbo_scene_32_left, 2, 0>(words); }
uint64_t amos_typed_turbo_scene_32_right(const uint32_t* words) { return typed_library_call<&turbo_scene_32_right, 2, 0>(words); }
uint64_t amos_typed_turbo_scene_32_top(const uint32_t* words) { return typed_library_call<&turbo_scene_32_top, 2, 0>(words); }
uint64_t amos_typed_turbo_scene_32_view(const uint32_t* words) { return typed_library_call<&turbo_scene_32_view, 5, 0>(words); }
uint64_t amos_typed_turbo_scene_bank(const uint32_t* words) { return typed_library_call<&turbo_scene_bank, 1, 0>(words); }
uint64_t amos_typed_turbo_scene_change(const uint32_t* words) { return typed_library_call<&turbo_scene_change, 3, 0>(words); }
uint64_t amos_typed_turbo_scene_check(const uint32_t* words) { return typed_library_call<&turbo_scene_check, 2, 4>(words); }
uint64_t amos_typed_turbo_scene_convert(const uint32_t* words) { return typed_library_call<&turbo_scene_convert, 2, 0>(words); }
uint64_t amos_typed_turbo_scene_copy(const uint32_t* words) { return typed_library_call<&turbo_scene_copy, 8, 0>(words); }
uint64_t amos_typed_turbo_scene_fill(const uint32_t* words) { return typed_library_call<&turbo_scene_fill, 6, 0>(words); }
uint64_t amos_typed_turbo_scene_icon_bank(const uint32_t* words) { return typed_library_call<&turbo_scene_icon_bank, 1, 0>(words); }
uint64_t amos_typed_turbo_scene_load(const uint32_t* words) { return typed_library_call<&turbo_scene_load, 2, 0>(words); }
uint64_t amos_typed_turbo_scene_mask_palette(const uint32_t* words) { return typed_library_call<&turbo_scene_mask_palette, 1, 0>(words); }
uint64_t amos_typed_turbo_scene_palette(const uint32_t* words) { return typed_library_call<&turbo_scene_palette, 1, 0>(words); }
uint64_t amos_typed_turbo_scene_replace(const uint32_t* words) { return typed_library_call<&turbo_scene_replace, 7, 0>(words); }
uint64_t amos_typed_turbo_scene_scan_x(const uint32_t* words) { return typed_library_call<&turbo_scene_scan_x, 4, 4>(words); }
uint64_t amos_typed_turbo_scene_scan_y(const uint32_t* words) { return typed_library_call<&turbo_scene_scan_y, 4, 4>(words); }
uint64_t amos_typed_turbo_scene_x(const uint32_t* words) { return typed_library_call<&turbo_scene_x, 0, 4>(words); }
uint64_t amos_typed_turbo_scene_y(const uint32_t* words) { return typed_library_call<&turbo_scene_y, 0, 4>(words); }
}
}
