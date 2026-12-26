// The commands of AMCAF that are not implemented yet: written by tools/ext_gen.py from
// data/extensions/amcaf.json (a command leaves this file when its "status" there says "implemented"
// and its "source" has it). Each raises an AMOS error.

#include "core/amos.h"
#include "ext/third_party.h"
#include "lib/strings.h"

using namespace amos;

extern "C" {

// xfire (00,0)
int32_t amcaf_xfire(int32_t, int32_t) { ext3::unsupported(ext3::Id::amcaf); }
// audio free (I)
void amcaf_audio_free() { ext3::unsupported(ext3::Id::amcaf); }
// disk type (02)
int32_t amcaf_disk_type(GuestString) { ext3::unsupported(ext3::Id::amcaf); }
// sload (I0t0,0)
void amcaf_sload(int32_t, int32_t, int32_t) { ext3::unsupported(ext3::Id::amcaf); }
// ssave (I0,0t0)
void amcaf_ssave(int32_t, int32_t, int32_t) { ext3::unsupported(ext3::Id::amcaf); }
// file copy (I2t2)
void amcaf_file_copy(GuestString, GuestString) { ext3::unsupported(ext3::Id::amcaf); }
// extdefault (I0)
void amcaf_extdefault(int32_t) { ext3::unsupported(ext3::Id::amcaf); }
// extremove (I0)
void amcaf_extremove(int32_t) { ext3::unsupported(ext3::Id::amcaf); }
// extreinit (I0)
void amcaf_extreinit(int32_t) { ext3::unsupported(ext3::Id::amcaf); }
// imploder unpack (I0t0)
void amcaf_imploder_unpack(int32_t, int32_t) { ext3::unsupported(ext3::Id::amcaf); }
// imploder load (I2,0)
void amcaf_imploder_load(GuestString, int32_t) { ext3::unsupported(ext3::Id::amcaf); }
// make bank font (I0)
void amcaf_make_bank_font(int32_t) { ext3::unsupported(ext3::Id::amcaf); }
// change bank font (I0)
void amcaf_change_bank_font(int32_t) { ext3::unsupported(ext3::Id::amcaf); }
// change print font (I0)
void amcaf_change_print_font(int32_t) { ext3::unsupported(ext3::Id::amcaf); }
// change font (I2)
void amcaf_change_font_1(GuestString) { ext3::unsupported(ext3::Id::amcaf); }
// change font (I2,0)
void amcaf_change_font_2(GuestString, int32_t) { ext3::unsupported(ext3::Id::amcaf); }
// change font (I2,0,0)
void amcaf_change_font_3(GuestString, int32_t, int32_t) { ext3::unsupported(ext3::Id::amcaf); }
// font style (0)
int32_t amcaf_font_style() { ext3::unsupported(ext3::Id::amcaf); }
// trans screen dynamic (I0,0,0,0)
void amcaf_trans_screen_dynamic(int32_t, int32_t, int32_t, int32_t) { ext3::unsupported(ext3::Id::amcaf); }
// io error$ (20)
uint32_t amcaf_io_error_s(int32_t) { ext3::unsupported(ext3::Id::amcaf); }
// set ntsc (I)
void amcaf_set_ntsc() { ext3::unsupported(ext3::Id::amcaf); }
// set pal (I)
void amcaf_set_pal() { ext3::unsupported(ext3::Id::amcaf); }
// cop pos (0)
int32_t amcaf_cop_pos() { ext3::unsupported(ext3::Id::amcaf); }
// write cli (I2)
void amcaf_write_cli(GuestString) { ext3::unsupported(ext3::Id::amcaf); }
// reset computer (I)
void amcaf_reset_computer() { ext3::unsupported(ext3::Id::amcaf); }
// cpu (0)
int32_t amcaf_cpu() { ext3::unsupported(ext3::Id::amcaf); }
// fpu (0)
int32_t amcaf_fpu() { ext3::unsupported(ext3::Id::amcaf); }
// aga detect (0)
int32_t amcaf_aga_detect() { ext3::unsupported(ext3::Id::amcaf); }
// open workbench (I)
void amcaf_open_workbench() { ext3::unsupported(ext3::Id::amcaf); }
// launch (I2)
void amcaf_launch_1(GuestString) { ext3::unsupported(ext3::Id::amcaf); }
// launch (I2,0)
void amcaf_launch_2(GuestString, int32_t) { ext3::unsupported(ext3::Id::amcaf); }
// pptodisk (I2,0,0)
void amcaf_pptodisk_3(GuestString, int32_t, int32_t) { ext3::unsupported(ext3::Id::amcaf); }
// pptodisk (I2,0)
void amcaf_pptodisk_2(GuestString, int32_t) { ext3::unsupported(ext3::Id::amcaf); }
// ppunpack (I0t0)
void amcaf_ppunpack(int32_t, int32_t) { ext3::unsupported(ext3::Id::amcaf); }
// ppfromdisk (I2,0)
void amcaf_ppfromdisk(GuestString, int32_t) { ext3::unsupported(ext3::Id::amcaf); }
// rnc unpack (I0t0)
void amcaf_rnc_unpack(int32_t, int32_t) { ext3::unsupported(ext3::Id::amcaf); }
// amos task (0)
int32_t amcaf_amos_task() { ext3::unsupported(ext3::Id::amcaf); }
// command name$ (2)
uint32_t amcaf_command_name_s() { ext3::unsupported(ext3::Id::amcaf); }
// amos cli (0)
int32_t amcaf_amos_cli() { ext3::unsupported(ext3::Id::amcaf); }
// tool types$ (22)
uint32_t amcaf_tool_types_s(GuestString) { ext3::unsupported(ext3::Id::amcaf); }

}

#if !defined(__mc68000__)
#include "runtime/bindings/ext_amcaf_stubs.inc"
#endif
