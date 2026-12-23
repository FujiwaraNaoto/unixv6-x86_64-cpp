#ifndef ASM_USER_ENTRY_HPP
#define ASM_USER_ENTRY_HPP
#include <cstddef>
#include <cstdint>
#include "elfloader.hpp"
#include "result.hpp"
struct Process;

namespace usermode
{
bool arch_enter_user(Process *self, const uint8_t *image, size_t size);
bool arch_enter_user(Process *self, void (*entry)()); // .user セクションの関数をリング3で動かす (テスト用)
Result<void, elf::LoadError> arch_exec(Process *self, const uint8_t *image, size_t size);
} // namespace usermode

#endif // ASM_USER_ENTRY_HPP
