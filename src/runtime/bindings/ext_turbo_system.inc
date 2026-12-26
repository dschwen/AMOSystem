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
uint64_t amos_typed_turbo_chip_largest(const uint32_t* words) { return typed_library_call<&turbo_chip_largest, 0, 4>(words); }
uint64_t amos_typed_turbo_cpu_info(const uint32_t* words) { return typed_library_call<&turbo_cpu_info, 0, 4>(words); }
uint64_t amos_typed_turbo_debug(const uint32_t* words) { return typed_library_call<&turbo_debug, 0, 0>(words); }
uint64_t amos_typed_turbo_fast_largest(const uint32_t* words) { return typed_library_call<&turbo_fast_largest, 0, 4>(words); }
uint64_t amos_typed_turbo_is_raw_key(const uint32_t* words) { return typed_library_call<&turbo_is_raw_key, 0, 4>(words); }
uint64_t amos_typed_turbo_math_info(const uint32_t* words) { return typed_library_call<&turbo_math_info, 0, 4>(words); }
uint64_t amos_typed_turbo_multi_bl_ended(const uint32_t* words) { return typed_library_call<&turbo_multi_bl_ended, 0, 4>(words); }
uint64_t amos_typed_turbo_multi_bl_error(const uint32_t* words) { return typed_library_call<&turbo_multi_bl_error, 0, 0>(words); }
uint64_t amos_typed_turbo_multi_bload(const uint32_t* words) { return typed_library_call<&turbo_multi_bload, 3, 0>(words); }
uint64_t amos_typed_turbo_parse_s(const uint32_t* words) { return typed_library_call<&turbo_parse_s, 4, 4>(words); }
uint64_t amos_typed_turbo_raw_key(const uint32_t* words) { return typed_library_call<&turbo_raw_key, 1, 4>(words); }
uint64_t amos_typed_turbo_workbench_open(const uint32_t* words) { return typed_library_call<&turbo_workbench_open, 0, 0>(words); }
}
}
