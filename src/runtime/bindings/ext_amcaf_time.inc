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
uint64_t amos_typed_amcaf_cd_date_s(const uint32_t* words) { return typed_library_call<&amcaf_cd_date_s, 1, 4>(words); }
uint64_t amos_typed_amcaf_cd_day(const uint32_t* words) { return typed_library_call<&amcaf_cd_day, 1, 4>(words); }
uint64_t amos_typed_amcaf_cd_month(const uint32_t* words) { return typed_library_call<&amcaf_cd_month, 1, 4>(words); }
uint64_t amos_typed_amcaf_cd_string(const uint32_t* words) { return typed_library_call<&amcaf_cd_string, 1, 4>(words); }
uint64_t amos_typed_amcaf_cd_weekday(const uint32_t* words) { return typed_library_call<&amcaf_cd_weekday, 1, 4>(words); }
uint64_t amos_typed_amcaf_cd_year(const uint32_t* words) { return typed_library_call<&amcaf_cd_year, 1, 4>(words); }
uint64_t amos_typed_amcaf_ct_hour(const uint32_t* words) { return typed_library_call<&amcaf_ct_hour, 1, 4>(words); }
uint64_t amos_typed_amcaf_ct_minute(const uint32_t* words) { return typed_library_call<&amcaf_ct_minute, 1, 4>(words); }
uint64_t amos_typed_amcaf_ct_second(const uint32_t* words) { return typed_library_call<&amcaf_ct_second, 1, 4>(words); }
uint64_t amos_typed_amcaf_ct_string(const uint32_t* words) { return typed_library_call<&amcaf_ct_string, 1, 4>(words); }
uint64_t amos_typed_amcaf_ct_tick(const uint32_t* words) { return typed_library_call<&amcaf_ct_tick, 1, 4>(words); }
uint64_t amos_typed_amcaf_ct_time_s(const uint32_t* words) { return typed_library_call<&amcaf_ct_time_s, 1, 4>(words); }
uint64_t amos_typed_amcaf_current_date(const uint32_t* words) { return typed_library_call<&amcaf_current_date, 0, 4>(words); }
uint64_t amos_typed_amcaf_current_time(const uint32_t* words) { return typed_library_call<&amcaf_current_time, 0, 4>(words); }
}
}
