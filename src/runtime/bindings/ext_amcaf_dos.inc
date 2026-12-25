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
uint64_t amos_typed_amcaf_disk_state(const uint32_t* words) { return typed_library_call<&amcaf_disk_state, 1, 4>(words); }
uint64_t amos_typed_amcaf_dload(const uint32_t* words) { return typed_library_call<&amcaf_dload, 2, 0>(words); }
uint64_t amos_typed_amcaf_dos_hash(const uint32_t* words) { return typed_library_call<&amcaf_dos_hash, 1, 4>(words); }
uint64_t amos_typed_amcaf_examine_dir(const uint32_t* words) { return typed_library_call<&amcaf_examine_dir, 1, 0>(words); }
uint64_t amos_typed_amcaf_examine_next_s(const uint32_t* words) { return typed_library_call<&amcaf_examine_next_s, 0, 4>(words); }
uint64_t amos_typed_amcaf_examine_object(const uint32_t* words) { return typed_library_call<&amcaf_examine_object, 1, 0>(words); }
uint64_t amos_typed_amcaf_examine_stop(const uint32_t* words) { return typed_library_call<&amcaf_examine_stop, 0, 0>(words); }
uint64_t amos_typed_amcaf_extpath_s(const uint32_t* words) { return typed_library_call<&amcaf_extpath_s, 1, 4>(words); }
uint64_t amos_typed_amcaf_filename_s(const uint32_t* words) { return typed_library_call<&amcaf_filename_s, 1, 4>(words); }
uint64_t amos_typed_amcaf_io_error(const uint32_t* words) { return typed_library_call<&amcaf_io_error, 0, 4>(words); }
uint64_t amos_typed_amcaf_object_blocks_0(const uint32_t* words) { return typed_library_call<&amcaf_object_blocks_0, 0, 4>(words); }
uint64_t amos_typed_amcaf_object_blocks_1(const uint32_t* words) { return typed_library_call<&amcaf_object_blocks_1, 1, 4>(words); }
uint64_t amos_typed_amcaf_object_comment_s_0(const uint32_t* words) { return typed_library_call<&amcaf_object_comment_s_0, 0, 4>(words); }
uint64_t amos_typed_amcaf_object_comment_s_1(const uint32_t* words) { return typed_library_call<&amcaf_object_comment_s_1, 1, 4>(words); }
uint64_t amos_typed_amcaf_object_date_0(const uint32_t* words) { return typed_library_call<&amcaf_object_date_0, 0, 4>(words); }
uint64_t amos_typed_amcaf_object_date_1(const uint32_t* words) { return typed_library_call<&amcaf_object_date_1, 1, 4>(words); }
uint64_t amos_typed_amcaf_object_name_s_0(const uint32_t* words) { return typed_library_call<&amcaf_object_name_s_0, 0, 4>(words); }
uint64_t amos_typed_amcaf_object_name_s_1(const uint32_t* words) { return typed_library_call<&amcaf_object_name_s_1, 1, 4>(words); }
uint64_t amos_typed_amcaf_object_protection_0(const uint32_t* words) { return typed_library_call<&amcaf_object_protection_0, 0, 4>(words); }
uint64_t amos_typed_amcaf_object_protection_1(const uint32_t* words) { return typed_library_call<&amcaf_object_protection_1, 1, 4>(words); }
uint64_t amos_typed_amcaf_object_protection_s(const uint32_t* words) { return typed_library_call<&amcaf_object_protection_s, 1, 4>(words); }
uint64_t amos_typed_amcaf_object_size_0(const uint32_t* words) { return typed_library_call<&amcaf_object_size_0, 0, 4>(words); }
uint64_t amos_typed_amcaf_object_size_1(const uint32_t* words) { return typed_library_call<&amcaf_object_size_1, 1, 4>(words); }
uint64_t amos_typed_amcaf_object_time_0(const uint32_t* words) { return typed_library_call<&amcaf_object_time_0, 0, 4>(words); }
uint64_t amos_typed_amcaf_object_time_1(const uint32_t* words) { return typed_library_call<&amcaf_object_time_1, 1, 4>(words); }
uint64_t amos_typed_amcaf_object_type_0(const uint32_t* words) { return typed_library_call<&amcaf_object_type_0, 0, 4>(words); }
uint64_t amos_typed_amcaf_object_type_1(const uint32_t* words) { return typed_library_call<&amcaf_object_type_1, 1, 4>(words); }
uint64_t amos_typed_amcaf_path_s(const uint32_t* words) { return typed_library_call<&amcaf_path_s, 1, 4>(words); }
uint64_t amos_typed_amcaf_pattern_match(const uint32_t* words) { return typed_library_call<&amcaf_pattern_match, 2, 4>(words); }
uint64_t amos_typed_amcaf_protect_object(const uint32_t* words) { return typed_library_call<&amcaf_protect_object, 2, 0>(words); }
uint64_t amos_typed_amcaf_set_object_comment(const uint32_t* words) { return typed_library_call<&amcaf_set_object_comment, 2, 0>(words); }
uint64_t amos_typed_amcaf_set_object_date(const uint32_t* words) { return typed_library_call<&amcaf_set_object_date, 3, 0>(words); }
uint64_t amos_typed_amcaf_wload(const uint32_t* words) { return typed_library_call<&amcaf_wload, 2, 0>(words); }
uint64_t amos_typed_amcaf_wsave(const uint32_t* words) { return typed_library_call<&amcaf_wsave, 2, 0>(words); }
}
}
