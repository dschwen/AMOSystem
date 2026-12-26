// Turbo Plus: the keyboard's codes, the processor, the memory, the banks loaded beside the program, Parse$
// (R016, R05a, R05b, R084, R08a, R0a7, R0a8, R0ab-R0ae, R0b4).

#include "ext/turbo.h"
#include "hal/system.h"
#include "hal/workbench.h"

using namespace amos;
using namespace amos::turbo;

namespace {

constexpr uint32_t Chip = 2, Fast = 4, Largest = 0x20000;

int32_t load_error;                                 // of the last Multi Bload, for Multi Bl Error

} // namespace

extern "C" {

// =RAW KEY(code) (R016): -1 if it is the keyboard's last one: a key's code while it is down (a key let go has
// 128 more, here below 0: code-128); =IS RAW KEY (R0ab): the last code, 0 to 255
int32_t turbo_raw_key(int32_t code) { return int16_t(code) == int8_t(hal::last_raw_key()) ? -1 : 0; }
int32_t turbo_is_raw_key() { return hal::last_raw_key(); }

// =CPU INFO (R05a): 0, 10, 20, 30 or 40; =MATH INFO (R05b): 0, 881 or 882
int32_t turbo_cpu_info()
{
    uint16_t flags = hal::processor();
    for (int bit = 3; bit >= 0; bit--)
        if (flags >> bit & 1)
            return (bit + 1) * 10;
    return 0;
}
int32_t turbo_math_info()
{
    // (exec sets both bits for a 68882: the original answers 881 then)
    uint16_t flags = hal::processor();
    return flags & 0x20 ? 882 : flags & 0x10 ? 881 : 0;
}

// WORKBENCH OPEN (R08a)
void turbo_workbench_open() { hal::open_workbench(); }

// =CHIP LARGEST, =FAST LARGEST (R0a7, R0a8): the largest free block
int32_t turbo_chip_largest() { return int32_t(hal::available_memory(Chip | Largest)); }
int32_t turbo_fast_largest() { return int32_t(hal::available_memory(Fast | Largest)); }

// DEBUG (R084): the library enters the system's debugger by an illegal instruction. There is none to enter
void turbo_debug() {}

// MULTI BLOAD file$,name$,bank (R0ac): a file as a bank with a name. The library has a process of its own load it
// while the program goes on; here it is loaded at once, so =MULTI BL ENDED (R0ae) is true at any time after it.
// MULTI BL ERROR (R0ad) raises the error there was: no file, or no memory
void turbo_multi_bload(GuestString file, GuestString name, int32_t bank)
{
    if (bank < 1 || bank > 65536)
        fon_call();
    char bank_name[9];
    uint16_t length = str_len(name);
    for (uint16_t i = 0; i < 8; i++)
        bank_name[i] = i < length ? char(name.at(i)) : ' ';
    bank_name[8] = 0;
    load_error = load_bank(file, bank, bank_name);
    if (load_error == 23)                           // (the read came short)
        load_error = 94;
}
void turbo_multi_bl_error()
{
    int32_t failed = load_error;
    load_error = 0;
    if (failed)
        error(failed);
}
int32_t turbo_multi_bl_ended() { return -1; }

// =PARSE$(text$,n,words$,otherwise) (R0b4): the place in words$ ("north|south|", each word ended by "|") of the word n
// of the text (words are parted by a space, a comma or a point); a word that is not there: `otherwise`. It is not found
// either once it is the start of a longer word of the list
int32_t turbo_parse_s(GuestString text, int32_t n, GuestString words, int32_t otherwise)
{
    if (n <= 0)
        fon_call();
    int32_t length = str_len(text), list = str_len(words);
    if (!length || !list)
        return otherwise;
    int32_t at = 0;
    for (int32_t skip = n - 1; skip > 0; skip--) {
        for (;; at++) {
            if (at >= length)
                return otherwise;
            uint8_t c = text.at(uint16_t(at));
            if (c == ' ')
                break;
            if (c == ',' || c == '.') {             // (and a space after it)
                if (at + 1 < length && text.at(uint16_t(at + 1)) == ' ')
                    at++;
                break;
            }
        }
        at++;
    }
    int32_t size = 0;
    for (; at + size < length; size++) {
        uint8_t c = text.at(uint16_t(at + size));
        if (c == ' ' || c == ',' || c == '.')
            break;
    }
    if (!size)
        return otherwise;
    int32_t word = 1;
    for (int32_t from = 0; from < list; word++) {
        int32_t same = 0;
        while (same < size && from + same < list && words.at(uint16_t(from + same)) == text.at(uint16_t(at + same)))
            same++;
        int32_t end = from + same;
        if (same == size)
            return end < list && words.at(uint16_t(end)) == '|' ? word : otherwise;
        while (end < list && words.at(uint16_t(end)) != '|')
            end++;
        from = end + 1;
    }
    return otherwise;
}
}

#if !defined(__mc68000__)
#include "runtime/bindings/ext_turbo_system.inc"
#endif
