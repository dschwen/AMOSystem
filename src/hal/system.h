// The host system's services AMOS uses besides its files (Phase 7: the
// portability layer): the memory there is, and the sections no other task
// may interrupt. hal/system_amiga.cpp is exec.library.
#pragma once

#include <stdint.h>

struct Task;
struct Library;
struct Interrupt;
struct MsgPort;
struct Message;
namespace amos {
struct IOReq;
}

namespace amos::hal {

// The memory free of the kinds of flags (exec's MEMF_: public, chip,
// fast; total for all of it)
constexpr uint32_t MemoryPublic = 0x1, MemoryChip = 0x2, MemoryFast = 0x4, MemoryTotal = 0x80000;
uint32_t available_memory(uint32_t flags);

// No other task runs between forbid() and permit()
void forbid();
void permit();

// Memory of the system (exec's AllocMem: flags as above, 0x10000 cleared)
void *allocate(uint32_t size, uint32_t flags);
void release(void *memory, uint32_t size);

// Tasks: by name (null: the running one), signals
Task *find_task(const char *name);
void signal(Task *task, uint32_t signals);
// The running process's window for the DOS requesters (pr_WindowPtr; -1
// none)
uint32_t requester_window();
void set_requester_window(uint32_t window);

// Libraries of the system (0: none), its version, its caches
Library *open_library(const char *name, uint32_t version);
void close_library(Library *library);
uint16_t os_version();                          // exec's
uint32_t exec_base();                           // exec.library
uint8_t vblank_frequency();                     // 50 (PAL) or 60
void clear_cache();
// SetFunction: library's function at offset becomes function; the old one
uint32_t set_function(uint32_t library, int16_t offset, uint32_t function);

// Memory at a given address (AllocAbs)
void *allocate_at(uint32_t size, void *address);

// Exec's lists
void add_head(void *list, void *node);

// Message ports, signals
void add_port(MsgPort *port);
void remove_port(MsgPort *port);
MsgPort *find_port(const char *name);
Message *get_message(MsgPort *port);
Message *wait_port(MsgPort *port);
void reply_message(Message *message);
int32_t allocate_signal(int32_t n);             // -1 for any
void free_signal(int32_t n);
// A task of its own: started with its stack and entry set up (AddTask)
void add_task(Task *task, void *entry, void *final_pc);

// Devices (their units and IO requests, as exec's)
int32_t open_device(const char *name, uint32_t unit, IOReq *io, uint32_t flags);
void close_device(IOReq *io);
int32_t do_io(IOReq *io);
void send_io(IOReq *io);
IOReq *check_io(IOReq *io);          // the request if done, or null
void abort_io(IOReq *io);
int32_t wait_io(IOReq *io);

// RawDoFmt: format (exec's %-codes, 16-bit arguments unless l) with args,
// each character to put(c, data); returns the args past those used
const void *raw_format(const char *format, const void *args, void (*put)(char c, void *data), void *data);

// A wait loop's turn: another host lets its interrupts (emulated) run
#if defined(__mc68000__)
inline void idle() {}
#else
void idle();
#endif

// A timer of the CIAs (the interrupt of AMCAF's Protracker player in its CIA mode): tick() is called
// every `microseconds`, between AMOS's routines or in a wait. False when there is no such timer (the
// Amiga: the originals use the CIA resource themselves; the C++ extensions then use the vertical blank).
// A started timer is changed (a new tempo) or stopped.
bool timer_start(void (*tick)(), uint32_t microseconds);
void timer_change(uint32_t microseconds);
void timer_stop();

// The keyboard's last code, with 128 added when it was a key let go
uint8_t last_raw_key();

// The processor (exec's AttnFlags); the display's rate, 50 or 60 a second; the computer started again (another
// host: AMOS ends)
uint16_t processor();
void set_display_rate(int32_t hertz);
void reset_computer();

// The priority of the task AMOS runs in (-128 to 20; the host has no tasks to give one to)
void set_task_priority(int32_t priority);

// The extension a setup of the host puts in a slot (1-26) in place of the interpreter's configuration's: its
// file name, "" for none, null for the configuration's (always null on the Amiga)
const char *extension_file(uint32_t slot);

// Interrupts: a server of the vertical blank; the handler of interrupt n
// (the old one)
void add_vbl_server(Interrupt *server);
void remove_vbl_server(Interrupt *server);
Interrupt *set_interrupt(int32_t n, Interrupt *handler);

} // namespace amos::hal
