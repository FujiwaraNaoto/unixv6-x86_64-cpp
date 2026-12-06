#ifndef USER_ARCH_X86_64_USER_SYSCALL_HPP
#define USER_ARCH_X86_64_USER_SYSCALL_HPP
#include "syscall_numbers.hpp" // IWYU pragma: export (呼び出し側が SyscallNo を使う)

// リング3から syscall 命令を撃つ。カーネルに降りる唯一の入口。
// ARCH ごとのファイルで、include パス (-Iuser/arch/$(ARCH)) で選ばれる。
//
// 呼び出し規約は Linux 互換 (syscall/syscall_entry.asm を参照):
//   RAX = 番号, RDI/RSI/RDX = 引数, 戻り値は RAX
// syscall 命令は RCX に戻り先 RIP、R11 に RFLAGS を入れて壊すので、clobber に並べる。
//
// always_inline にして、関数としての実体を作らない。syscall 命令は呼び出した関数の中に埋め込まれる。
// - ユーザープログラム (user/lib): 呼ぶ側は ELF の .text にある
// - カーネルのテスト (.user の経路): 呼ぶ側が [[gnu::section(".user")]] なので、命令も .user に入る
// 普通の inline だと、展開されなかったときに実体がカーネルの .text (User=0) に置かれ、
// テストがリング3から呼んで #PF になる。always_inline なら展開できないときはコンパイルエラーになる。
[[gnu::always_inline]] inline long user_syscall(long num, long a1, long a2, long a3)
{
    long ret;
    asm volatile("syscall" : "=a"(ret) : "a"(num), "D"(a1), "S"(a2), "d"(a3) : "rcx", "r11", "memory");
    return ret;
}

#endif // USER_ARCH_X86_64_USER_SYSCALL_HPP
