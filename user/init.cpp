#include "lib/syscall.hpp"
#include "command.hpp"

constexpr int kLineBufferSize = 1 << 10;
constexpr int kMaxArgs        = 16;


// NOTE: ポインタで書くと.rodataに置かれてuserからアクセスしようとして保護違反となる
[[gnu::section(".user.rodata")]] static const char kEcho[]            = "echo";
[[gnu::section(".user.rodata")]] static const char kCommandNotFound[] = "command not found \n";
[[gnu::section(".user.rodata")]] static const char kForkFailed[]      = "fork failed\n";


[[noreturn, gnu::section(".user")]] void shell_main()
{
    const char prompt[] = "> ";
    char line[kLineBufferSize];
    char *argv[kMaxArgs + 1];
    int argc = 0;

    while (1)
    {
        put(prompt, 2);
        read_line(line, sizeof(line));
        argc = split(line, argv, kMaxArgs);
        if (argc == 0)
            continue;

        if (strcmp(argv[0], kEcho) == 0) // NOLINT(misc-include-cleaner): 自前の strcmp
        {
            for (int i = 1; i < argc; i++)
            {
                if (i > 1)
                    put_char(' ');
                put(argv[i], strlen(argv[i])); // NOLINT(misc-include-cleaner): 自前の strlen
            }
            put_char('\n');
            continue;
        }
        else
        {
            char *command = argv[0];
            const int pid = fork();
            if (pid < 0)
            {
                put(kForkFailed, strlen(kForkFailed));
                continue;
            }
            if (pid == 0)
            {
                exec(command);
                put(command, strlen(command));
                put(kCommandNotFound, strlen(kCommandNotFound));
                exit(127); // NOLINT(misc-include-cleaner): 自前の exit
            }

            int status = 0;
            while (wait(&status) != pid)
                continue;
        }
    }
}


[[gnu::section(".user")]] void init_main()
{
    while (1)
    { // ずっとinitでいるための無限ループ
        const long pid = fork();
        switch (pid)
        {
            case 0:
                shell_main();
                break;
            case -1:
                // error
                continue;
            default:
                break;
        }
        int status = 0;

        while (wait(&status) != pid)
        {
            continue;
        }

    } // init
}
