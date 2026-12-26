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

// このカーネル独自のもの。Linux の番号と重ならないよう 1000 番台に置く
constexpr int kCanvasDraw = 1000; // キャンバス (canvas_abi.hpp) に画素の配列を写す
constexpr int kSleepTicks = 1001; // タイマー割り込み (約 100Hz) n 回ぶん寝る
constexpr int kGetTicks   = 1002; // 起動してからのタイマー割り込みの回数

} // namespace SyscallNo

#endif // KERNEL_SYSCALL_NUMBERS_HPP
