#pragma once
#include <stddef.h>
typedef long time_t; typedef unsigned long clock_t;
struct tm { int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst; long tm_gmtoff; char* tm_zone; };
#ifdef __cplusplus
extern "C" {
#endif
time_t time(time_t*); struct tm* localtime(const time_t*); struct tm* localtime_r(const time_t*, struct tm*); size_t strftime(char*, size_t, const char*, const struct tm*); clock_t clock(void); time_t mktime(struct tm*);
#ifdef __cplusplus
}
#endif
