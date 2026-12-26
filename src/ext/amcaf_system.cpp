// AMCAF: the system: AmigaDOS's texts and names (R0ad, R064, R154-R156), files (R06a-R06c, R0d6), programs (R0dd/R0de),
// the processor (R0d8, R0d9), the display's rate (R0d0, R0d1), other extensions (R086-R088), the joysticks (R011),
// the Workbench (R0dc).

#include "ext/amcaf.h"
#include "ext/third_party.h"
#include "hal/chips.h"
#include "hal/files.h"
#include "hal/system.h"
#include "hal/workbench.h"
#include "lib/banks.h"
#include "lib/dos.h"
#include "lib/strings.h"

using namespace amos;
using namespace amos::amcaf;

namespace {

// AmigaDOS's texts of its errors (Fault, as Kickstart 3.1 has them)
struct Fault {
    int16_t number;
    const char *text;
};
#if !defined(__mc68000__)
#pragma pack(push, 8)
#endif
const Fault faults[] = {
    {103, "not enough memory available"},
    {105, "process table full"},
    {114, "bad template"},
    {115, "bad number"},
    {116, "required argument missing"},
    {117, "value after keyword missing"},
    {118, "wrong number of arguments"},
    {119, "unmatched quotes"},
    {120, "argument line invalid or too long"},
    {121, "file is not executable"},
    {122, "invalid resident library"},
    {202, "object is in use"},
    {203, "object already exists"},
    {204, "directory not found"},
    {205, "object not found"},
    {206, "invalid window description"},
    {207, "object too large"},
    {209, "packet request type unknown"},
    {210, "object name invalid"},
    {211, "invalid object lock"},
    {212, "object is not of required type"},
    {213, "disk not validated"},
    {214, "disk is write-protected"},
    {215, "rename across devices attempted"},
    {216, "directory not empty"},
    {217, "too many levels"},
    {218, "device (or volume) is not mounted"},
    {219, "seek failure"},
    {220, "comment is too long"},
    {221, "disk is full"},
    {222, "object is protected from deletion"},
    {223, "file is write protected"},
    {224, "file is read protected"},
    {225, "not a valid DOS disk"},
    {226, "no disk in drive"},
    {232, "no more entries in directory"},
    {233, "object is soft link"},
    {234, "object is linked"},
    {235, "bad loadfile hunk"},
    {236, "function not implemented"},
    {240, "record not locked"},
    {241, "record lock collision"},
    {242, "record lock timeout"},
    {243, "record unlock error"},
    {303, "buffer overflow"},
    {304, "***Break"},
    {305, "file not executable"},
};
#if !defined(__mc68000__)
#pragma pack(pop)
#endif

// R16b: a file's name for DOS, with the current directory
const char *file_name(GuestString name)
{
    uint16_t length = str_len(name);
    if (uint16_t(length - 1) >= 128)
        fon_call();
    char *to = ptr<char>(idata().Name1);
    name.copy_to(to, 0, length);
    to[length] = 0;
    path_it();
    return to;
}

// n characters at the end of a text
char *put_text(char *to, const char *from)
{
    while (*from)
        *to++ = *from++;
    return to;
}
char *put_number(char *to, int32_t n)
{
    char digits[12];
    int i = 0;
    uint32_t v = n < 0 ? 0u - uint32_t(n) : uint32_t(n);
    do
        digits[i++] = char('0' + v % 10);
    while (v /= 10);
    if (n < 0)
        *to++ = '-';
    while (i)
        *to++ = digits[--i];
    return to;
}

// The handle of an open channel (1 to 10)
hal::File channel(int32_t n)
{
    if (n < 1 || n > 10)
        fon_call();
    uint32_t handle = peek_l(reinterpret_cast<uint8_t *>(&idata().Fichiers) + 10 * (n - 1));
    if (!handle)
        fon_call();
    return hal::File(handle);
}

// A routine of extension n (1 to 26): word at of its four in ExtAdr
void extension_routine(int32_t n, int at, bool forget)
{
    if (n < 1 || n > 26)
        fon_call();
    IData &d = idata();
    uint32_t routine = d.ExtAdr[(n - 1) * 4 + at];
    if (forget)
        d.ExtAdr[(n - 1) * 4 + at] = 0;
    if (!routine)
        return;
    Regs r;
    r.d[0] = uint32_t(n - 1) << 4;
    r.a[0] = address(&d.ExtAdr[0]);
    r.a[1] = routine;
    amos_call(&r, host::decode_routine(routine));
}

// The case of letters apart, the texts are the same up to n characters
bool same(const char *a, const char *b, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++)
        if ((a[i] & 0xDF) != (b[i] & 0xDF))
            return false;
    return true;
}

} // namespace

