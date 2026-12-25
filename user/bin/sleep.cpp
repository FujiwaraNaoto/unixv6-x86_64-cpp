#include "command.hpp"
#include "syscall.hpp"

int main(int argc, char *argv[])
{

    timespec req = {.tv_sec = 3, .tv_nsec = 0};
    if (nanosleep(const_cast<timespec *>(&req)) < 0)
    {
        printf("sleep failed\n");
        return 1;
    }
    return 0;
}
