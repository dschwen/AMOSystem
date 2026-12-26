// AMCAF: packed files and banks: PowerPacker's (R0ea-R0ed: "PP20", which the library left to powerpacker.library) and
// the Imploder's (R089, R08a, R176: "IMP!"), and Rnc Unpack, which does nothing in the library too.

#include "ext/amcaf.h"
#include "ext/third_party.h"
#include "hal/files.h"
#include "hal/system.h"
#include "lib/banks.h"
#include "lib/dos.h"
#include "lib/strings.h"

using namespace amos;
using namespace amos::amcaf;
using ext3::Id;

namespace {

constexpr uint32_t PP20 = 0x50503230, PX20 = 0x50583230, IMP = 0x494D5021;
constexpr uint32_t NotPacked = 8, Encrypted = 7, WrongBank = 4;     // the extension's errors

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

// Memory of the system for the length of a command
struct Buffer {
    uint8_t *at;
    uint32_t size;
};
Buffer allocate(uint32_t size)
{
    Buffer b = {static_cast<uint8_t *>(hal::allocate(size ? size : 1, 0)), size ? size : 1};
    if (!b.at)
        error(24);
    return b;
}
void release(Buffer &b) { hal::release(b.at, b.size); }

ContextCursor new_bank(int32_t number, uint32_t size)
{
    return bank_reserve(uint32_t(number < 0 ? -number : number), number < 0 ? BankChip : 0, size, "Work    ");
}

// ---- PowerPacker -----------------------------------------------------------------------------------

// The bits, from the end of the packed data backwards
struct BitsBack {
    const uint8_t *start, *at;
    uint32_t bits = 0;
    int left = 0;
    bool failed = false;
    uint32_t get(int n)
    {
        uint32_t v = 0;
        while (n--) {
            if (!left) {
                if (at == start) {
                    failed = true;
                    return 0;
                }
                bits = *--at;
                left = 8;
            }
            v = v << 1 | (bits & 1);
            bits >>= 1;
            left--;
        }
        return v;
    }
};

// ppDecrunchBuffer: size bytes at packed (a file: "PP20", four numbers of bits, the data, the length and the bits to
// skip) into length bytes at to
bool pp_unpack(const uint8_t *packed, uint32_t size, uint8_t *to, uint32_t length)
{
    BitsBack in{packed + 8, packed + size - 4};
    in.get(packed[size - 1]);
    uint8_t *out = to + length;
    while (out > to && !in.failed) {
        if (!in.get(1)) {
            uint32_t n = 1, more;
            do
                n += more = in.get(2);
            while (more == 3 && !in.failed);
            while (n--) {
                if (out == to || in.failed)
                    return !in.failed;
                *--out = uint8_t(in.get(8));
            }
            if (out == to)
                break;
        }
        uint32_t kind = in.get(2), n = kind + 2, offset;
        int bits = packed[4 + kind];
        if (kind == 3) {
            if (!in.get(1))
                bits = 7;
            offset = in.get(bits);
            uint32_t more;
            do
                n += more = in.get(3);
            while (more == 7 && !in.failed);
        } else {
            offset = in.get(bits);
        }
        if (out + offset >= to + length)
            return false;
        while (n-- && out > to) {
            out--;
            *out = out[offset + 1];
        }
    }
    return !in.failed;
}

// The packer: the data from its end, each time the longest repeat of what is after it (the nearest one), in the order
// the unpacker reads. The bits are put in from the end of the file too
struct BitsOut {
    uint8_t *at, *end;
    uint32_t count = 0;
    bool full = false;
    void put(uint32_t v, int n)
    {
        while (n--) {
            uint32_t byte = count >> 3;
            if (byte >= uint32_t(end - at)) {
                full = true;
                return;
            }
            uint8_t &b = end[-1 - int32_t(byte)];
            if (!(count & 7))
                b = 0;
            b |= uint8_t((v >> n & 1) << (count & 7));
            count++;
        }
    }
};

constexpr uint8_t Efficiency[5][4] = {{9, 9, 9, 9}, {9, 10, 10, 10}, {9, 10, 11, 11}, {9, 10, 12, 12}, {9, 10, 12, 13}};

// What is packed into bits, but the first pass only counts them: the bits to skip come first
void pp_pack(const uint8_t *from, uint32_t length, const uint8_t *bits, BitsOut &out)
{
    const uint8_t *p = from + length;
    uint32_t literals = 0;
    auto flush = [&] {
        if (!literals) {
            out.put(1, 1);
            return;
        }
        out.put(0, 1);
        uint32_t n = literals - 1;
        for (; n >= 3; n -= 3)
            out.put(3, 2);
        out.put(n, 2);
        for (uint32_t i = 1; i <= literals; i++)
            out.put(p[literals - i], 8);
        literals = 0;
    };
    while (p > from && !out.full) {
        uint32_t best = 0, where = 0;
        uint32_t reach = uint32_t(from + length - p), window = 1u << bits[3];
        if (reach > window)
            reach = window;
        for (uint32_t offset = 0; offset < reach; offset++) {
            uint32_t n = 0;
            while (p - n > from && n < 255 && p[-1 - int32_t(n)] == p[int32_t(offset) - int32_t(n)])
                n++;
            // (a short one only as far as its length allows)
            if (n > best && (n >= 5 || (n >= 2 && offset < (1u << bits[n - 2])))) {
                best = n;
                where = offset;
                if (n >= 64)
                    break;
            }
        }
        if (best < 2) {
            p--;
            literals++;
            continue;
        }
        flush();
        if (best < 5) {
            out.put(best - 2, 2);
            out.put(where, bits[best - 2]);
        } else {
            out.put(3, 2);
            bool near = where < 128 && bits[3] != 7;
            out.put(!near, 1);
            out.put(where, near ? 7 : bits[3]);
            uint32_t n = best - 5;
            for (; n >= 7; n -= 7)
                out.put(7, 3);
            out.put(n, 3);
        }
        p -= best;
    }
    if (literals)
        flush();
}

// ---- the Imploder -------------------------------------------------------------------------------------

struct Imploded {
    uint8_t *start, *end;       // the memory
    uint8_t *in;
    uint8_t bits;
    bool failed = false;

