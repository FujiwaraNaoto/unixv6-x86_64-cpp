#include "elfloader.hpp"
#include <optional>
#include "elf.hpp"
#include "pmm.hpp"
#include "vmm.hpp"
#include <cstring>
#include <cstdint>
#include "address.hpp"

using namespace vmm;
using namespace pmm;

namespace elf{

    namespace {

        template <typename T>
        T read_at(const uint8_t *image, uint64_t offset)
        {
            T value;
            memcpy(&value, image + offset, sizeof(T));
            return value;
        }

        bool validate_header(const Elf64_Ehdr &header,size_t size){

            // カーネルには memcmp の実体が無いので 1 バイトずつ比べる
            for(size_t i=0;i<sizeof(kMagic);i++){
                if(header.e_ident[i]!=kMagic[i]){
                    return false;
                }
            }

            if(header.e_ident[kIdentClass]!=kClass64 || header.e_ident[kIdentData]!=kLittleEndian){
                return false;
            }
            if(header.e_type!=kTypeExec || header.e_machine != kMachineX64){
                return false;
            }

            if(header.e_phentsize != sizeof(Elf64_Phdr)){
                return false;
            }
            
            const uint64_t table_size = static_cast<uint64_t>(header.e_phnum)*sizeof(Elf64_Phdr);
            return header.e_phoff <= size && table_size <= size - header.e_phoff;
        }

        bool validate_segment(const Elf64_Phdr &segment,size_t size){
            if(segment.p_filesz > segment.p_memsz){
                return false;
            }
            if(segment.p_offset > size || segment.p_filesz > size - segment.p_offset){
                return false;
            }

            return segment.p_vaddr < USER_SPACE_END && segment.p_memsz <= USER_SPACE_END - segment.p_vaddr;
        }


        bool load_segment(PhysicalAddress pml4, const uint8_t *image, const Elf64_Phdr &segment)
        {
            const Elf64_Addr start = segment.p_vaddr;
            const Elf64_Addr file_end = start + segment.p_filesz;
            const Elf64_Addr mem_end = start + segment.p_memsz;

            PageFlag flags = PageFlag::Present | PageFlag::User;

            if (segment.p_flags & kSegmentWrite)
            {
                flags = flags | PageFlag::Writable;
            }

            for (Elf64_Addr page = start & PAGE_MASK; page < mem_end; page += PAGE_SIZE)
            {
                if (vmm_ptr->user_virtual_to_physical(pml4, PageVirtualAddress{page}, UserAccess::Read))
                {
                    return false;
                }

                const PhysicalAddress phys = pmm_ptr->allocate();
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

                if (!vmm_ptr->map_page_in(pml4, PageVirtualAddress{page}, phys, flags))
                {
                    pmm_ptr->free(phys);
                    return false;
                }
            }

            return true;
        }


    }// end namespace

    

    std::optional<uint64_t> load(PhysicalAddress pml4, const uint8_t *image, size_t size){

        if (!pml4 || image == nullptr || size < sizeof(Elf64_Ehdr))
        {
            return std::nullopt;
        }

        const Elf64_Ehdr header = read_at<Elf64_Ehdr>(image, 0);

        if(!validate_header(header,size)){
            return std::nullopt;   
        }

        bool entry_is_executable = false;
        for(uint16_t i=0;i<header.e_phnum;i++){
            const Elf64_Phdr segment = read_at<Elf64_Phdr>(image, header.e_phoff + i * sizeof(Elf64_Phdr));
            if (segment.p_type != kSegmentLoad)
                continue;
            if (!validate_segment(segment, size))
                return std::nullopt;
            if ((segment.p_flags & kSegmentExecute))
                entry_is_executable = true;   
        }

        if(!entry_is_executable){
            return std::nullopt;
        }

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
