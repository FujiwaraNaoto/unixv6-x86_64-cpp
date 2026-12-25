
#include "command.hpp" // IWYU pragma: keep (自前の printf。libc と同名なので使用と認識されない)
#include "syscall.hpp"
#include "clock.hpp"
#include <cstdint>

const int kHour   = 3600; // seccond
const int kMinute = 60;   // second

int main(int argc, char *argv[])
{

    timespec tp; // NOLINT(misc-include-cleaner): 自前の timespec
    if (clock_gettime(ClockId::kMonotonic, &tp) < 0)
    {
        printf("error clock_gettime()\n"); // NOLINT(misc-include-cleaner): 自前の printf
    }
    else
    {
        uint64_t nano_second = tp.tv_sec * 1e9 + tp.tv_nsec;
        uint64_t second      = nano_second / 1e9;

        uint64_t hour = second / kHour;
        second -= hour * kHour;
        uint64_t minute = second / kMinute;
        second -= minute * kMinute;

        printf("up %02d:%02d:%02d\n", hour, minute, second); // NOLINT(misc-include-cleaner): 自前の printf
    }
    return 1;
}
