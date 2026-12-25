#ifndef KERNEL_SYSCALL_NUMBERS_HPP
#define KERNEL_SYSCALL_NUMBERS_HPP

// Linux x86-64 のシステムコール番号と合わせる
namespace SyscallNo
{
constexpr int kRead         = 0;
constexpr int kWrite        = 1;
constexpr int kOpen         = 2;
constexpr int kClose        = 3;
constexpr int kDup          = 32;
constexpr int kDup2         = 33;
constexpr int kNanosleep    = 35;
constexpr int kFork         = 57;
constexpr int kExec         = 59;
constexpr int kExit         = 60;
constexpr int kWait         = 61;
constexpr int kClockGettime = 228;
} // namespace SyscallNo

#endif // KERNEL_SYSCALL_NUMBERS_HPP
