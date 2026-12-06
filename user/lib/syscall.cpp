#include "syscall.hpp"
#include "user_syscall.hpp" // ARCH ごとの syscall 命令 (user/arch/$(ARCH)/)
#include <cstddef>

std::size_t read(int fd, void *buffer, std::size_t count)
{
    return user_syscall(SyscallNo::kRead, fd, reinterpret_cast<long>(buffer), static_cast<long>(count));
}

std::size_t write(int fd, const void *buffer, std::size_t count)
{
    return user_syscall(SyscallNo::kWrite, fd, reinterpret_cast<long>(buffer), static_cast<long>(count));
}

int close(int fd)
{
    return user_syscall(SyscallNo::kClose, fd, 0, 0);
}

int fork()
{
    return user_syscall(SyscallNo::kFork, 0, 0, 0);
}

int wait(int *status)
{
    return user_syscall(SyscallNo::kWait, reinterpret_cast<long>(status), 0, 0);
}

// libc と同名なので include-cleaner が <cstdlib> を要求し、引数まで誤検出する
// NOLINTBEGIN(misc-include-cleaner)
void exit(int code)
{
    user_syscall(SyscallNo::kExit, code, 0, 0);
    while (1) // exit は戻らないが、noreturn を守るため
        ;
}
// NOLINTEND(misc-include-cleaner)

int exec(const char *path)
{
    return static_cast<int>(user_syscall(SyscallNo::kExec, reinterpret_cast<long>(path), 0, 0));
}