    uint8_t byte()
    {
        if (in <= start) {
            failed = true;
            return 0;
        }
        return *--in;
    }
    // (a bit is the byte's top one; its last 1 is the mark that it is used up)
    uint32_t bit()
    {
        uint32_t top = bits >> 7;
        bits = uint8_t(bits << 1);
        if (!bits) {
            uint8_t next = byte();
            bits = uint8_t(next << 1 | top);
            top = next >> 7;
        }
        return top;
    }
    uint32_t get(uint32_t n)
    {
        uint32_t v = 0;
        while (n--)
            v = v << 1 | bit();
        return v;
    }
};

// R176: the data at at (size bytes of memory there) unpacked in its place, from its end
bool implode_unpack(uint8_t *at, uint32_t size)
{
    static const uint8_t base[4] = {6, 10, 10, 18}, extra[12] = {1, 1, 1, 1, 2, 3, 3, 4, 4, 5, 7, 14};
    uint32_t length = peek_l(at + 4), data = peek_l(at + 8);
    if (length > size || data > size || size - data < 46)
        return false;
    uint8_t *tail = at + data, *out = at + length;
    // the first three longs of the data are kept after it, with the first bytes to copy, the bits and the tables
    for (int i = 0; i < 12; i += 4)
        poke_l(at + 8 - i, peek_l(tail + i));
    uint32_t copy = peek_l(tail + 12);
    uint16_t first = peek_w(tail + 16);
    uint8_t tables[28];
    for (int i = 0; i < 28; i++)
        tables[i] = tail[18 + i];
    Imploded in{at, at + size, tail - (first & 0x8000 ? 0 : 1), uint8_t(first)};
    for (;;) {
        for (; copy; copy--) {
            if (out <= at)
                return false;
            *--out = in.byte();
        }
        if (out <= at)
            return !in.failed;
        if (in.failed)
            return false;
        uint32_t n, kind;           // the bytes of the repeat - 1, its row in the tables
        if (!in.bit()) {
            n = 1;
            kind = 0;
        } else if (!in.bit()) {
            n = 2;
            kind = 1;
        } else if (!in.bit()) {
            n = 3;
            kind = 2;
        } else if (!in.bit()) {
            n = 4;
            kind = 3;
        } else {
            n = in.bit() ? uint8_t(in.byte() - 1) : in.get(3) + 5;
            kind = 3;
        }
        // the bytes to copy after it
        uint32_t more = 0, row = kind;
        if (in.bit()) {
            if (in.bit()) {
                more = base[row];
                row += 8;
            } else {
                more = 2;
                row += 4;
            }
        }
        copy = in.get(extra[row]) + more;
        // where it is
        uint32_t away = 0;
        row = kind;
        if (in.bit()) {
            if (in.bit()) {
                away = uint32_t(int32_t(int16_t(peek_w(tables + 8 + 2 * kind))));
                row += 8;
            } else {
                away = uint32_t(int32_t(int16_t(peek_w(tables + 2 * kind))));
                row += 4;
            }
        }
        uint8_t width = tables[16 + row];
        if (width > 32)
            return false;
        away += in.get(width) + 1;
        if (away > uint32_t(at + size - out) || n + 1 > uint32_t(out - at))
            return false;
        for (uint32_t i = 0; i <= n; i++) {
            out--;
            *out = out[away];
        }
    }
}

// What is packed at from into a new bank, whatever its packer: the extension's error for another one
void unpack(const uint8_t *from, uint32_t size, int32_t bank)
{
    uint32_t kind = size >= 12 ? peek_l(from) : 0;
    uint32_t length = kind == PP20 ? peek_l(from + size - 4) >> 8 : kind == IMP ? peek_l(from + 4) : 0;
    ContextCursor to = new_bank(bank, length);
    if (!to)
        error(24);
    uint8_t *out = bank_host_view(to);
    bool done;
    if (kind == PP20) {
        done = pp_unpack(from, size, out, length);
    } else {
        uint32_t room = (size > length ? size : length) + 64;
        Buffer work = allocate(room);
        for (uint32_t i = 0; i < size; i++)
            work.at[i] = from[i];
        done = implode_unpack(work.at, room);
        for (uint32_t i = 0; done && i < length; i++)
            out[i] = work.at[i];
        release(work);
    }
    if (!done)
        ext3::error(Id::amcaf, NotPacked);
}

// PPFROMDISK, IMPLODER LOAD: a file of either packer, or any other, into a bank
void load(GuestString name, int32_t bank)
{
    hal::File file = hal::open(file_name(name), hal::ModeOldFile);
    if (!file)
        error(81);
    hal::seek(file, 0, hal::SeekEnd);
    int32_t size = hal::seek(file, 0, hal::SeekBeginning);
    Buffer b = allocate(uint32_t(size));
    bool read = hal::read(file, b.at, size) == size;
    hal::close(file);
    uint32_t kind = read && size >= 12 ? peek_l(b.at) : 0;
    if (kind == PX20) {
        release(b);
        ext3::error(Id::amcaf, Encrypted);
    }
    if (!read) {
        release(b);
        error(94);
    }
    if (kind == PP20 || kind == IMP) {
        unpack(b.at, uint32_t(size), bank);
    } else if (ContextCursor to = new_bank(bank, uint32_t(size))) {
        uint8_t *out = bank_host_view(to);
        for (int32_t i = 0; i < size; i++)
            out[i] = b.at[i];
    } else {
        release(b);
        error(24);
    }
    release(b);
}

} // namespace

