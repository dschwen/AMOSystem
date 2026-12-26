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
uint64_t amos_typed_amcaf_aga_detect(const uint32_t* words) { return typed_library_call<&amcaf_aga_detect, 0, 4>(words); }
uint64_t amos_typed_amcaf_amos_cli(const uint32_t* words) { return typed_library_call<&amcaf_amos_cli, 0, 4>(words); }
uint64_t amos_typed_amcaf_amos_task(const uint32_t* words) { return typed_library_call<&amcaf_amos_task, 0, 4>(words); }
uint64_t amos_typed_amcaf_audio_free(const uint32_t* words) { return typed_library_call<&amcaf_audio_free, 0, 0>(words); }
uint64_t amos_typed_amcaf_change_bank_font(const uint32_t* words) { return typed_library_call<&amcaf_change_bank_font, 1, 0>(words); }
uint64_t amos_typed_amcaf_change_font_1(const uint32_t* words) { return typed_library_call<&amcaf_change_font_1, 1, 0>(words); }
uint64_t amos_typed_amcaf_change_font_2(const uint32_t* words) { return typed_library_call<&amcaf_change_font_2, 2, 0>(words); }
uint64_t amos_typed_amcaf_change_font_3(const uint32_t* words) { return typed_library_call<&amcaf_change_font_3, 3, 0>(words); }
uint64_t amos_typed_amcaf_change_print_font(const uint32_t* words) { return typed_library_call<&amcaf_change_print_font, 1, 0>(words); }
uint64_t amos_typed_amcaf_command_name_s(const uint32_t* words) { return typed_library_call<&amcaf_command_name_s, 0, 4>(words); }
uint64_t amos_typed_amcaf_cop_pos(const uint32_t* words) { return typed_library_call<&amcaf_cop_pos, 0, 4>(words); }
uint64_t amos_typed_amcaf_cpu(const uint32_t* words) { return typed_library_call<&amcaf_cpu, 0, 4>(words); }
uint64_t amos_typed_amcaf_disk_type(const uint32_t* words) { return typed_library_call<&amcaf_disk_type, 1, 4>(words); }
uint64_t amos_typed_amcaf_extdefault(const uint32_t* words) { return typed_library_call<&amcaf_extdefault, 1, 0>(words); }
uint64_t amos_typed_amcaf_extreinit(const uint32_t* words) { return typed_library_call<&amcaf_extreinit, 1, 0>(words); }
uint64_t amos_typed_amcaf_extremove(const uint32_t* words) { return typed_library_call<&amcaf_extremove, 1, 0>(words); }
uint64_t amos_typed_amcaf_file_copy(const uint32_t* words) { return typed_library_call<&amcaf_file_copy, 2, 0>(words); }
uint64_t amos_typed_amcaf_font_style(const uint32_t* words) { return typed_library_call<&amcaf_font_style, 0, 4>(words); }
uint64_t amos_typed_amcaf_fpu(const uint32_t* words) { return typed_library_call<&amcaf_fpu, 0, 4>(words); }
uint64_t amos_typed_amcaf_imploder_load(const uint32_t* words) { return typed_library_call<&amcaf_imploder_load, 2, 0>(words); }
uint64_t amos_typed_amcaf_imploder_unpack(const uint32_t* words) { return typed_library_call<&amcaf_imploder_unpack, 2, 0>(words); }
uint64_t amos_typed_amcaf_io_error_s(const uint32_t* words) { return typed_library_call<&amcaf_io_error_s, 1, 4>(words); }
uint64_t amos_typed_amcaf_launch_1(const uint32_t* words) { return typed_library_call<&amcaf_launch_1, 1, 0>(words); }
uint64_t amos_typed_amcaf_launch_2(const uint32_t* words) { return typed_library_call<&amcaf_launch_2, 2, 0>(words); }
uint64_t amos_typed_amcaf_make_bank_font(const uint32_t* words) { return typed_library_call<&amcaf_make_bank_font, 1, 0>(words); }
uint64_t amos_typed_amcaf_open_workbench(const uint32_t* words) { return typed_library_call<&amcaf_open_workbench, 0, 0>(words); }
uint64_t amos_typed_amcaf_ppfromdisk(const uint32_t* words) { return typed_library_call<&amcaf_ppfromdisk, 2, 0>(words); }
uint64_t amos_typed_amcaf_pptodisk_2(const uint32_t* words) { return typed_library_call<&amcaf_pptodisk_2, 2, 0>(words); }
uint64_t amos_typed_amcaf_pptodisk_3(const uint32_t* words) { return typed_library_call<&amcaf_pptodisk_3, 3, 0>(words); }
uint64_t amos_typed_amcaf_ppunpack(const uint32_t* words) { return typed_library_call<&amcaf_ppunpack, 2, 0>(words); }
uint64_t amos_typed_amcaf_reset_computer(const uint32_t* words) { return typed_library_call<&amcaf_reset_computer, 0, 0>(words); }
uint64_t amos_typed_amcaf_rnc_unpack(const uint32_t* words) { return typed_library_call<&amcaf_rnc_unpack, 2, 0>(words); }
uint64_t amos_typed_amcaf_set_ntsc(const uint32_t* words) { return typed_library_call<&amcaf_set_ntsc, 0, 0>(words); }
uint64_t amos_typed_amcaf_set_pal(const uint32_t* words) { return typed_library_call<&amcaf_set_pal, 0, 0>(words); }
uint64_t amos_typed_amcaf_sload(const uint32_t* words) { return typed_library_call<&amcaf_sload, 3, 0>(words); }
uint64_t amos_typed_amcaf_ssave(const uint32_t* words) { return typed_library_call<&amcaf_ssave, 3, 0>(words); }
uint64_t amos_typed_amcaf_tool_types_s(const uint32_t* words) { return typed_library_call<&amcaf_tool_types_s, 1, 4>(words); }
uint64_t amos_typed_amcaf_trans_screen_dynamic(const uint32_t* words) { return typed_library_call<&amcaf_trans_screen_dynamic, 4, 0>(words); }
uint64_t amos_typed_amcaf_write_cli(const uint32_t* words) { return typed_library_call<&amcaf_write_cli, 1, 0>(words); }
uint64_t amos_typed_amcaf_xfire(const uint32_t* words) { return typed_library_call<&amcaf_xfire, 2, 4>(words); }
}
}
