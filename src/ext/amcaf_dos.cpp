// AMCAF: the files (R067-R069, R0ac): a bank loaded from a file (WLOAD a Work bank, DLOAD a Data bank), a
// bank saved (WSAVE, DSAVE), and the DOS error of the last call.

#include "ext/amcaf.h"
#include "ext/third_party.h"
#include "hal/files.h"
#include "lib/banks.h"
#include "lib/dos.h"
#include "lib/strings.h"

#include <dos/dos.h>

using namespace amos;

namespace {

// R16b: the name given (1-128 characters) in Name1 with the current directory (Dsk.PathIt), the buffer
// of the file name for DOS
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

// R068, R067: a bank of the number (a negative one: chip memory) reserved the size of the file and read
// from it. The errors: 81 the file will not open, 24 no memory for the bank, 94 the read comes short
void load(GuestString name, int32_t number, uint16_t flags, const char *bank_name)
{
    hal::File file = hal::open(file_name(name), hal::ModeOldFile);
    if (!file)
        error(81);
    // the size: the end, then back to the start (the old position)
    hal::seek(file, 0, hal::SeekEnd);
    int32_t size = hal::seek(file, 0, hal::SeekBeginning);
    if (number < 0) {
        number = -number;
        flags |= BankChip;
    }
    ContextCursor bank = bank_reserve(uint32_t(number), flags, uint32_t(size), bank_name);
    if (!bank) {
        hal::close(file);
        error(24);
    }
    int32_t got = hal::read(file, bank_host_view(bank), size);
    hal::close(file);
    if (got != size)
        error(94);
}

// R069: the data of a bank written to a new file. The banks of sprites and icons are not allowed (the
// extension's error 4); the errors 94 the file does not open or the write falls short
void save(GuestString name, int32_t bank)
{
    ContextCursor b = decode_context_cursor(bank_or_address(bank));
    if (bank_flags(b) & (BankBobs | BankIcons))
        ext3::error(ext3::Id::amcaf, 4);
    hal::File file = hal::open(file_name(name), hal::ModeNewFile);
    if (!file)
        error(94);
    int32_t size = int32_t(peek_l(b - 20) - 16);
    int32_t put = hal::write(file, bank_host_view(b), size);
    hal::close(file);
    if (put != size)
        error(94);
}

// ---- AmigaDOS patterns (ParsePatternNoCase / MatchPatternNoCase) --------------------------------

// A pattern as the library hands it to DOS: "*" is "#?" (an empty one is "#?" too). #p is any number of p,
// (a|b) alternatives, ~p anything but p, ? any character, % nothing, [a-z] [~a] sets, ' quotes. Case does
// not matter. A pattern that does not parse is an illegal function call
struct Matcher {
    // the continuation, type-erased: each recursive call makes a new lambda, which as a template argument
    // would instantiate without end
    struct Cont {
        const void *object;
        bool (*call)(const void *, int);
        template <class L> Cont(const L &l)
            : object(&l), call([](const void *o, int pos) { return (*static_cast<const L *>(o))(pos); })
        {
        }
        bool operator()(int pos) const { return call(object, pos); }
    };

    const char *p;
    const char *p_end;
    const char *s;
    int s_len;

    static char up(char c) { return c >= 'a' && c <= 'z' ? char(c - 32) : c; }

    // the item (a single thing a # or ~ applies to) that starts at q, to where it ends; false if the
    // pattern is wrong
    bool item_end(const char *q, const char *&end) const
    {
        if (q >= p_end)
            return false;
        switch (*q) {
        case '\'':
            end = q + 2;
            return end <= p_end;
        case '(': {
            int depth = 1;
            const char *r = q + 1;
            while (r < p_end && depth) {
                if (*r == '\'')
                    r++;
                else if (*r == '(')
                    depth++;
                else if (*r == ')')
                    depth--;
                r++;
            }
            end = r;
            return depth == 0;
        }
        case '[': {
            const char *r = q + 1;
            while (r < p_end && *r != ']')
                r += *r == '\'' ? 2 : 1;
            end = r + 1;
            return r < p_end;
        }
        case '#':
        case '~': {
            const char *inner;
            if (!item_end(q + 1, inner))
                return false;
            end = inner;
            return true;
        }
        case ')':
        case '|':
            return false;
        default:
            end = q + 1;
            return true;
        }
    }

