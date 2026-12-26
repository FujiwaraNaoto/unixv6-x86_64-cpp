#include "command.hpp" // IWYU pragma: keep (自前の printf。libc と同名なので使用と認識されない)
#include "syscall.hpp"
#include "clock.hpp" // IWYU pragma: keep (自前の timespec。同上)

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        printf("usage: sleep seconds\n");
        return 1;
    }

    int second = atoi(argv[1]);

    timespec req = {.tv_sec = second, .tv_nsec = 0}; // NOLINT(misc-include-cleaner): 自前の timespec
    if (nanosleep(&req) < 0)
    {
        printf("sleep failed\n"); // NOLINT(misc-include-cleaner): 自前の printf
        return 1;
    }
    return 0;
}