extern "C" {

// PPUNPACK bank To bank, IMPLODER UNPACK bank To bank (a negative number: in chip memory)
void amcaf_ppunpack(int32_t from, int32_t to)
{
    if (from == to)
        fon_call();
    ContextCursor b = decode_context_cursor(bank_or_address(from));
    if (bank_flags(b) & (BankBobs | BankIcons))
        ext3::error(Id::amcaf, WrongBank);
    uint32_t kind = peek_l(b);
    if (kind == PX20)
        ext3::error(Id::amcaf, Encrypted);
    if (kind != PP20)
        ext3::error(Id::amcaf, NotPacked);
    unpack(bank_host_view(b), bank_size(b), to);
}
void amcaf_imploder_unpack(int32_t from, int32_t to)
{
    if (from == to)
        fon_call();
    ContextCursor b = decode_context_cursor(bank_or_address(from));
    if (peek_l(b) != IMP)
        ext3::error(Id::amcaf, 2);
    // (from an address the length is not known: the data and what is after it)
    unpack(bank_host_view(b), peek_l(b + 8) + 46, to);
}

// PPFROMDISK name$,bank; IMPLODER LOAD name$,bank
void amcaf_ppfromdisk(GuestString name, int32_t bank) { load(name, bank); }
void amcaf_imploder_load(GuestString name, int32_t bank) { load(name, bank); }

// PPTODISK name$,bank[,efficiency]: 0 (fast) to 4 (the smallest file)
void amcaf_pptodisk_3(GuestString name, int32_t bank, int32_t efficiency)
{
    if (efficiency < 0 || efficiency > 4)
        efficiency = 4;
    ContextCursor b = decode_context_cursor(bank_or_address(bank));
    if (bank_flags(b) & (BankBobs | BankIcons))
        ext3::error(Id::amcaf, WrongBank);
    uint32_t length = bank_size(b);
    if (length >= 1u << 24)
        fon_call();
    const uint8_t *from = bank_host_view(b);
    // (a run of bytes that do not repeat takes a ninth more at most)
    Buffer work = allocate(length + length / 4 + 64);
    BitsOut count{work.at, work.at + work.size};
    pp_pack(from, length, Efficiency[efficiency], count);
    uint32_t skip = (32 - count.count % 32) % 32;
    BitsOut out{work.at, work.at + work.size};
    out.put(0, int(skip));
    pp_pack(from, length, Efficiency[efficiency], out);
    uint32_t bytes = out.count / 8;
    bool full = out.full;
    hal::File file = full ? hal::File{} : hal::open(file_name(name), hal::ModeNewFile);
    bool done = false;
    if (file) {
        uint8_t head[8], tail[4];
        poke_l(head, PP20);
        for (int i = 0; i < 4; i++)
            head[4 + i] = Efficiency[efficiency][i];
        poke_l(tail, length << 8 | skip);
        done = hal::write(file, head, 8) == 8 &&
               hal::write(file, work.at + work.size - bytes, int32_t(bytes)) == int32_t(bytes) &&
               hal::write(file, tail, 4) == 4;
        hal::close(file);
    }
    release(work);
    if (full)
        ext3::error(Id::amcaf, 6);
    if (!done)
        error(94);
}
void amcaf_pptodisk_2(GuestString name, int32_t bank) { amcaf_pptodisk_3(name, bank, 4); }

// RNC UNPACK bank To bank: nothing (nor in the library)
void amcaf_rnc_unpack(int32_t, int32_t) {}
}

#if !defined(__mc68000__)
#include "runtime/bindings/ext_amcaf_pack.inc"
#endif
