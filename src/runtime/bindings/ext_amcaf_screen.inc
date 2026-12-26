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
uint64_t amos_typed_amcaf_alloc_code_bank(const uint32_t* words) { return typed_library_call<&amcaf_alloc_code_bank, 2, 0>(words); }
uint64_t amos_typed_amcaf_alloc_trans_map(const uint32_t* words) { return typed_library_call<&amcaf_alloc_trans_map, 3, 0>(words); }
uint64_t amos_typed_amcaf_alloc_trans_source(const uint32_t* words) { return typed_library_call<&amcaf_alloc_trans_source, 1, 0>(words); }
uint64_t amos_typed_amcaf_bcircle(const uint32_t* words) { return typed_library_call<&amcaf_bcircle, 4, 0>(words); }
uint64_t amos_typed_amcaf_bzoom(const uint32_t* words) { return typed_library_call<&amcaf_bzoom, 9, 0>(words); }
uint64_t amos_typed_amcaf_c2p_convert(const uint32_t* words) { return typed_library_call<&amcaf_c2p_convert, 6, 0>(words); }
uint64_t amos_typed_amcaf_c2p_fire(const uint32_t* words) { return typed_library_call<&amcaf_c2p_fire, 5, 0>(words); }
uint64_t amos_typed_amcaf_c2p_shift(const uint32_t* words) { return typed_library_call<&amcaf_c2p_shift, 5, 0>(words); }
uint64_t amos_typed_amcaf_exchange_bob(const uint32_t* words) { return typed_library_call<&amcaf_exchange_bob, 2, 0>(words); }
uint64_t amos_typed_amcaf_exchange_icon(const uint32_t* words) { return typed_library_call<&amcaf_exchange_icon, 2, 0>(words); }
uint64_t amos_typed_amcaf_fcircle(const uint32_t* words) { return typed_library_call<&amcaf_fcircle, 3, 0>(words); }
uint64_t amos_typed_amcaf_fellipse(const uint32_t* words) { return typed_library_call<&amcaf_fellipse, 4, 0>(words); }
uint64_t amos_typed_amcaf_mask_copy_10(const uint32_t* words) { return typed_library_call<&amcaf_mask_copy_10, 10, 0>(words); }
uint64_t amos_typed_amcaf_mask_copy_3(const uint32_t* words) { return typed_library_call<&amcaf_mask_copy_3, 3, 0>(words); }
uint64_t amos_typed_amcaf_mask_copy_9(const uint32_t* words) { return typed_library_call<&amcaf_mask_copy_9, 9, 0>(words); }
uint64_t amos_typed_amcaf_pal_get(const uint32_t* words) { return typed_library_call<&amcaf_pal_get, 2, 4>(words); }
uint64_t amos_typed_amcaf_pal_get_screen(const uint32_t* words) { return typed_library_call<&amcaf_pal_get_screen, 2, 0>(words); }
uint64_t amos_typed_amcaf_pal_set(const uint32_t* words) { return typed_library_call<&amcaf_pal_set, 3, 0>(words); }
uint64_t amos_typed_amcaf_pal_set_screen(const uint32_t* words) { return typed_library_call<&amcaf_pal_set_screen, 2, 0>(words); }
uint64_t amos_typed_amcaf_pal_spread(const uint32_t* words) { return typed_library_call<&amcaf_pal_spread, 4, 0>(words); }
uint64_t amos_typed_amcaf_paste_ptile(const uint32_t* words) { return typed_library_call<&amcaf_paste_ptile, 3, 0>(words); }
uint64_t amos_typed_amcaf_ptile_bank(const uint32_t* words) { return typed_library_call<&amcaf_ptile_bank, 1, 0>(words); }
uint64_t amos_typed_amcaf_scrn_bitmap(const uint32_t* words) { return typed_library_call<&amcaf_scrn_bitmap, 0, 4>(words); }
uint64_t amos_typed_amcaf_scrn_layer(const uint32_t* words) { return typed_library_call<&amcaf_scrn_layer, 0, 4>(words); }
uint64_t amos_typed_amcaf_scrn_layerinfo(const uint32_t* words) { return typed_library_call<&amcaf_scrn_layerinfo, 0, 4>(words); }
uint64_t amos_typed_amcaf_scrn_rastport(const uint32_t* words) { return typed_library_call<&amcaf_scrn_rastport, 0, 4>(words); }
uint64_t amos_typed_amcaf_scrn_region(const uint32_t* words) { return typed_library_call<&amcaf_scrn_region, 0, 4>(words); }
uint64_t amos_typed_amcaf_set_trans_map(const uint32_t* words) { return typed_library_call<&amcaf_set_trans_map, 3, 0>(words); }
uint64_t amos_typed_amcaf_set_trans_source(const uint32_t* words) { return typed_library_call<&amcaf_set_trans_source, 1, 0>(words); }
uint64_t amos_typed_amcaf_trans_screen_runtime(const uint32_t* words) { return typed_library_call<&amcaf_trans_screen_runtime, 4, 0>(words); }
uint64_t amos_typed_amcaf_trans_screen_static(const uint32_t* words) { return typed_library_call<&amcaf_trans_screen_static, 4, 0>(words); }
uint64_t amos_typed_amcaf_turbo_text_3(const uint32_t* words) { return typed_library_call<&amcaf_turbo_text_3, 3, 0>(words); }
uint64_t amos_typed_amcaf_turbo_text_4(const uint32_t* words) { return typed_library_call<&amcaf_turbo_text_4, 4, 0>(words); }
uint64_t amos_typed_amcaf_turbo_text_5(const uint32_t* words) { return typed_library_call<&amcaf_turbo_text_5, 5, 0>(words); }
}
}