    bool valid(const char *from, const char *to, int depth = 0) const
    {
        const char *q = from;
        while (q < to) {
            if (*q == '|' || *q == ')') {
                if (*q == ')' || depth == 0)
                    return false;
                q++;
                continue;
            }
            const char *e;
            if (!item_end(q, e))
                return false;
            if (*q == '(' && !valid(q + 1, e - 1, 1))
                return false;
            q = e;
        }
        return true;
    }

    // does the sequence from..to match s[pos..], and then does k accept where it ended
    bool seq(const char *from, const char *to, int pos, Cont k) const
    {
        if (from >= to)
            return k(pos);
        const char *e;
        item_end(from, e);
        return item(from, e, pos, [&](int next) { return seq(e, to, next, k); });
    }

    bool item(const char *from, const char *to, int pos, Cont k) const
    {
        char c = *from;
        switch (c) {
        case '#': {
            const char *inner = from + 1;
            return star(inner, to, pos, k);
        }
        case '~': {
            // anything that the item does not match as a whole
            for (int end = pos; end <= s_len; end++) {
                bool matched = item(from + 1, to, pos, [&](int next) { return next == end; });
                if (!matched && k(end))
                    return true;
            }
            return false;
        }
        case '(': {
            const char *a = from + 1, *stop = to - 1;
            int depth = 0;
            const char *start = a;
            for (const char *q = a; q <= stop; q++) {
                if (q == stop || (*q == '|' && depth == 0)) {
                    if (seq(start, q, pos, k))
                        return true;
                    start = q + 1;
                    continue;
                }
                if (*q == '\'')
                    q++;
                else if (*q == '(')
                    depth++;
                else if (*q == ')')
                    depth--;
            }
            return false;
        }
        case '?':
            return pos < s_len && k(pos + 1);
        case '%':
            return k(pos);
        case '[': {
            if (pos >= s_len)
                return false;
            const char *q = from + 1;
            bool negate = false;
            if (*q == '~') {
                negate = true;
                q++;
            }
            bool in = false;
            char ch = up(s[pos]);
            while (q < to - 1) {
                char lo = *q;
                if (lo == '\'') {
                    q++;
                    lo = *q;
                }
                char hi = lo;
                if (q + 2 < to - 1 && q[1] == '-') {
                    hi = q[2];
                    q += 2;
                }
                if (ch >= up(lo) && ch <= up(hi))
                    in = true;
                q++;
            }
            return in != negate && k(pos + 1);
        }
        case '\'':
            return pos < s_len && up(s[pos]) == up(from[1]) && k(pos + 1);
        default:
            return pos < s_len && up(s[pos]) == up(c) && k(pos + 1);
        }
    }

    // any number of the item from..to, as many as fit before k accepts
    bool star(const char *from, const char *to, int pos, Cont k) const
    {
        if (k(pos))
            return true;
        const char *item_start = from;
        return item(item_start, to, pos, [&](int next) { return next > pos && star(from, to, next, k); });
    }

    bool match() const
    {
        return seq(p, p_end, 0, [&](int end) { return end == s_len; });
    }
};

// R066: Pattern Match: the library puts "*" as "#?" and gives the pattern to DOS
bool pattern_matches(GuestString pattern, GuestString text)
{
    char converted[260];
    int n = 0;
    uint16_t length = str_len(pattern);
    if (!length) {
        converted[n++] = '#';
        converted[n++] = '?';
    }
    for (uint16_t i = 0; i < length && n < 255; i++) {
        char c = char(pattern.at(i));
        if (c == '*') {
            converted[n++] = '#';
            c = '?';
        }
        converted[n++] = c;
    }
    char string[260];
    uint16_t slen = str_len(text);
    if (slen > 255)
        slen = 255;
    text.copy_to(string, 0, slen);
    Matcher m{converted, converted + n, string, slen};
    if (!m.valid(converted, converted + n))
        fon_call();
    return m.match();
}

// A new AMOS string of a C string's characters (R16e): the empty string for none
uint32_t string_of(const char *chars)
{
    uint32_t length = 0;
    while (chars[length])
        length++;
    return length ? str_from(chars, uint16_t(length)) : str_empty();
}

// ---- the directory being examined, the object last examined ------------------------------------

constexpr uint32_t FibAt = 256, LockAt = 892;

void *fib() { return ptr<void>(address(amcaf::state_at(FibAt))); }
uint32_t fib_long(uint32_t at) { return peek_l(amcaf::state_at(FibAt + at)); }
const char *fib_text(uint32_t at) { return reinterpret_cast<const char *>(amcaf::state_at(FibAt + at)); }

// R06f: the lock of the directory examined given back
void examine_stop()
{
    uint32_t lock = peek_l(amcaf::state_at(LockAt));
    if (lock) {
        hal::unlock(lock);
        poke_l(amcaf::state_at(LockAt), 0);
    }
}

// R070: the object of the name examined (into the same block as the directory's entries)
void examine_object(GuestString name)
{
    hal::DirLock lock = hal::lock(file_name(name), hal::LockShared);
    if (!lock)
        error(81);
    bool ok = hal::examine(lock, fib());
    hal::unlock(lock);
    if (!ok)
        error(94);
}

} // namespace

