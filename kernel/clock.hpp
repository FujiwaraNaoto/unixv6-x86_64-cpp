#ifndef CLOCK_HPP
#define CLOCK_HPP

#include <cstdint>

using clockid_t = long int;

enum ClockId : int
{
    kRealtime  = 0,
    kMonotonic = 1
}; // 値は Linux の CLOCK_* と同じ
struct timespec
{
    int64_t tv_sec;
    int64_t tv_nsec;
};

int clock_gettime(clockid_t clock_id, timespec *tp); // 成功 0 / 失敗 -1

#endif // CLOCK_HPP
