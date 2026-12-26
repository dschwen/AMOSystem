// hal/files.h on the Amiga: dos.library

#include "hal/files.h"
#include "hal/system.h"

#include "core/amos.h"
#include "core/amiga.h"

namespace {
void *dos_library;      // dos.library before the data zone exists
}
#define DOS_BASE_NAME \
    (dos_library ? static_cast<struct DosLibrary *>(dos_library) : amos::ptr<struct DosLibrary>(amos::idata().DosBase))
#include <proto/dos.h>

namespace amos::hal {

void files_start(void *dos) { dos_library = dos; }

File open(const char *name, int32_t mode) { return File(Open(name, mode)); }
void close(File f) { Close(BPTR(f)); }
int32_t read(File f, void *buffer, int32_t length) { return Read(BPTR(f), buffer, length); }
int32_t write(File f, const void *buffer, int32_t length) { return Write(BPTR(f), const_cast<void *>(buffer), length); }
int32_t seek(File f, int32_t offset, int32_t origin) { return Seek(BPTR(f), offset, origin); }
bool wait_for_char(File f, int32_t microseconds) { return WaitForChar(BPTR(f), microseconds); }
File output() { return File(Output()); }
int32_t io_error() { return IoErr(); }

DirLock lock(const char *name, int32_t mode) { return DirLock(Lock(name, mode)); }
void unlock(DirLock l) { UnLock(BPTR(l)); }
bool examine(DirLock l, void *fib) { return Examine(BPTR(l), static_cast<FileInfoBlock *>(fib)); }
bool examine_next(DirLock l, void *fib) { return ExNext(BPTR(l), static_cast<FileInfoBlock *>(fib)); }
DirLock current_dir(DirLock l) { return DirLock(CurrentDir(BPTR(l))); }
DirLock parent_dir(DirLock l) { return DirLock(ParentDir(BPTR(l))); }
bool info(DirLock l, void *info_data) { return Info(BPTR(l), static_cast<InfoData *>(info_data)); }
bool assign_lock(const char *name, DirLock l) { return AssignLock(name, BPTR(l)); }
bool device_exists(const char *name) { return DeviceProc(name) != nullptr; }

bool volume_name(const void *info_data, char *name, int size)
{
    BPTR node = static_cast<const struct InfoData *>(info_data)->id_VolumeNode;
    if (!node)
        return false;
    BSTR bname = peek_l(static_cast<uint8_t *>(BADDR(node)) + 0x28);     // dol_Name
    if (!bname)
        return false;
    const uint8_t *p = static_cast<const uint8_t *>(BADDR(bname));
    int n = 0;
    for (const uint8_t *c = p + 1; *c && n < size - 1; c++)
        name[n++] = char(*c);
    name[n] = 0;
    return true;
}

// DOS's list of devices (RootNode, DosInfo, DevInfo), under Forbid
void each_device(void (*f)(const char *name, bool device, void *data), void *data)
{
    forbid();
    auto root = static_cast<uint8_t *>(BADDR(peek_l(ptr<uint8_t>(peek_l(reinterpret_cast<uint8_t *>(DOS_BASE_NAME) + 34)) + 24)));
    for (uint8_t *node = static_cast<uint8_t *>(BADDR(peek_l(root + 4))); node;
         node = static_cast<uint8_t *>(BADDR(peek_l(node)))) {
        if (!peek_l(node + 8))
            continue;
        uint32_t bname = peek_l(node + 40);
        if (!bname)
            continue;
        const uint8_t *s = static_cast<const uint8_t *>(BADDR(bname));
        int len = int8_t(*s++);
        if (len < 1)
            continue;
        char name[128];
        for (int i = 0; i < len && i < 127; i++)
            name[i] = char(s[i]);
        name[len < 127 ? len : 127] = 0;
        f(name, !peek_l(node + 4), data);
    }
    permit();
}

bool delete_file(const char *name) { return DeleteFile(name); }
bool rename(const char *from, const char *to) { return Rename(from, to); }
bool set_protection(const char *name, int32_t bits) { return SetProtection(name, bits); }
bool set_comment(const char *name, const char *comment) { return SetComment(name, comment); }
bool set_file_date(const char *name, int32_t days, int32_t minutes, int32_t ticks)
{
    struct DateStamp stamp = {days, minutes, ticks};
    return SetFileDate(name, &stamp);
}
Stamp date_stamp()
{
    struct DateStamp s;
    DateStamp(&s);
    return {s.ds_Days, s.ds_Minute, s.ds_Tick};
}
bool string_to_date(const char *date, const char *time, Stamp &to)
{
    struct DateTime d = {};
    d.dat_Format = FORMAT_DOS;
    d.dat_StrDate = const_cast<STRPTR>(date);
    d.dat_StrTime = const_cast<STRPTR>(time);
    if (!StrToDate(&d))
        return false;
    to = {d.dat_Stamp.ds_Days, d.dat_Stamp.ds_Minute, d.dat_Stamp.ds_Tick};
    return true;
}
int32_t cli_number() { return reinterpret_cast<struct Process *>(find_task(nullptr))->pr_TaskNum; }
void command_name(char *to, uint32_t size)
{
    to[0] = 0;
    if (cli_number())
        GetProgramName(to, size);
}
int launch(const char *name, int32_t stack)
{
    BPTR segments = LoadSeg(name);
    if (!segments)
        return 1;
    if (CreateProc(name, 0, segments, stack))
        return 0;
    UnLoadSeg(segments);
    return 2;
}
DirLock create_dir(const char *name) { return DirLock(CreateDir(name)); }
bool execute(const char *command, File input, File output) { return Execute(command, BPTR(input), BPTR(output)); }
void delay(int32_t ticks) { Delay(ticks); }

} // namespace amos::hal