extern "C" {

// WLOAD name$,bank; DLOAD name$,bank: the file as a Work / Data bank (a negative number: in chip memory)
void amcaf_wload(GuestString name, int32_t bank) { load(name, bank, 0, "Work    "); }
void amcaf_dload(GuestString name, int32_t bank) { load(name, bank, BankData, "Datas   "); }

// WSAVE name$,bank; DSAVE name$,bank: the bank's data in a file
void amcaf_wsave(GuestString name, int32_t bank) { save(name, bank); }

// =DOS HASH(name$): the AmigaDOS hash of a name (case does not matter), for a table of 72
int32_t amcaf_dos_hash(GuestString name)
{
    uint16_t length = str_len(name);
    uint32_t hash = length;
    for (uint16_t i = 0; i < length; i++) {
        uint32_t c = name.at(i);
        if (c >= 'a' && c <= 'z')
            c -= 32;
        hash = (uint32_t(uint16_t(hash)) * 13 + c) & 0x7FF;
    }
    return int32_t(hash % 72);
}

// =FILENAME$(path$): what follows the last ":" or "/"
uint32_t amcaf_filename_s(GuestString path)
{
    uint16_t length = str_len(path), start = 0;
    for (uint16_t i = 0; i < length; i++) {
        uint8_t c = path.at(i);
        if (c == ':' || c == '/')
            start = uint16_t(i + 1);
    }
    uint16_t rest = uint16_t(length - start);
    if (!rest)
        return str_empty();
    StringBuilder b(rest);
    b.put(path, start, rest);
    return b.finish();
}

// =PATH$(path$): up to the last ":" (kept) or "/" (not)
uint32_t amcaf_path_s(GuestString path)
{
    uint16_t length = str_len(path), keep = 0;
    for (uint16_t i = 0; i < length; i++) {
        uint8_t c = path.at(i);
        if (c == ':')
            keep = uint16_t(i + 1);
        else if (c == '/')
            keep = i;
    }
    if (!keep)
        return str_empty();
    StringBuilder b(keep);
    b.put(path, 0, keep);
    return b.finish();
}

// =EXTPATH$(path$): the path with a "/" at its end unless it ends in ":" or "/" (or is empty)
uint32_t amcaf_extpath_s(GuestString path)
{
    uint16_t length = str_len(path);
    if (!length)
        return str_empty();
    uint8_t last = path.at(length - 1);
    if (last == '/' || last == ':') {
        StringBuilder b(length);
        b.put(path, 0, length);
        return b.finish();
    }
    StringBuilder b(uint32_t(length) + 1);
    b.put(path, 0, length);
    b.put(uint8_t('/'));
    return b.finish();
}

// =PATTERN MATCH(text$,pattern$): -1 if the text matches the AmigaDOS pattern
// (the original gives 1 for a match, not the -1 of True)
int32_t amcaf_pattern_match(GuestString text, GuestString pattern) { return pattern_matches(pattern, text) ? 1 : 0; }

// =DISK STATE(name$): the volume of the name "dev:..." looked at: bit 0 not validated or write
// protected, bit 1 in use; -1 for no disk
int32_t amcaf_disk_state(GuestString name)
{
    const char *full = file_name(name);
    const char *q = full;
    while (*q && *q != ':')
        q++;
    if (!*q)
        fon_call();
    hal::DirLock lock = hal::lock(full, hal::LockShared);
    if (!lock)
        error(81);
    alignas(4) InfoData info = {};
    bool ok = hal::info(lock, &info);
    hal::unlock(lock);
    if (!ok)
        error(94);
    if (info.id_DiskType == -1)
        return -1;
    int32_t state = info.id_DiskState == ID_VALIDATED ? 0 : 1;
    if (info.id_InUse)
        state += 2;
    return state;
}

// EXAMINE DIR name$: the entries of the directory; EXAMINE NEXT$, EXAMINE STOP, EXAMINE OBJECT name$
void amcaf_examine_dir(GuestString name)
{
    examine_stop();
    hal::DirLock lock = hal::lock(file_name(name), hal::LockShared);
    if (!lock)
        error(81);
    poke_l(amcaf::state_at(LockAt), lock);
    if (!hal::examine(lock, fib()) || int32_t(fib_long(4)) < 0) {
        examine_stop();
        error(94);
    }
}
uint32_t amcaf_examine_next_s()
{
    uint32_t lock = peek_l(amcaf::state_at(LockAt));
    if (!lock)
        fon_call();
    if (hal::examine_next(lock, fib()))
        return string_of(fib_text(8));
    examine_stop();
    return str_empty();
}
void amcaf_examine_stop() { examine_stop(); }
void amcaf_examine_object(GuestString name) { examine_object(name); }

// =OBJECT TYPE, SIZE, BLOCKS, DATE, TIME, PROTECTION, NAME$, COMMENT$ of the object last examined, or of
// the object of a name (examined first)
int32_t amcaf_object_type_0() { return int32_t(fib_long(4)); }
int32_t amcaf_object_type_1(GuestString name) { examine_object(name); return amcaf_object_type_0(); }
int32_t amcaf_object_size_0() { return int32_t(fib_long(124)); }
int32_t amcaf_object_size_1(GuestString name) { examine_object(name); return amcaf_object_size_0(); }
int32_t amcaf_object_blocks_0() { return int32_t(fib_long(128)); }
int32_t amcaf_object_blocks_1(GuestString name) { examine_object(name); return amcaf_object_blocks_0(); }
int32_t amcaf_object_date_0() { return int32_t(fib_long(132)); }
int32_t amcaf_object_date_1(GuestString name) { examine_object(name); return amcaf_object_date_0(); }
int32_t amcaf_object_time_0()
{
    return int32_t(uint32_t(peek_w(amcaf::state_at(FibAt + 138))) << 16 | peek_w(amcaf::state_at(FibAt + 142)));
}
int32_t amcaf_object_time_1(GuestString name) { examine_object(name); return amcaf_object_time_0(); }
int32_t amcaf_object_protection_0() { return int32_t(fib_long(116)); }
int32_t amcaf_object_protection_1(GuestString name) { examine_object(name); return amcaf_object_protection_0(); }
uint32_t amcaf_object_name_s_0() { return string_of(fib_text(8)); }
uint32_t amcaf_object_name_s_1(GuestString name) { examine_object(name); return amcaf_object_name_s_0(); }
uint32_t amcaf_object_comment_s_0() { return string_of(fib_text(144)); }
uint32_t amcaf_object_comment_s_1(GuestString name) { examine_object(name); return amcaf_object_comment_s_0(); }

// =OBJECT PROTECTION$(bits): "hspa" "rwed", each letter when its bit means it (the bits of rwed are
// inverted: set forbids)
uint32_t amcaf_object_protection_s(int32_t bits)
{
    StringBuilder b(8);
    for (int bit = 7; bit >= 0; bit--) {
        const char *table = "dewr----apsh";
        b.put(uint8_t((bits >> bit & 1) ? table[bit + 4] : table[bit]));
    }
    return b.finish();
}

// PROTECT OBJECT name$,bits; SET OBJECT COMMENT name$,comment$; SET OBJECT DATE name$,days,time
void amcaf_protect_object(GuestString name, int32_t bits)
{
    if (!hal::set_protection(file_name(name), bits))
        error(81);
}
void amcaf_set_object_comment(GuestString name, GuestString comment)
{
    char text[256];
    uint16_t length = str_len(comment);
    if (length > 79)
        length = 79;
    comment.copy_to(text, 0, length);
    text[length] = 0;
    if (!hal::set_comment(file_name(name), text))
        error(81);
}
void amcaf_set_object_date(GuestString name, int32_t days, int32_t time)
{
    if (!hal::set_file_date(file_name(name), days, int16_t(uint32_t(time) >> 16), int16_t(time)))
        error(81);
}

// =IO ERROR: the DOS error of the last call
int32_t amcaf_io_error() { return hal::io_error(); }
}

#if !defined(__mc68000__)
#include "runtime/bindings/ext_amcaf_dos.inc"
#endif
