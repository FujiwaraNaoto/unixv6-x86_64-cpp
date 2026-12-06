#ifndef ASM_USER_ENTRY_HPP
#define ASM_USER_ENTRY_HPP
#include <cstddef>
#include <cstdint>
struct Process;

namespace usermode
{
bool arch_enter_user(Process *self, void (*entry)());

// image (ELF ファイルの中身) を self のアドレス空間に読み込み、ユーザースタックを作ってリング3へ入る。
// 成功したら戻らない。読み込みかマップに失敗したら false を返す
// (途中までマップしたページは self のアドレス空間に残り、プロセスの回収時に返される)。
bool arch_enter_user_elf(Process *self, const uint8_t *image, size_t size);

// exec の本体。syscall の途中 (self->trap_frame がある) で呼ぶ。
// image を新しいアドレス空間に読み込み、成功したら self のアドレス空間をそれに差し替えて、古い方を解放する。
// TrapFrame を書き換えるので、syscall から戻ると新しいプログラムの先頭から動き出す。
// 失敗したら false を返し、self のアドレス空間はそのまま (呼び出し元のプログラムに -1 が返る)。
bool arch_exec(Process *self, const uint8_t *image, size_t size);
} // namespace usermode

#endif // ASM_USER_ENTRY_HPP
