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
uint64_t amos_typed_amcaf_coords_bank_1(const uint32_t* words) { return typed_library_call<&amcaf_coords_bank_1, 1, 0>(words); }
uint64_t amos_typed_amcaf_coords_bank_2(const uint32_t* words) { return typed_library_call<&amcaf_coords_bank_2, 2, 0>(words); }
uint64_t amos_typed_amcaf_coords_read(const uint32_t* words) { return typed_library_call<&amcaf_coords_read, 8, 0>(words); }
uint64_t amos_typed_amcaf_count_pixels(const uint32_t* words) { return typed_library_call<&amcaf_count_pixels, 6, 4>(words); }
uint64_t amos_typed_amcaf_splinters_active(const uint32_t* words) { return typed_library_call<&amcaf_splinters_active, 0, 4>(words); }
uint64_t amos_typed_amcaf_splinters_back(const uint32_t* words) { return typed_library_call<&amcaf_splinters_back, 0, 0>(words); }
uint64_t amos_typed_amcaf_splinters_bank(const uint32_t* words) { return typed_library_call<&amcaf_splinters_bank, 2, 0>(words); }
uint64_t amos_typed_amcaf_splinters_colour(const uint32_t* words) { return typed_library_call<&amcaf_splinters_colour, 2, 0>(words); }
uint64_t amos_typed_amcaf_splinters_double_del(const uint32_t* words) { return typed_library_call<&amcaf_splinters_double_del, 0, 0>(words); }
uint64_t amos_typed_amcaf_splinters_double_do(const uint32_t* words) { return typed_library_call<&amcaf_splinters_double_do, 0, 0>(words); }
uint64_t amos_typed_amcaf_splinters_draw(const uint32_t* words) { return typed_library_call<&amcaf_splinters_draw, 0, 0>(words); }
uint64_t amos_typed_amcaf_splinters_fuel(const uint32_t* words) { return typed_library_call<&amcaf_splinters_fuel, 1, 0>(words); }
uint64_t amos_typed_amcaf_splinters_gravity(const uint32_t* words) { return typed_library_call<&amcaf_splinters_gravity, 2, 0>(words); }
uint64_t amos_typed_amcaf_splinters_init(const uint32_t* words) { return typed_library_call<&amcaf_splinters_init, 0, 0>(words); }
uint64_t amos_typed_amcaf_splinters_limit_0(const uint32_t* words) { return typed_library_call<&amcaf_splinters_limit_0, 0, 0>(words); }
uint64_t amos_typed_amcaf_splinters_limit_4(const uint32_t* words) { return typed_library_call<&amcaf_splinters_limit_4, 4, 0>(words); }
uint64_t amos_typed_amcaf_splinters_max(const uint32_t* words) { return typed_library_call<&amcaf_splinters_max, 1, 0>(words); }
uint64_t amos_typed_amcaf_splinters_move(const uint32_t* words) { return typed_library_call<&amcaf_splinters_move, 0, 0>(words); }
uint64_t amos_typed_amcaf_splinters_single_del(const uint32_t* words) { return typed_library_call<&amcaf_splinters_single_del, 0, 0>(words); }
uint64_t amos_typed_amcaf_splinters_single_do(const uint32_t* words) { return typed_library_call<&amcaf_splinters_single_do, 0, 0>(words); }
uint64_t amos_typed_amcaf_td_stars_accelerate_off(const uint32_t* words) { return typed_library_call<&amcaf_td_stars_accelerate_off, 0, 0>(words); }
uint64_t amos_typed_amcaf_td_stars_accelerate_on(const uint32_t* words) { return typed_library_call<&amcaf_td_stars_accelerate_on, 0, 0>(words); }
uint64_t amos_typed_amcaf_td_stars_bank(const uint32_t* words) { return typed_library_call<&amcaf_td_stars_bank, 2, 0>(words); }
uint64_t amos_typed_amcaf_td_stars_double_del(const uint32_t* words) { return typed_library_call<&amcaf_td_stars_double_del, 0, 0>(words); }
uint64_t amos_typed_amcaf_td_stars_double_do(const uint32_t* words) { return typed_library_call<&amcaf_td_stars_double_do, 0, 0>(words); }
uint64_t amos_typed_amcaf_td_stars_draw(const uint32_t* words) { return typed_library_call<&amcaf_td_stars_draw, 0, 0>(words); }
uint64_t amos_typed_amcaf_td_stars_gravity(const uint32_t* words) { return typed_library_call<&amcaf_td_stars_gravity, 2, 0>(words); }
uint64_t amos_typed_amcaf_td_stars_init(const uint32_t* words) { return typed_library_call<&amcaf_td_stars_init, 0, 0>(words); }
uint64_t amos_typed_amcaf_td_stars_limit_0(const uint32_t* words) { return typed_library_call<&amcaf_td_stars_limit_0, 0, 0>(words); }
uint64_t amos_typed_amcaf_td_stars_limit_4(const uint32_t* words) { return typed_library_call<&amcaf_td_stars_limit_4, 4, 0>(words); }
uint64_t amos_typed_amcaf_td_stars_move_0(const uint32_t* words) { return typed_library_call<&amcaf_td_stars_move_0, 0, 0>(words); }
uint64_t amos_typed_amcaf_td_stars_move_1(const uint32_t* words) { return typed_library_call<&amcaf_td_stars_move_1, 1, 0>(words); }
uint64_t amos_typed_amcaf_td_stars_origin(const uint32_t* words) { return typed_library_call<&amcaf_td_stars_origin, 2, 0>(words); }
uint64_t amos_typed_amcaf_td_stars_planes(const uint32_t* words) { return typed_library_call<&amcaf_td_stars_planes, 2, 0>(words); }
uint64_t amos_typed_amcaf_td_stars_single_del(const uint32_t* words) { return typed_library_call<&amcaf_td_stars_single_del, 0, 0>(words); }
uint64_t amos_typed_amcaf_td_stars_single_do(const uint32_t* words) { return typed_library_call<&amcaf_td_stars_single_do, 0, 0>(words); }
}
}
