
#include <cstdint>

enum ClockId : int { kRealtime = 0, kMonotonic = 1 };  // 値は Linux の CLOCK_* と同じ
struct timespec { int64_t tv_sec; int64_t tv_nsec; };

int clock_gettime(int clock_id, timespec *ts);  // 成功 0 / 失敗 -1
