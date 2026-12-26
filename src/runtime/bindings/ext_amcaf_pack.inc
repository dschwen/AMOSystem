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
uint64_t amos_typed_amcaf_imploder_load(const uint32_t* words) { return typed_library_call<&amcaf_imploder_load, 2, 0>(words); }
uint64_t amos_typed_amcaf_imploder_unpack(const uint32_t* words) { return typed_library_call<&amcaf_imploder_unpack, 2, 0>(words); }
uint64_t amos_typed_amcaf_ppfromdisk(const uint32_t* words) { return typed_library_call<&amcaf_ppfromdisk, 2, 0>(words); }
uint64_t amos_typed_amcaf_pptodisk_2(const uint32_t* words) { return typed_library_call<&amcaf_pptodisk_2, 2, 0>(words); }
uint64_t amos_typed_amcaf_pptodisk_3(const uint32_t* words) { return typed_library_call<&amcaf_pptodisk_3, 3, 0>(words); }
uint64_t amos_typed_amcaf_ppunpack(const uint32_t* words) { return typed_library_call<&amcaf_ppunpack, 2, 0>(words); }
uint64_t amos_typed_amcaf_rnc_unpack(const uint32_t* words) { return typed_library_call<&amcaf_rnc_unpack, 2, 0>(words); }
}
}
