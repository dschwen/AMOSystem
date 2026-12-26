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
uint64_t amos_typed_turbo_build_static_block(const uint32_t* words) { return typed_library_call<&turbo_build_static_block, 0, 0>(words); }
uint64_t amos_typed_turbo_f_16_icon(const uint32_t* words) { return typed_library_call<&turbo_f_16_icon, 3, 0>(words); }
uint64_t amos_typed_turbo_f_16proc_icon(const uint32_t* words) { return typed_library_call<&turbo_f_16proc_icon, 3, 0>(words); }
uint64_t amos_typed_turbo_f_32_icon(const uint32_t* words) { return typed_library_call<&turbo_f_32_icon, 3, 0>(words); }
uint64_t amos_typed_turbo_f_32proc_icon(const uint32_t* words) { return typed_library_call<&turbo_f_32proc_icon, 3, 0>(words); }
uint64_t amos_typed_turbo_f_paste_icon(const uint32_t* words) { return typed_library_call<&turbo_f_paste_icon, 3, 0>(words); }
uint64_t amos_typed_turbo_f_put_block(const uint32_t* words) { return typed_library_call<&turbo_f_put_block, 3, 0>(words); }
uint64_t amos_typed_turbo_f_put_static_block(const uint32_t* words) { return typed_library_call<&turbo_f_put_static_block, 3, 0>(words); }
uint64_t amos_typed_turbo_icon_check(const uint32_t* words) { return typed_library_call<&turbo_icon_check, 1, 4>(words); }
uint64_t amos_typed_turbo_planes_icon(const uint32_t* words) { return typed_library_call<&turbo_planes_icon, 1, 4>(words); }
uint64_t amos_typed_turbo_reserve_static_block(const uint32_t* words) { return typed_library_call<&turbo_reserve_static_block, 1, 0>(words); }
uint64_t amos_typed_turbo_static_block_erase(const uint32_t* words) { return typed_library_call<&turbo_static_block_erase, 0, 0>(words); }
uint64_t amos_typed_turbo_x_icon(const uint32_t* words) { return typed_library_call<&turbo_x_icon, 1, 4>(words); }
uint64_t amos_typed_turbo_y_icon(const uint32_t* words) { return typed_library_call<&turbo_y_icon, 1, 4>(words); }
}
}
