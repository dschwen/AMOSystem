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
uint64_t amos_typed_turbo_blit_clear(const uint32_t* words) { return typed_library_call<&turbo_blit_clear, 1, 0>(words); }
uint64_t amos_typed_turbo_blit_erase(const uint32_t* words) { return typed_library_call<&turbo_blit_erase, 1, 0>(words); }
uint64_t amos_typed_turbo_blit_int_change(const uint32_t* words) { return typed_library_call<&turbo_blit_int_change, 2, 0>(words); }
uint64_t amos_typed_turbo_blit_int_off(const uint32_t* words) { return typed_library_call<&turbo_blit_int_off, 0, 0>(words); }
uint64_t amos_typed_turbo_blit_int_on(const uint32_t* words) { return typed_library_call<&turbo_blit_int_on, 2, 0>(words); }
uint64_t amos_typed_turbo_blit_int_wait(const uint32_t* words) { return typed_library_call<&turbo_blit_int_wait, 1, 0>(words); }
uint64_t amos_typed_turbo_blit_left(const uint32_t* words) { return typed_library_call<&turbo_blit_left, 6, 0>(words); }
uint64_t amos_typed_turbo_blit_speed(const uint32_t* words) { return typed_library_call<&turbo_blit_speed, 2, 0>(words); }
uint64_t amos_typed_turbo_blit_store_left(const uint32_t* words) { return typed_library_call<&turbo_blit_store_left, 7, 0>(words); }
uint64_t amos_typed_turbo_blit_store_up(const uint32_t* words) { return typed_library_call<&turbo_blit_store_up, 7, 0>(words); }
uint64_t amos_typed_turbo_blit_up(const uint32_t* words) { return typed_library_call<&turbo_blit_up, 6, 0>(words); }
uint64_t amos_typed_turbo_multi_blit(const uint32_t* words) { return typed_library_call<&turbo_multi_blit, 2, 0>(words); }
uint64_t amos_typed_turbo_plane_offset(const uint32_t* words) { return typed_library_call<&turbo_plane_offset, 4, 0>(words); }
uint64_t amos_typed_turbo_plane_shift_down(const uint32_t* words) { return typed_library_call<&turbo_plane_shift_down, 3, 0>(words); }
uint64_t amos_typed_turbo_plane_shift_up(const uint32_t* words) { return typed_library_call<&turbo_plane_shift_up, 3, 0>(words); }
uint64_t amos_typed_turbo_plane_swap(const uint32_t* words) { return typed_library_call<&turbo_plane_swap, 3, 0>(words); }
uint64_t amos_typed_turbo_plane_update(const uint32_t* words) { return typed_library_call<&turbo_plane_update, 1, 0>(words); }
}
}