extern "C" {

// =IO ERROR$(n): what AmigaDOS says of an error
uint32_t amcaf_io_error_s(int32_t n)
{
    for (const Fault &f : faults)
        if (f.number == n)
            return str_from_cstr(f.text);
    char text[24];
    *put_number(put_text(text, "Error "), n) = 0;
    return str_from_cstr(text);
}

// =DISK TYPE(name$): what the name before the colon is: 0 a device, 1 an assign, 2 a volume
int32_t amcaf_disk_type(GuestString name)
{
    const char *path = file_name(name);
    struct Search {
        const char *name;
        uint32_t length;
        int32_t type;
    } search = {path, 0, -1};
    while (path[search.length] && path[search.length] != ':')
        search.length++;
    if (!path[search.length])
        fon_call();
    hal::each_device(
        [](const char *device, bool is_device, void *data) {
            Search &s = *static_cast<Search *>(data);
            uint32_t n = 0;
            while (device[n])
                n++;
            if (s.type < 0 && n == s.length && same(device, s.name, n))
                s.type = is_device ? 0 : 1;
        },
        &search);
    if (search.type >= 0)
        return search.type;
    // (a volume is only known by its lock)
    char volume[40];
    if (search.length > 36)
        error(81);
    for (uint32_t i = 0; i <= search.length; i++)
        volume[i] = path[i];
    volume[search.length + 1] = 0;
    hal::DirLock lock = hal::lock(volume, -2);
    if (!lock)
        error(81);
    hal::unlock(lock);
    return 2;
}

// FILE COPY from$ To to$
void amcaf_file_copy(GuestString from, GuestString to)
{
    hal::File in = hal::open(file_name(from), hal::ModeOldFile);
    if (!in)
        error(81);
    constexpr int32_t Size = 32768;
    void *buffer = hal::allocate(Size, 0);
    if (!buffer) {
        hal::close(in);
        error(24);
    }
    hal::File out = hal::open(file_name(to), hal::ModeNewFile);
    uint32_t problem = out ? 0 : 81;
    while (!problem) {
        int32_t n = hal::read(in, buffer, Size);
        if (n <= 0) {
            problem = n < 0 ? 94 : 0;
            break;
        }
        if (hal::write(out, buffer, n) != n)
            problem = 94;
    }
    hal::close(in);
    if (out)
        hal::close(out);
    hal::release(buffer, Size);
    if (problem)
        error(problem);
}

// SLOAD channel To address,length; SSAVE channel,start To end: bytes of an open file
void amcaf_sload(int32_t n, int32_t at, int32_t length)
{
    if (length < 0)
        fon_call();
    uint8_t *to = ptr<uint8_t>(bank_or_address(at));
    hal::read(channel(n), to, length);
}
void amcaf_ssave(int32_t n, int32_t start, int32_t end)
{
    if (end < 0)
        fon_call();
    uint32_t from = bank_or_address(start);
    if (uint32_t(end) < from)
        fon_call();
    hal::write(channel(n), ptr<uint8_t>(from), int32_t(uint32_t(end) - from));
}

// WRITE CLI a$: into the window AMOS was started from
void amcaf_write_cli(GuestString s)
{
    char part[128];
    hal::File to = hal::output();
    for (uint32_t i = 0; to && i < s.size(); i += sizeof part) {
        uint32_t n = s.size() - i < sizeof part ? s.size() - i : uint32_t(sizeof part);
        s.copy_to(part, i, n);
        hal::write(to, part, int32_t(n));
    }
}

// =AMOS TASK, =AMOS CLI, =COMMAND NAME$: AMOS's process, the number of its CLI, the name it was started by
int32_t amcaf_amos_task() { return int32_t(address(hal::find_task(nullptr))); }
int32_t amcaf_amos_cli() { return hal::cli_number(); }
uint32_t amcaf_command_name_s()
{
    char name[128];
    hal::command_name(name, sizeof name);
    return str_from_cstr(name);
}

// =TOOL TYPES$(name$): those of the icon name$.info, each ended by a new line
uint32_t amcaf_tool_types_s(GuestString name)
{
    char path[140];
    uint32_t length = name.size();
    if (!length)
        fon_call();
    if (length > 128)
        length = 128;
    name.copy_to(path, 0, length);
    *put_text(path + length, ".info") = 0;
    hal::File file = hal::open(path, hal::ModeOldFile);
    if (!file)
        error(94);
    hal::seek(file, 0, hal::SeekEnd);
    int32_t size = hal::seek(file, 0, hal::SeekBeginning);
    uint8_t *icon = size > 78 ? static_cast<uint8_t *>(hal::allocate(uint32_t(size), 0)) : nullptr;
    bool read = icon && hal::read(file, icon, size) == size && peek_w(icon) == 0xE310;
    hal::close(file);
    // the icon's record, the drawer's, the images, the default tool, then the tool types: the size of their table
    // of addresses, each with its length
    uint8_t *text = static_cast<uint8_t *>(ptr<void>(idata().Buffer));
    uint32_t n = 0, at = 78, end = uint32_t(size);
    auto left = [&](uint32_t bytes) { return at <= end && bytes <= end - at; };
    if (read) {
        if (peek_l(icon + 66))
            at += 56;
        for (uint32_t image = 22; image <= 26; image += 4)
            if (peek_l(icon + image) && left(20)) {
                uint32_t words = (uint32_t(peek_w(icon + at + 4)) + 15) >> 4;
                at += 20 + words * 2 * peek_w(icon + at + 6) * peek_w(icon + at + 8);
            }
        if (peek_l(icon + 50) && left(4))
            at += 4 + peek_l(icon + at);
        if (peek_l(icon + 54) && left(4)) {
            uint32_t count = peek_l(icon + at) / 4;
            at += 4;
            for (uint32_t i = 1; i < count && left(4); i++) {
                uint32_t bytes = peek_l(icon + at);
                at += 4;
                if (!left(bytes))
                    break;
                for (uint32_t k = 0; k < bytes && icon[at + k] && n < 1000; k++)
                    text[n++] = icon[at + k];
                text[n++] = 13;
                text[n++] = 10;
                at += bytes;
            }
        }
    }
    if (icon)
        hal::release(icon, uint32_t(size));
    if (!read)
        error(94);
    return n ? str_from(text, uint16_t(n)) : str_empty();
}

// LAUNCH name$[,stack]: another program started beside AMOS
void amcaf_launch_2(GuestString name, int32_t stack)
{
    switch (hal::launch(file_name(name), stack)) {
    case 0: return;
    case 1: error(81);
    default: ext3::error(ext3::Id::amcaf, 11);
    }
}
void amcaf_launch_1(GuestString name) { amcaf_launch_2(name, 4096); }

// OPEN WORKBENCH: again, after Close Workbench
void amcaf_open_workbench()
{
    if (!hal::open_workbench())
        ext3::error(ext3::Id::amcaf, 1);
    idata().WB_Closed = 0;
}

// =CPU, =FPU: 68000 to 68060, 0 or 68881 to 68060
int32_t amcaf_cpu()
{
    uint16_t flags = hal::processor();
    return flags & 0x80 ? 68060 : flags & 8 ? 68040 : flags & 4 ? 68030 : flags & 2 ? 68020 : flags & 1 ? 68010 : 68000;
}
int32_t amcaf_fpu()
{
    uint16_t flags = hal::processor();
    return flags & 0x40 ? (flags & 0x80 ? 68060 : 68040) : flags & 0x20 ? 68882 : flags & 0x10 ? 68881 : 0;
}

// SET NTSC, SET PAL: the display's rate (BEAMCON0, and exec's idea of it)
void amcaf_set_ntsc() { hal::set_display_rate(60); }
void amcaf_set_pal() { hal::set_display_rate(50); }

// RESET COMPUTER (on another host: AMOS ends)
void amcaf_reset_computer() { hal::reset_computer(); }

// =COP POS: where the copper list goes on (with Copper Off)
int32_t amcaf_cop_pos() { return int32_t(uint32_t(wdata().CopPos)); }

// AUDIO FREE: the end of Audio Lock
void amcaf_audio_free() { s16(AudioLocked, 0); }

// EXTDEFAULT n, EXTREMOVE n, EXTREINIT n: an extension's reset, its end, its start again
void amcaf_extdefault(int32_t n) { extension_routine(n, 1, false); }
void amcaf_extremove(int32_t n) { extension_routine(n, 2, true); }
void amcaf_extreinit(int32_t n)
{
    if (n < 1 || n > 26)
        fon_call();
    if (!boot::extension_start(uint32_t(n)))
        ext3::error(ext3::Id::amcaf, 14);
}

// =XFIRE(port,button): the buttons of the joysticks: 0 and 1, and those of a joypad (2 to 6), which only a
// CD32's has
int32_t amcaf_xfire(int32_t port, int32_t button)
{
    if (button < 0 || int16_t(button) >= 7 || port < 0 || int16_t(port) >= 2)
        fon_call();
    if (button == 0)
        return hal::cia_a_pra() & (port ? 0x80 : 0x40) ? 0 : -1;
    if (button > 1)
        return 0;
    volatile struct Custom &c = hal::custom();
    c.potgo = 0xF000;
    return c.potinp & (port ? 0x4000 : 0x0400) ? 0 : -1;
}
}

#if !defined(__mc68000__)
#include "runtime/bindings/ext_amcaf_system.inc"
#endif
