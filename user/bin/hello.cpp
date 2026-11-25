#include "syscall.hpp"

const char kMessage[] = "hello from user ELF\n";
int exit_code         = 7;
int call_count;

int main(int argc, char*argv[])
{
    call_count++;
    write(1, kMessage, sizeof(kMessage) - 1);
    return exit_code + call_count - 1;
}
