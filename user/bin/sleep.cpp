#include "command.hpp"
#include "syscall.hpp"
#include "clock.hpp"

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        printf("usage: sleep seconds\n");
        return 1;
    }

    int second = atoi(argv[1]);

    timespec req = {.tv_sec = second, .tv_nsec = 0};
    if (nanosleep(&req) < 0)
    {
        printf("sleep failed\n");
        return 1;
    }
    return 0;
}
