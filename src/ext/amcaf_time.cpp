// AMCAF: dates and times (R140-R14d). A date is a number of days since 1.1.1978, a time the minutes of the
// day in the high word and the 50ths of a second of the minute in the low one, as dos.library's DateStamp.

#include "core/guest_scratch.h"
#include "ext/amcaf.h"
#include "hal/files.h"
#include "lib/strings.h"

using namespace amos;

namespace {

struct Date {
    int32_t year, month, day;
};

// R142, R163: the years, then the months counted off (every fourth year a leap one). A negative number is
// in January 1978
Date date_of(int32_t days)
{
    static const uint8_t lengths[] = {0, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int32_t year = 1978, length = 365;
    while (days >= length) {
        year++;
        days -= length;
        length = year & 3 ? 365 : 366;
    }
    int32_t month = 0;
    length = 31;
    while (days >= length) {
        month++;
        days -= length;
        length = lengths[month] + (month == 1 && !(year & 3));
    }
    return {year, month + 1, int32_t((uint32_t(days) & 0xFFFFFF00) | uint8_t(days + 1))};
}

// 0 Monday to 6 Sunday
uint32_t weekday(int32_t days) { return (uint32_t(days) + 6) % 7; }

// Two digits, as the library counts them out of a byte (the tens go on past 9)
char *two_digits(char *to, uint8_t n)
{
    char tens = '0';
    for (; int8_t(n) >= 10; n -= 10)
        tens++;
    to[0] = tens;
    to[1] = char('0' + n);
    return to + 2;
}

uint32_t minutes_of(int32_t time) { return uint32_t(time) >> 16; }
uint32_t ticks_of(int32_t time) { return uint32_t(time) & 0xFFFF; }

// =Ct String, =Cd String's text, zero-terminated (false: an empty string)
bool text_of(GuestString s, char *to, size_t size)
{
    uint32_t n = s.size() < size - 1 ? s.size() : uint32_t(size - 1);
    s.copy_to(to, 0, n);
    to[n] = 0;
    return s.size() != 0;
}

} // namespace

extern "C" {

// =CURRENT DATE, =CURRENT TIME
int32_t amcaf_current_date() { return hal::date_stamp().days; }
int32_t amcaf_current_time()
{
    hal::Stamp s = hal::date_stamp();
    return int32_t(uint32_t(s.minutes) << 16 | uint16_t(s.ticks));
}

// =CD YEAR, =CD MONTH, =CD DAY, =CD WEEKDAY (1 Monday to 7 Sunday)
int32_t amcaf_cd_year(int32_t days) { return date_of(days).year; }
int32_t amcaf_cd_month(int32_t days) { return date_of(days).month; }
int32_t amcaf_cd_day(int32_t days) { return date_of(days).day; }
int32_t amcaf_cd_weekday(int32_t days) { return int32_t(weekday(days) + 1); }

// =CT HOUR, =CT MINUTE, =CT SECOND, =CT TICK
int32_t amcaf_ct_hour(int32_t time) { return int32_t(minutes_of(time) / 60); }
int32_t amcaf_ct_minute(int32_t time) { return int32_t(minutes_of(time) % 60); }
int32_t amcaf_ct_second(int32_t time) { return int32_t(ticks_of(time) / 50); }
int32_t amcaf_ct_tick(int32_t time) { return int32_t(ticks_of(time) % 50); }

// =CD DATE$(days): "Mon 05-Jan-98"
uint32_t amcaf_cd_date_s(int32_t days)
{
    static const char names[] = "MonTueWedThuFriSatSun", months[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    Date d = date_of(days);
    char text[16], *to = text;
    auto name = [&](const char *from, uint32_t n) {
        for (int i = 0; i < 3; i++)
            *to++ = from[3 * n + i];
    };
    name(names, weekday(days));
    *to++ = ' ';
    to = two_digits(to, uint8_t(d.day));
    *to++ = '-';
    name(months, uint32_t(d.month - 1));
    *to++ = '-';
    to = two_digits(to, uint8_t(d.year % 100));
    return str_from(text, uint16_t(to - text));
}

// =CT TIME$(time): "12:30:05"
uint32_t amcaf_ct_time_s(int32_t time)
{
    char text[8], *to = text;
    to = two_digits(to, uint8_t(minutes_of(time) / 60));
    *to++ = ':';
    to = two_digits(to, uint8_t(minutes_of(time) % 60));
    *to++ = ':';
    two_digits(to, uint8_t(ticks_of(time) / 50));
    return str_from(text, sizeof text);
}

// =CD STRING(a$), =CT STRING(a$): the date, the time a string says, -1 if it says none
int32_t amcaf_cd_string(GuestString s)
{
    char text[64];
    hal::Stamp stamp;
    return text_of(s, text, sizeof text) && hal::string_to_date(text, nullptr, stamp) ? stamp.days : -1;
}
int32_t amcaf_ct_string(GuestString s)
{
    char text[64];
    hal::Stamp stamp;
    if (!text_of(s, text, sizeof text) || !hal::string_to_date(nullptr, text, stamp))
        return -1;
    return int32_t(uint32_t(stamp.minutes) << 16 | uint16_t(stamp.ticks));
}
}

#if !defined(__mc68000__)
#include "runtime/bindings/ext_amcaf_time.inc"
#endif
