#include "syscall.hpp"
#include "command.hpp"

const char kMessage[] = "hello from user ELF\n";
int exit_code         = 7;
int call_count;

int main(int argc, char *argv[])
{
    call_count++;
    write(1, kMessage, sizeof(kMessage) - 1);

    for (int i = 0; i < 5; i++)
    {
        printf("%d: hello world\n", i);
    }
    return exit_code + call_count - 1;
}
