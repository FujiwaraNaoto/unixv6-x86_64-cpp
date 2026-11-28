#include "elfloader.hpp"
#include <optional>
#include "elf.hpp"
#include "pmm.hpp"
#include "vmm.hpp"
#include <cstring>
#include <cstdint>
#include "address.hpp"

namespace elf{

    namespace {

        template <typename T>
        T read_at(const uint8_t *image, uint64_t offset)
        {
            T value;
            memcpy(&value, image + offset, sizeof(T));
            return value;
        }


        bool load_segment(PhysicalAddress pml4, const uint8_t *image, const Elf64_Phdr &segment)
        {
            const Elf64_Addr start = segment.p_vaddr;
            const Elf64_Addr file_end = start + segment.p_filesz;
            const Elf64_Addr mem_end = start + segment.p_memsz;

            vmm::PageFlag flags = vmm::PageFlag::Present | vmm::PageFlag::User;

            if (segment.p_flags & kSegmentWrite)
            {
                flags = flags | vmm::PageFlag::Writable;
            }

            for (Elf64_Addr page = start & PAGE_MASK; page < mem_end; page += PAGE_SIZE)
            {
                if (vmm::vmm_ptr->user_virtual_to_physical(pml4, PageVirtualAddress{page}, vmm::UserAccess::Read))
                {
                    return false;
                }

                const PhysicalAddress phys = pmm::pmm_ptr->allocate();
                if (!phys)
                {
                    return false;
                }

                // 確保したページには前の持ち主のデータが残っている。ユーザーに見せないよう、先に全部消す
                auto *dest = reinterpret_cast<uint8_t *>(phys_to_virt(*phys.address));
                memset(dest, 0, PAGE_SIZE);

                // このページと [start, file_end) が重なる部分だけを写す。残りはゼロのまま (= .bss)
                const Elf64_Addr copy_start = (page > start) ? page : start;
                const Elf64_Addr copy_end   = (page + PAGE_SIZE < file_end) ? page + PAGE_SIZE : file_end;
                if (copy_start < copy_end)
                {
                    memcpy(dest + (copy_start - page), image + segment.p_offset + (copy_start - start), copy_end - copy_start);
                }

                if (!vmm::vmm_ptr->map_page_in(pml4, PageVirtualAddress{page}, phys, flags))
                {
                    pmm::pmm_ptr->free(phys);
                    return false;
                }
            }

            return true;
        }

    }

    

    std::optional<uint64_t> load(PhysicalAddress pml4, const uint8_t *image, size_t size){

        if (!pml4 || image == nullptr || size < sizeof(Elf64_Ehdr))
        {
            return std::nullopt;
        }

        const Elf64_Ehdr header = read_at<Elf64_Ehdr>(image, 0);

        for (uint16_t i = 0; i < header.e_phnum; i++)
        {
            const Elf64_Phdr segment =
                read_at<Elf64_Phdr>(image, header.e_phoff + i * sizeof(Elf64_Phdr));
            if (segment.p_type != kSegmentLoad || segment.p_memsz == 0)
                continue;
            if (!load_segment(pml4, image, segment)){
                return std::nullopt;
            }
        }
        return header.e_entry;
    }
}
