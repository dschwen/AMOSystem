// The bridge between the converted C++ code and the assembler.
//
// The glue (src/glue.i, CCall) saves the interpreter registers d6-d7/a3-a6
// in the task's context, ctx(), on every entry into C++ and reloads them on
// the way out, so C++ always sees the current a5 data zone, a3 parameter
// stack and a6 program pointer, and calls back into the assembler run with
// them. A call into the assembler leaves the context as it was: what the
// callee does to those registers does not come back.
//
// The context is per task because the file selector runs Interface code in
// a task of its own (see core/call.s).
//
// Rules for C++ that calls back into the assembler:
// - A library routine may not return: errors reset the stack to the
//   interpreter's (BasSp), and running out of string space restarts the
//   whole instruction. So no objects with destructors may be alive across
//   such a call, and side effects should come after string allocation, as
//   in the assembler.
// - Results come back in registers only. Routines that report through the
//   condition codes need a register to test instead.
#pragma once

#include "core/guest_bias.h"
#include "tables/labels.h"
#include "core/context_data.h"
#include "runtime/detail/identity_record.h"
#include "runtime/routine_entry.h"
#include "abi/guest_entry_codec.h"

// The entries the system calls (the VBL server, the input handler...): on
// the Amiga the machine code of src/amiga/native.cpp, on another host the
// entry of the tables that stands for it
#if defined(__mc68000__)
extern "C" {
void amiga_w_vbl_in();
void amiga_music_sami_entry();
void amiga_w_io_handler_entry();
void amiga_w_auto_req_entry();
void amiga_w_easy_req_entry();
void amiga_w_amos_loadview();
}
#define AMOS_ENTRY(name) amiga_##name
#else
#define AMOS_ENTRY(name) (::amos::host::detail::native_callback_marker(::amos::tables::entry_symbols::name))
#endif
#include <stdint.h>

#include "core/layout.h"
#include "core/lib_routines.h"

// AMOS.library's vector tables of SyCall and EcCall (+W.s)


