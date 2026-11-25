#include "usermode.hpp"
#include "asm/user_entry.hpp"
#include "address.hpp"
#include "vga.hpp"
#include "console.hpp"
#include "pmm.hpp"
#include "vmm.hpp"
#include <cstdint>
#include "process.hpp"
#include "elf.hpp"
#include <cstring>
#include "elfloader.hpp"

extern "C" [[noreturn]] void enter_usermode(uint64_t entry, uint64_t user_stack);

// .user セクションの範囲 (kernel.ld が定義する)。この中だけを User 許可でマップする。
extern "C" char __user_start[];
extern "C" char __user_end[];

namespace usermode
{

bool map_user_space(PhysicalAddress pml4)
{
    // リング3で実行するコード。書き込みは許可しない。
    for (uint64_t va = reinterpret_cast<uint64_t>(__user_start) & PAGE_MASK;
         va < reinterpret_cast<uint64_t>(__user_end);
         va += PAGE_SIZE)
    {
        const PhysicalAddress phys = vmm::vmm_ptr->virtual_to_physical(PageVirtualAddress{va});
        if (!phys)
        {
            return false;
        }
        if (!vmm::vmm_ptr->map_page_in(
                pml4, PageVirtualAddress{va}, phys, vmm::PageFlag::Present | vmm::PageFlag::User))
        {
            return false;
        }
    }

    const PhysicalAddress stack_phys = pmm::pmm_ptr->allocate();
    if (!stack_phys)
    {
        return false;
    }
    if (!vmm::vmm_ptr->map_page_in(pml4,
                                   usermode::kUserStack,
                                   stack_phys,
                                   vmm::PageFlag::Present | vmm::PageFlag::Writable | vmm::PageFlag::User))
    {
        pmm::pmm_ptr->free(stack_phys);
        return false;
    }
    return true;
}


bool map_user_stack(PhysicalAddress pml4)
{
    const PhysicalAddress stack_phys = pmm::pmm_ptr->allocate();
    if (!stack_phys)
    {
        return false;
    }
    // 確保したページには前の持ち主のデータが残っているので、ユーザーに見せる前に消す
    memset(reinterpret_cast<void *>(phys_to_virt(*stack_phys.address)), 0, PAGE_SIZE);
    if (!vmm::vmm_ptr->map_page_in(pml4,
                                   usermode::kUserStack,
                                   stack_phys,
                                   vmm::PageFlag::Present | vmm::PageFlag::Writable | vmm::PageFlag::User))
    {
        pmm::pmm_ptr->free(stack_phys);
        return false;
    }
    return true;
}



bool arch_enter_user(Process *self, void (*entry)())
{
    const PhysicalAddress pml4 = self->page_table_root; // x86-64 ではルートのテーブルが PML4
    if (!usermode::map_user_space(pml4))
        return false;
    enter_usermode(reinterpret_cast<uint64_t>(entry), usermode::kUserStackTop);
    return true;
}


namespace
{
// crt0 の _start が読む形 (System V ABI) のスタック。引数はまだ渡さないので argc = 0。
//   [rsp]      argc = 0
//   [rsp + 8]  argv[0] = nullptr (argv の終端)
//   [rsp + 16] envp[0] = nullptr (envp の終端)
// スタックのページはゼロで埋めてあるので、rsp を決めるだけで全部 0 になっている。
// _start の時点で rsp は 16 バイト境界 (ABI の要求)。
constexpr uint64_t kElfStackPointer = usermode::kUserStack.address + PAGE_SIZE - 32;

// RFLAGS の初期値。IF (bit 9) と、常に 1 の予約ビット (bit 1)
constexpr uint64_t kInitialUserRflags = 0x202;
} // namespace



bool arch_enter_user_elf(Process *self, const uint8_t *image, size_t size)
{
    const PhysicalAddress pml4         = self->page_table_root;
    const std::optional<uint64_t> entry = elf::load(pml4, image, size);
    if (!entry)
        return false;
    if (!map_user_stack(pml4))
        return false;

    enter_usermode(*entry, kElfStackPointer);
    return true;
}




bool arch_exec(Process *self, const uint8_t *image, size_t size)
{
    if (self == nullptr || self->trap_frame == nullptr)
        return false;

    // 新しいアドレス空間を作り切ってから差し替える。途中で失敗しても、呼び出し元のプログラムに戻れる
    const PhysicalAddress new_pml4 = vmm::vmm_ptr->create_address_space();
    if (!new_pml4)
        return false;
    const std::optional<uint64_t> entry = elf::load(new_pml4, image, size);
    if (!entry || !map_user_stack(new_pml4))
    {
        vmm::vmm_ptr->destroy_address_space(new_pml4);
        return false;
    }

    // ここから先は戻れない。今動いているのはカーネルスタック (どのアドレス空間にもある上位半分) なので、
    // CR3 を替えても実行は続く
    const PhysicalAddress old_pml4 = self->page_table_root;
    self->page_table_root          = new_pml4;
    vmm::vmm_ptr->switch_address_space(new_pml4);
    vmm::vmm_ptr->destroy_address_space(old_pml4);

    // sysret で新しいプログラムの先頭へ戻るよう、TrapFrame を作り直す。
    // 前のプログラムのレジスタが見えないよう、ほかは全部 0 にする (rax は handle_syscall が戻り値 0 を入れる)
    TrapFrame *frame = self->trap_frame;
    *frame           = TrapFrame{};
    frame->rcx       = *entry;             // sysret が RIP にする
    frame->r11       = kInitialUserRflags; // sysret が RFLAGS にする
    frame->user_rsp  = kElfStackPointer;
    return true;
}

} // namespace usermode


