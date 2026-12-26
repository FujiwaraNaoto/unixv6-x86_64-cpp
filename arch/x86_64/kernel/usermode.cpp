#include "usermode.hpp"
#include "asm/user_entry.hpp"
#include "asm/trapframe.hpp"
#include "address.hpp"
#include "console.hpp"
#include "pmm.hpp"
#include "vmm.hpp"
#include <cstdint>
#include "process.hpp"
#include "elfloader.hpp"
#include "result.hpp"
#include <cstring>

extern "C" [[noreturn]] void enter_usermode(uint64_t entry, uint64_t user_stack);

// .user セクションの範囲 (kernel.ld が定義する)。この中だけを User 許可でマップする。
extern "C" char __user_start[];
extern "C" char __user_end[];

using namespace pmm;
using namespace vmm;

namespace usermode
{
namespace
{
// ユーザースタック (1 ページ) を確保して pml4 にマップする
bool map_user_stack(PhysicalAddress pml4)
{
    const PhysicalAddress stack_phys = pmm::pmm_ptr->allocate();
    if (!stack_phys)
    {
        return false;
    }
    // 確保したページには前の持ち主のデータが残っているので、ユーザーに見せる前に消す
    memset(reinterpret_cast<void *>(phys_to_virt(*stack_phys.address)), 0, vmm::PAGE_SIZE);
    if (!vmm_ptr->map_page_in(
            pml4, usermode::kUserStack, stack_phys, PageFlag::Present | PageFlag::Writable | PageFlag::User))
    {
        pmm_ptr->free(stack_phys);
        return false;
    }
    return true;
}

// crt0 の _start が読むスタック (System V ABI)。引数はまだ渡さないので argc = 0。
//   [rsp]      argc = 0
//   [rsp + 8]  argv[0] = nullptr (argv の終端)
//   [rsp + 16] envp[0] = nullptr (envp の終端)
// スタックのページはゼロで埋めてあるので、rsp を決めるだけでこの形になる。rsp は 16 バイト境界 (ABI の要求)。
constexpr uint64_t kExecStackPointer = usermode::kUserStack.address + vmm::PAGE_SIZE - 32;

// リング3で動き出すときの RFLAGS。IF (bit 9) と、常に 1 の予約ビット (bit 1)
constexpr uint64_t kInitialUserRflags = 0x202;

// 新しいスタックに引数を積み、_start に渡す rsp を返す。
// CR3 を新しいアドレス空間に替えた後に呼ぶこと (ユーザーの仮想アドレスに直接書くため)。
//   高  文字列 "sleep\0" "5\0"
//       envp の終端 (0)
//       argv の終端 (0)
//       argv[argc-1] ... argv[0]
//   低  argc   <- rsp (16 バイト境界)
uint64_t push_arguments(size_t argc, const char *const *argv)
{
    uint64_t string_pos = kUserStack.address + vmm::PAGE_SIZE;
    for (size_t i = 0; i < argc; i++)
        string_pos -= strlen(argv[i]) + 1;

    // argc + argv[0..argc-1] + argv の終端 + envp の終端
    const uint64_t rsp = (string_pos - (argc + 3) * sizeof(uint64_t)) & ~uint64_t{15};
    auto *slot         = reinterpret_cast<uint64_t *>(rsp);

    *slot++ = argc;
    for (size_t i = 0; i < argc; i++)
    {
        const size_t size = strlen(argv[i]) + 1;
        memcpy(reinterpret_cast<void *>(string_pos), argv[i], size);
        *slot++ = string_pos; // カーネルのバッファではなく、ユーザースタック上のアドレス
        string_pos += size;
    }
    *slot++ = 0; // argv の終端
    *slot   = 0; // envp の終端
    return rsp;
}

} // namespace

bool map_user_space(PhysicalAddress pml4)
{
    // リング3で実行するコード。書き込みは許可しない。
    for (uint64_t va = reinterpret_cast<uint64_t>(__user_start) & vmm::PAGE_MASK;
         va < reinterpret_cast<uint64_t>(__user_end);
         va += vmm::PAGE_SIZE)
    {
        const PhysicalAddress phys = vmm::vmm_ptr->virtual_to_physical(PageVirtualAddress{va});
        if (!phys)
        {
            return false;
        }
        if (!vmm_ptr->map_page_in(pml4, PageVirtualAddress{va}, phys, PageFlag::Present | PageFlag::User))
        {
            return false;
        }
    }
    return map_user_stack(pml4);
}

void enter(uint64_t entry, uint64_t user_stack)
{
    kernel_console->set_color(Color::LightGreen, Color::Black);
    kernel_console->puts("[USER] ");
    kernel_console->set_color(Color::LightGrey, Color::Black);
    kernel_console->puts("entering ring 3...\n");
    enter_usermode(entry, user_stack);
}

bool arch_enter_user(Process *self, const uint8_t *image, size_t size)
{
    const PhysicalAddress pml4 = self->page_table_root;
    const auto entry           = elf::load(pml4, image, size);
    if (!entry || !map_user_stack(pml4))
        return false;
    usermode::enter(*entry, kExecStackPointer); // argc=0 / argv・envp の終端が並ぶ位置。戻らない
    return true;
}

bool arch_enter_user(Process *self, void (*entry)())
{
    const PhysicalAddress pml4 = self->page_table_root; // x86-64 ではルートのテーブルが PML4
    if (!usermode::map_user_space(pml4))
        return false;
    usermode::enter(reinterpret_cast<uint64_t>(entry), usermode::kUserStackTop);
    return true;
}


Result<void, elf::LoadError>
arch_exec(Process *self, const uint8_t *image, size_t size, size_t argc, const char *const *argv)
{
    if (self == nullptr || self->trap_frame == nullptr)
        return elf::LoadError::kInvalidArgument;

    // 新しいアドレス空間を作り切ってから差し替える。途中で失敗しても、呼び出し元のプログラムに戻れる
    const PhysicalAddress new_pml4 = vmm_ptr->create_address_space();
    if (!new_pml4)
        return elf::LoadError::kOutOfMemory;
    const auto entry = elf::load(new_pml4, image, size);
    if (!entry)
    {
        vmm_ptr->destroy_address_space(new_pml4);
        return entry.error();
    }
    if (!map_user_stack(new_pml4))
    {
        vmm_ptr->destroy_address_space(new_pml4);
        return elf::LoadError::kOutOfMemory;
    }

    // ここから先は失敗しない。今使っているカーネルスタックはどのアドレス空間にもある上位半分にあるので、
    // CR3 を替えても実行は続く
    const PhysicalAddress old_pml4 = self->page_table_root;
    self->page_table_root          = new_pml4;
    vmm_ptr->switch_address_space(new_pml4);
    vmm_ptr->destroy_address_space(old_pml4);

    // sysret で新しいプログラムの先頭へ降りるよう、TrapFrame を作り直す。
    // 前のプログラムのレジスタは残さない
    TrapFrame *frame = self->trap_frame;
    *frame           = TrapFrame{};
    frame->rcx       = *entry;             // sysret が RIP にする
    frame->r11       = kInitialUserRflags; // sysret が RFLAGS にする
    frame->user_rsp  = push_arguments(argc, argv);
    return {};
}

} // namespace usermode
