#pragma once

#include <stdint.h>

// The Chinese calendar's years from CHINESE_FIRST_YEAR on (tools/make_chinese_months.py).
#define CHINESE_FIRST_YEAR 2019
#define CHINESE_YEARS 42

struct ChineseYear
{
    int32_t firstDay;     // the new year's day, days since 1970-01-01
    uint16_t longMonths;  // bit i: the year's month i (the leap month counted in its place) has 30 days, else 29
    uint8_t leapMonth;    // the leap month follows the month of this number, 0: none
};

#ifdef __cplusplus
extern "C"
#else
extern
#endif
const struct ChineseYear chineseYears[CHINESE_YEARS];
