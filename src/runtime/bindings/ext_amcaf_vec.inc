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
uint64_t amos_typed_amcaf_vec_rot_angles(const uint32_t* words) { return typed_library_call<&amcaf_vec_rot_angles, 3, 0>(words); }
uint64_t amos_typed_amcaf_vec_rot_pos(const uint32_t* words) { return typed_library_call<&amcaf_vec_rot_pos, 3, 0>(words); }
uint64_t amos_typed_amcaf_vec_rot_precalc(const uint32_t* words) { return typed_library_call<&amcaf_vec_rot_precalc, 0, 0>(words); }
uint64_t amos_typed_amcaf_vec_rot_x_0(const uint32_t* words) { return typed_library_call<&amcaf_vec_rot_x_0, 0, 4>(words); }
uint64_t amos_typed_amcaf_vec_rot_x_3(const uint32_t* words) { return typed_library_call<&amcaf_vec_rot_x_3, 3, 4>(words); }
uint64_t amos_typed_amcaf_vec_rot_y_0(const uint32_t* words) { return typed_library_call<&amcaf_vec_rot_y_0, 0, 4>(words); }
uint64_t amos_typed_amcaf_vec_rot_y_3(const uint32_t* words) { return typed_library_call<&amcaf_vec_rot_y_3, 3, 4>(words); }
uint64_t amos_typed_amcaf_vec_rot_z_0(const uint32_t* words) { return typed_library_call<&amcaf_vec_rot_z_0, 0, 4>(words); }
uint64_t amos_typed_amcaf_vec_rot_z_3(const uint32_t* words) { return typed_library_call<&amcaf_vec_rot_z_3, 3, 4>(words); }
}
}
