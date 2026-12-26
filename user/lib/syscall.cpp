#include "syscall.hpp"
#include "syscall_numbers.hpp"
#include "clock.hpp"
#include "user_syscall.hpp"
#include <cstddef>

// TODO: ユーザELFを別のファイルとして作りローダで読むようにするとELF全体をUserでマップでき
// 属性[[gnu::section(".user")]]は必要なくなる
[[gnu::section(".user")]] std::size_t read(int fd, void *buffer, std::size_t count)
{
    return user_syscall(SyscallNo::kRead, fd, reinterpret_cast<long>(buffer), static_cast<long>(count));
}

[[gnu::section(".user")]] std::size_t write(int fd, const void *buffer, std::size_t count)
{
    return user_syscall(SyscallNo::kWrite, fd, reinterpret_cast<long>(buffer), static_cast<long>(count));
}

[[gnu::section(".user")]] int close(int fd)
{
    return user_syscall(SyscallNo::kClose, fd, 0, 0);
}

[[gnu::section(".user")]] int dup(int fd)
{
    return user_syscall(SyscallNo::kDup, fd, 0, 0);
}

[[gnu::section(".user")]] int dup2(int oldfd, int newfd)
{
    return user_syscall(SyscallNo::kDup2, oldfd, newfd, 0);
}

[[gnu::section(".user")]] int open(const char *pathname, int flags)
{
    return user_syscall(SyscallNo::kOpen, reinterpret_cast<long>(pathname), flags, 0);
}


[[gnu::section(".user")]] int fork()
{
    return user_syscall(SyscallNo::kFork, 0, 0, 0);
}

[[gnu::section(".user")]] int wait(int *status)
{
    return user_syscall(SyscallNo::kWait, reinterpret_cast<long>(status), 0, 0);
}

[[gnu::section(".user")]] int exec(const char *name, char *const argv[])
{
    return user_syscall(SyscallNo::kExec, reinterpret_cast<long>(name), reinterpret_cast<long>(argv), 0);
}


// timespec は libc と同名なので、include-cleaner が <ctime> を要求する
// NOLINTBEGIN(misc-include-cleaner)
[[gnu::section(".user")]] int clock_gettime(clockid_t clocikd, timespec *tp)
{
    return user_syscall(SyscallNo::kClockGettime, reinterpret_cast<long>(clocikd), reinterpret_cast<long>(tp), 0);
}


[[gnu::section(".user")]] int nanosleep(const timespec *req)
{
    return user_syscall(SyscallNo::kNanosleep, reinterpret_cast<long>(req), 0, 0);
}
// NOLINTEND(misc-include-cleaner)

// libc と同名なので include-cleaner が <cstdlib> を要求し、引数まで誤検出する
// NOLINTBEGIN(misc-include-cleaner)
[[gnu::section(".user")]] void exit(int code)
{
    user_syscall(SyscallNo::kExit, code, 0, 0);
    while (1) // exit は戻らないが、noreturn を守るため
        ;
}

[[gnu::section(".user")]] int canvas_draw(const std::uint32_t *pixels)
{
    return static_cast<int>(user_syscall(SyscallNo::kCanvasDraw, reinterpret_cast<long>(pixels), 0, 0));
}

[[gnu::section(".user")]] void sleep_ticks(long ticks)
{
    user_syscall(SyscallNo::kSleepTicks, ticks, 0, 0);
}

[[gnu::section(".user")]] long get_ticks()
{
    return user_syscall(SyscallNo::kGetTicks, 0, 0, 0);
}


// NOLINTEND(misc-include-cleaner)
