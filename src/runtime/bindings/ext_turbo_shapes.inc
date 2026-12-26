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
uint64_t amos_typed_turbo_check(const uint32_t* words) { return typed_library_call<&turbo_check, 4, 4>(words); }
uint64_t amos_typed_turbo_check_erase(const uint32_t* words) { return typed_library_call<&turbo_check_erase, 0, 0>(words); }
uint64_t amos_typed_turbo_define_attr(const uint32_t* words) { return typed_library_call<&turbo_define_attr, 4, 0>(words); }
uint64_t amos_typed_turbo_define_draw(const uint32_t* words) { return typed_library_call<&turbo_define_draw, 4, 0>(words); }
uint64_t amos_typed_turbo_define_move(const uint32_t* words) { return typed_library_call<&turbo_define_move, 4, 0>(words); }
uint64_t amos_typed_turbo_define_star(const uint32_t* words) { return typed_library_call<&turbo_define_star, 5, 0>(words); }
uint64_t amos_typed_turbo_define_stop(const uint32_t* words) { return typed_library_call<&turbo_define_stop, 2, 0>(words); }
uint64_t amos_typed_turbo_display_stars(const uint32_t* words) { return typed_library_call<&turbo_display_stars, 0, 0>(words); }
uint64_t amos_typed_turbo_eye_3d(const uint32_t* words) { return typed_library_call<&turbo_eye_3d, 2, 0>(words); }
uint64_t amos_typed_turbo_f_circle(const uint32_t* words) { return typed_library_call<&turbo_f_circle, 4, 0>(words); }
uint64_t amos_typed_turbo_f_draw_2(const uint32_t* words) { return typed_library_call<&turbo_f_draw_2, 2, 0>(words); }
uint64_t amos_typed_turbo_f_draw_4(const uint32_t* words) { return typed_library_call<&turbo_f_draw_4, 4, 0>(words); }
uint64_t amos_typed_turbo_hit_bob_check(const uint32_t* words) { return typed_library_call<&turbo_hit_bob_check, 5, 4>(words); }
uint64_t amos_typed_turbo_hit_bob_zone(const uint32_t* words) { return typed_library_call<&turbo_hit_bob_zone, 3, 4>(words); }
uint64_t amos_typed_turbo_hit_spr_check(const uint32_t* words) { return typed_library_call<&turbo_hit_spr_check, 5, 4>(words); }
uint64_t amos_typed_turbo_hit_spr_zone(const uint32_t* words) { return typed_library_call<&turbo_hit_spr_zone, 3, 4>(words); }
uint64_t amos_typed_turbo_line_3d(const uint32_t* words) { return typed_library_call<&turbo_line_3d, 6, 0>(words); }
uint64_t amos_typed_turbo_object_draw(const uint32_t* words) { return typed_library_call<&turbo_object_draw, 1, 0>(words); }
uint64_t amos_typed_turbo_object_erase(const uint32_t* words) { return typed_library_call<&turbo_object_erase, 1, 0>(words); }
uint64_t amos_typed_turbo_object_limit(const uint32_t* words) { return typed_library_call<&turbo_object_limit, 1, 0>(words); }
uint64_t amos_typed_turbo_object_load(const uint32_t* words) { return typed_library_call<&turbo_object_load, 2, 0>(words); }
uint64_t amos_typed_turbo_object_mag_draw(const uint32_t* words) { return typed_library_call<&turbo_object_mag_draw, 2, 0>(words); }
uint64_t amos_typed_turbo_object_save(const uint32_t* words) { return typed_library_call<&turbo_object_save, 3, 0>(words); }
uint64_t amos_typed_turbo_r_bar(const uint32_t* words) { return typed_library_call<&turbo_r_bar, 2, 0>(words); }
uint64_t amos_typed_turbo_r_box(const uint32_t* words) { return typed_library_call<&turbo_r_box, 2, 0>(words); }
uint64_t amos_typed_turbo_r_draw(const uint32_t* words) { return typed_library_call<&turbo_r_draw, 2, 0>(words); }
uint64_t amos_typed_turbo_r_home(const uint32_t* words) { return typed_library_call<&turbo_r_home, 2, 0>(words); }
uint64_t amos_typed_turbo_r_move(const uint32_t* words) { return typed_library_call<&turbo_r_move, 2, 0>(words); }
uint64_t amos_typed_turbo_r_object_draw(const uint32_t* words) { return typed_library_call<&turbo_r_object_draw, 3, 0>(words); }
uint64_t amos_typed_turbo_r_object_mag_draw(const uint32_t* words) { return typed_library_call<&turbo_r_object_mag_draw, 4, 0>(words); }
uint64_t amos_typed_turbo_reserve_check(const uint32_t* words) { return typed_library_call<&turbo_reserve_check, 1, 0>(words); }
uint64_t amos_typed_turbo_reserve_object(const uint32_t* words) { return typed_library_call<&turbo_reserve_object, 2, 0>(words); }
uint64_t amos_typed_turbo_reserve_stars(const uint32_t* words) { return typed_library_call<&turbo_reserve_stars, 1, 0>(words); }
uint64_t amos_typed_turbo_reset_check(const uint32_t* words) { return typed_library_call<&turbo_reset_check, 1, 0>(words); }
uint64_t amos_typed_turbo_set_check(const uint32_t* words) { return typed_library_call<&turbo_set_check, 5, 0>(words); }
uint64_t amos_typed_turbo_stars_clip(const uint32_t* words) { return typed_library_call<&turbo_stars_clip, 4, 0>(words); }
uint64_t amos_typed_turbo_stars_compute(const uint32_t* words) { return typed_library_call<&turbo_stars_compute, 2, 0>(words); }
uint64_t amos_typed_turbo_stars_draw(const uint32_t* words) { return typed_library_call<&turbo_stars_draw, 0, 0>(words); }
uint64_t amos_typed_turbo_stars_erase(const uint32_t* words) { return typed_library_call<&turbo_stars_erase, 0, 0>(words); }
uint64_t amos_typed_turbo_stars_int_off(const uint32_t* words) { return typed_library_call<&turbo_stars_int_off, 0, 0>(words); }
uint64_t amos_typed_turbo_stars_int_on(const uint32_t* words) { return typed_library_call<&turbo_stars_int_on, 1, 0>(words); }
uint64_t amos_typed_turbo_stars_speed(const uint32_t* words) { return typed_library_call<&turbo_stars_speed, 4, 0>(words); }
}
}