namespace amos {

// AMOS keeps addresses in 32 bits. A guest address is an offset from amos_guest_base, where the
// guest memory is mapped (the identity mapping, a base of 0, on a host that keeps it below 4GB).
#if defined(__mc68000__)
template <typename T> inline T *ptr(uint32_t address) { return reinterpret_cast<T *>(uintptr_t(address)); }
template <typename T> inline uint32_t address(T *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }
#else
template <typename T> inline T *ptr(uint32_t address) { return reinterpret_cast<T *>(bias::to_native(address)); }
template <typename T>
inline uint32_t address(T *p, const char *file = __builtin_FILE(), int line = __builtin_LINE())
{
    return bias::to_guest(reinterpret_cast<uintptr_t>(p), file, line);
}
#endif

#if !defined(__mc68000__)
namespace host {
uint32_t static_address(tables::Segment, uint32_t);
namespace detail {
// Native SDK callback fields use a marker for a guest code slot, not C++ code.
uint8_t* native_callback_marker(guest::EntrySymbol<RoutineSignature>);
}
// A label of the tables' data (AMOS_DATA)
inline uint8_t *static_data(guest::GuestSymbol<guest::Byte> symbol)
{
    return ptr<uint8_t>(static_address(tables::Segment(uint16_t(symbol.segment().index())), symbol.byte_offset()));
}
}
#endif

// The interpreter registers, as saved by the glue. Native pointer alignment
// remains stable while guest-width fields are introduced between them.
#if !defined(__mc68000__)
#pragma pack(push, 8)
#endif
struct alignas(void*) Ctx {
    uint32_t d6, d7;
    ContextCursor a3;
    ContextCursor a4;
    DataZoneAddress a5;
    ContextCursor a6;
};
#if !defined(__mc68000__)
#pragma pack(pop)
#endif

// The block of the contexts (core/call.s): the main task, its context, the
// context of any other task. AMOSPro's, shared with the programs it loads.
extern "C" uint8_t *amos_bridge;

// The context of the running task (ExecBase->ThisTask); on another host
// (src/host) that of its thread
#if defined(__mc68000__)
inline Ctx &ctx()
{
    constexpr int ThisTask = 276;
    auto exec = *reinterpret_cast<const uint8_t *const *>(4);
    uint8_t *block = amos_bridge;
    bool main = *reinterpret_cast<const void *const *>(exec + ThisTask) == *reinterpret_cast<void **>(block);
    return *reinterpret_cast<Ctx *>(block + (main ? 4 : 4 + sizeof(Ctx)));
}
#else
extern Ctx host_context;
inline Ctx &ctx() { return host_context; }
#endif

// The registers of a call into the assembler: d0-d7/a0-a2. d6/d7 start as
// the interpreter's (Demande, for one, depends on d7); a3-a6 always are.
struct alignas(uint32_t) Regs {
    uint32_t d[8] = {0, 0, 0, 0, 0, 0, ctx().d6, ctx().d7};
    uint32_t a[3] = {0, 0, 0};
};

// The registers of a RegRoutine (src/glue.i), changed in place
struct alignas(uint32_t) RegFrame {
    uint32_t d[8];      // d0-d7
    uint32_t a[3];      // a0-a2
};

// All the registers, for calls into code that wants its own a3-a6
struct alignas(uint32_t) AllRegs {
    uint32_t d[8];
    uint32_t a[7];
};

// These native boundary records keep their ABI in both packed and normally
// compiled units. The Amiga's natural alignments remain two bytes.
static_assert(offsetof(Ctx, a3) == 8 && sizeof(Ctx) == 24);
static_assert(sizeof(Regs) == 44 && sizeof(RegFrame) == 44 && sizeof(AllRegs) == 60);

#if defined(__mc68000__)
extern "C" {
void amos_call(Regs *r, const void *fn);
void amos_call_all(AllRegs *r, const void *fn);
void amos_eval(Regs *r, const void *fn);
int32_t amos_call_cc(Regs *r, const void *fn);
[[noreturn]] void amos_goto(const void *fn, uint32_t d0);
}
#else
void amos_call(Regs*, host::RoutineEntry);
void amos_call_all(AllRegs*, host::RoutineEntry);
void amos_eval(Regs*, host::RoutineEntry);
int32_t amos_call_cc(Regs*, host::RoutineEntry);
[[noreturn]] void amos_goto(host::RoutineEntry, uint32_t);
#endif

constexpr int LB_Size = 36;

// The interpreter data, above a5
#if defined(__mc68000__)
inline IData &idata() { return *reinterpret_cast<IData *>(ctx().a5); }
inline WData &wdata() { return *reinterpret_cast<WData *>(ctx().a5 - sizeof(WData)); }
#else
inline IData &idata() { return host::detail::identity_record<IData>(ctx().a5); }
// The AMOS.library data, below the logical a5 address.
inline WData &wdata() { return host::detail::identity_record<WData>(ctx().a5 - sizeof(WData)); }
static_assert(offsetof(Ctx,a4) == 12 && offsetof(Ctx,a5) == 16 && offsetof(Ctx,a6) == 20);
#endif

// Address of a routine of AMOSPro.Lib, as JJsr finds it
inline const void *lib_address(int routine)
{
    auto table = ptr<const be_u32>(idata().AdTokens[0] - LB_Size - 4);
    return ptr<const void>(uint32_t(table[-routine]));
}

// Code slots have an entry type; lib_address remains the temporary data-slot API.
#if defined(__mc68000__)
inline const void* lib_entry(int routine) { return lib_address(routine); }
#else
inline host::RoutineEntry lib_entry(int routine) {
    auto table = ptr<const be_u32>(idata().AdTokens[0] - LB_Size - 4);
    return guest::abi::EntryCodec::decode<host::RoutineSignature>(uint32_t(table[-routine]));
}
inline void entry_call(host::RoutineEntry entry, Regs& r);
#endif

using RegFunction = uint32_t (*)(RegFrame &);

// Calls the assembler at entry with registers r (below)
#if defined(__mc68000__)
inline void entry_call(const void *entry, Regs &r);
#endif

// JJsr: call a routine of AMOSPro.Lib (the entry of its jump table)
inline void lib_call(int routine, Regs &r) { entry_call(lib_entry(routine), r); }

// JJsr to a routine that answers in the condition codes: -1 "less than",
// 0 "equal", 1 "greater than"
inline int32_t lib_call_cc(int routine, Regs &r) { return amos_call_cc(&r, lib_entry(routine)); }

// JJsr to a routine that evaluates parameters from the program: the
// interpreter continues at the a6 (and with the a3) it leaves
inline void lib_eval(int routine, Regs &r) { amos_eval(&r, lib_entry(routine)); }

// Rjmp to a routine of AMOSPro.Lib that does not come back (errors)
[[noreturn]] inline void lib_jump(int routine, uint32_t d0) { amos_goto(lib_entry(routine), d0); }

extern "C" [[noreturn]] void interp_error(uint32_t n, uint32_t first, uint32_t extension, uint32_t messages);

// Stops the machine (the 68000's illegal instruction): a state that cannot be
[[noreturn]] inline void halt()
{
#if defined(__mc68000__)
    asm volatile("illegal");
#endif
    __builtin_trap();
}

// Raise run-time error n (L_GoError, L_Error: interp/control.cpp)
[[noreturn]] inline void error(uint32_t n) { interp_error(n, 19, uint32_t(-1), 0); }
// "Illegal function call"
[[noreturn]] inline void fon_call() { error(23); }
// EcWiErr: an error of the screens and windows (1: out of memory)
[[noreturn]] inline void screen_error(uint32_t e)
{
    error(uint16_t(e) == 1 ? 24 : uint16_t(uint16_t(e) + 45 - 1));
}

// SyCall, EcCall, WiCall: a function of the AMOS.library vector tables
// (amos::sy::X, amos::ec::X, amos::wi::X). Most return an error code in d0.
//
// While the vectors are AMOS.library's own (the monitor patches them), a
// function in C++ is called directly, as through its glue (w/wglue.i,
// _w_go): all the registers, d6/d7 and a3-a6 its context during the call,
// the context as it was afterwards (build/gen/w_direct.cpp).
using WFunction = void (*)(AllRegs *);
extern const WFunction sy_direct[], ec_direct[];
template <typename F> inline void w_direct_call(F f, Regs &r)
{
    Ctx &c = ctx();
    AllRegs a;
    for (int i = 0; i < 8; i++)
        a.d[i] = r.d[i];
    for (int i = 0; i < 3; i++)
        a.a[i] = r.a[i];
    a.a[3] = encode_context_cursor(c.a3);
    a.a[4] = encode_context_cursor(c.a4);
    a.a[5] = encode_data_zone(c.a5);
    a.a[6] = encode_context_cursor(c.a6);
    Ctx saved = c;
    c.d6 = r.d[6];
    c.d7 = r.d[7];
    f(&a);
    ctx() = saved;
    for (int i = 0; i < 8; i++)
        r.d[i] = a.d[i];
    for (int i = 0; i < 3; i++)
        r.a[i] = a.a[i];
}
// The function of a WEntry glue, found by its entry's address (runtime/glue.cpp), or null
#if defined(__mc68000__)
WFunction wentry_function(const void *entry);

// Calls the assembler at entry with registers r; directly the C++ of a
// WEntry glue
inline void entry_call(const void *entry, Regs &r)
{
    if (WFunction f = wentry_function(entry))
        return w_direct_call(f, r);
    amos_call(&r, entry);
}

#else
WFunction wentry_function(host::RoutineEntry entry);
inline void entry_call(host::RoutineEntry entry, Regs& r) {
    if (WFunction f = wentry_function(entry)) return w_direct_call(f, r);
    amos_call(&r, entry);
}
#endif

// The monitor's patches on the vectors (monitor/patch.cpp): called first,
// true if they did the function
namespace w {
extern bool (*sy_patch)(int function, Regs &r);
extern bool (*ec_patch)(int function, Regs &r);
} // namespace w

// The function of the vectors themselves (the monitor's patches call them)
inline void sy_vector_call(int function, Regs &r)
{
    if (wdata().SyVect == address(AMOS_DATA(w_sy_in)))
        if (WFunction f = sy_direct[function])
            return w_direct_call(f, r);
#if defined(__mc68000__)
    amos_call(&r, ptr<const uint8_t>(uint32_t(wdata().SyVect)) + 4 * function);
#else
    amos_call(&r, host::decode_routine(uint32_t(wdata().SyVect) + uint32_t(4 * function)));
#endif
}
inline void ec_vector_call(int function, Regs &r)
{
    if (wdata().EcVect == address(AMOS_DATA(w_ec_in)))
        if (WFunction f = ec_direct[function])
            return w_direct_call(f, r);
#if defined(__mc68000__)
    amos_call(&r, ptr<const uint8_t>(uint32_t(wdata().EcVect)) + 4 * function);
#else
    amos_call(&r, host::decode_routine(uint32_t(wdata().EcVect) + uint32_t(4 * function)));
#endif
}
inline void sy_call(int function, Regs &r)
{
    if (!w::sy_patch || !w::sy_patch(function, r))
        sy_vector_call(function, r);
}
inline void ec_call(int function, Regs &r)
{
    if (!w::ec_patch || !w::ec_patch(function, r))
        ec_vector_call(function, r);
}
} // namespace amos
// AMOS.library's text window functions (w/windows.cpp)
extern "C" void w_window(uint32_t function, amos::AllRegs *r);
namespace amos {

inline void wi_call(int function, Regs &r)
{
    if (wdata().WiVect == address(AMOS_DATA(w_wi_in)))
        return w_direct_call([function](AllRegs *a) { ::w_window(uint32_t(function), a); }, r);
#if defined(__mc68000__)
    amos_call(&r, ptr<const uint8_t>(uint32_t(wdata().WiVect)) + 4 * function);
#else
    amos_call(&r, host::decode_routine(uint32_t(wdata().WiVect) + uint32_t(4 * function)));
#endif
}

// The memory of AMOS.library (w/memory.cpp): SyCall MemReserve (size, the
// AllocMem flags; 0 if none), MemFree
namespace w {
uint32_t reserve(uint32_t size, uint32_t flags);
void release(uint32_t address, uint32_t size);
// The flags of MemFastClear, MemFast, MemChipClear, MemChip
constexpr uint32_t FastClear = 0x10001, Fast = 0x1, ChipClear = 0x10003, Chip = 0x3;
// Routine lists (Sys_ClearRoutines...): AddRoutine (a link, then the code;
// added if in no list), CallRoutines (the list empties)
uint32_t add_routine(uint32_t routine, uint32_t list);
void call_routines(be_u32 *list);
} // namespace w

// The banks (lib/banks.cpp): Bnk.EffAll, Bnk.Change
void bank_erase_all();
void bank_changed();

// Files (lib/dos.cpp): Dsk.PathIt, the name in Name1 with the current
// directory; DiskError, the error of the last DOS call
void path_it();
[[noreturn]] void disk_error();

// AMOSPro's system routines (main/system.cpp), for all its parts
namespace boot {
void wait_vbl_multi();      // Sys_WaitMul: the next frame, the AMOS.library's tests first
const char *sys_message(uint32_t n);        // Sys_GetMessage: message n of the configuration
// GetMessage: message n of a list (d0 as the routine leaves it); Def_GetMessage:
// of the default resource's
const uint8_t *get_message(const uint8_t *list, uint32_t &d0);
const uint8_t *def_message(uint32_t n);
void sys_add_path(const char *name);        // Sys_AddPath: into Name1, with the system's path
uint32_t temp_buffer(uint32_t size);        // ResTempBuffer: its address, 0 (none, freed)
void recop();                               // ReCop: the copper lists computed again
void ask_dir();                             // AskDir: the current directory at Buffer+384
void ask_dir2(uint32_t lock);               // AskDir2: the directory of the lock (unlocked)
// An extension started again (main/libraries.cpp)
bool extension_start(uint32_t n);
} // namespace boot

// Big-endian memory access. The Amiga is big-endian and AMOS data is
// word-aligned, so these are plain loads and stores here; a port to a
// little-endian host only has to change them.
inline uint16_t peek_w(const void *p) { return *static_cast<const be_u16 *>(p); }
inline uint32_t peek_l(const void *p) { return *static_cast<const be_u32 *>(p); }
inline void poke_w(void *p, uint16_t v) { *static_cast<be_u16 *>(p) = v; }
inline void poke_l(void *p, uint32_t v) { *static_cast<be_u32 *>(p) = v; }



} // namespace amos
