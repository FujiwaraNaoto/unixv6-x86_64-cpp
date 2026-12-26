
#include "command.hpp"
#include "syscall.hpp"
#include "clock.hpp"
#include <cstdint>

const int kHour   = 3600; // seccond
const int kMinute = 60;   // second

int main(int argc, char *argv[])
{

    timespec tp;
    if (clock_gettime(ClockId::kMonotonic, &tp) < 0)
    {
        printf("error clock_gettime()\n");
        return 1;
    }
    else
    {
        uint64_t nano_second = tp.tv_sec * 1e9 + tp.tv_nsec;
        uint64_t second      = nano_second / 1e9;

        uint64_t hour = second / kHour;
        second -= hour * kHour;
        uint64_t minute = second / kMinute;
        second -= minute * kMinute;

        printf("up %02d:%02d:%02d\n", hour, minute, second);
    }
    return 0;
}
