// The commands of AMCAF that are not implemented yet: written by tools/ext_gen.py from
// data/extensions/amcaf.json (a command leaves this file when its "status" there says "implemented"
// and its "source" has it). Each raises an AMOS error.

#include "core/amos.h"
#include "ext/third_party.h"
#include "lib/strings.h"

using namespace amos;

extern "C" {

// trans screen dynamic (I0,0,0,0)
void amcaf_trans_screen_dynamic(int32_t, int32_t, int32_t, int32_t) { ext3::unsupported(ext3::Id::amcaf); }
// aga detect (0)
int32_t amcaf_aga_detect() { ext3::unsupported(ext3::Id::amcaf); }

}

#if !defined(__mc68000__)
#include "runtime/bindings/ext_amcaf_stubs.inc"
#endif
