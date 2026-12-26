#include "lib/syscall.hpp"
#include "command.hpp"

constexpr int kLineBufferSize = 1 << 10;
constexpr int kMaxArgs        = 16;


// NOTE: ポインタで書くと.rodataに置かれてuserからアクセスしようとして保護違反となる
static const char kEcho[]            = "echo";
static const char kCommandNotFound[] = "command not found \n";
static const char kForkFailed[]      = "fork failed\n";
static const char kBackground[]      = "&";
const char kExecCommandFailed[]      = "exec failed \n";

void shell_main()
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

        if (strcmp(argv[0], kEcho) == 0)
        {
            for (int i = 1; i < argc; i++)
            {
                if (i > 1)
                    put_char(' ');
                put(argv[i], strlen(argv[i]));
            }
            put_char('\n');
            continue;
        }
        else
        {
            char *command = argv[0];
            if (argc >= 2 && strcmp(argv[argc - 1], kBackground) == 0)
            {
                const int pid = fork();
                if (pid < 0)
                {
                    put(kForkFailed, strlen(kForkFailed));
                    continue;
                }
                else if (pid == 0)
                {

                    exec(command, argv);
                    // ここには戻ってこないはず
                    put(command, strlen(command));
                    put(kCommandNotFound, strlen(kCommandNotFound));
                    exit(127);
                }
                continue;
            }
            if (exec(command, argv) < 0)
            {
                put(kExecCommandFailed, strlen(kExecCommandFailed));
            }
        }
    }
}

int main(int /* argc */, char /* **argv */)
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
