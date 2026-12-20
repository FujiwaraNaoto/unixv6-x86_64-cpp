
#include "elfloader.hpp"
#include "elf.hpp"
#include "pmm.hpp"
#include "vmm.hpp"
#include <cstring>
#include <cstdint>
#include "address.hpp"
#include "result.hpp"

using namespace vmm;
using namespace pmm;

namespace elf
{

namespace
{

// ユーザー空間は PML4[0] の配下 (512GiB) だけ。fork の複製も終了時の解放もここしか見ない。
constexpr uint64_t USER_SPACE_END = 1ULL << 39;
using Status                      = Result<void, LoadError>;


//アドレス image + offsetから sizeof(T)分だけ読み取る
template <typename T>
T read_at(const uint8_t *image, uint64_t offset)
{
    T value;
    memcpy(&value, image + offset, sizeof(T));
    return value;
}

// e_type=ET_EXEC 前提．これによりload()でp_vaddrをそのまま絶対アドレスとして使える
Status validate_header(const Elf64_Ehdr &header, size_t size)
{

    if (memcmp(header.e_ident, kMagic, sizeof(kMagic)) != 0)
    {
        return LoadError::kNotElf;
    }


    if (header.e_ident[kIdentClass] != kClass64 || header.e_ident[kIdentData] != kLittleEndian)
    {
        return LoadError::kUnsupported;
    }
    if (header.e_type != kET_EXEC || header.e_machine != kMachineX64)
    {
        return LoadError::kUnsupported;
    }

    if (header.e_phentsize != sizeof(Elf64_Phdr))
    {
        return LoadError::kBadProgramHeader;
    }

    const uint64_t table_size = static_cast<uint64_t>(header.e_phnum) * sizeof(Elf64_Phdr);
    if (header.e_phoff > size || table_size > size - header.e_phoff)
    {
        return LoadError::kBadProgramHeader;
    }
    return {};
}

bool is_valid_segment(const Elf64_Phdr &segment, size_t size)
{
    if (segment.p_filesz > segment.p_memsz)
    {
        return false;
    }
    if (segment.p_offset > size || segment.p_filesz > size - segment.p_offset)
    {
        return false;
    }

    if (segment.p_vaddr >= USER_SPACE_END || segment.p_memsz > USER_SPACE_END - segment.p_vaddr)
    {
        return false;
    }
    return true;
}


// validate_header()でET_EXECを前提としており p_vaddrをそのまま絶対仮想アドレスとしてマップする
Status load_segment(PhysicalAddress pml4, const uint8_t *image, const Elf64_Phdr &segment)
{
    const Elf64_Addr start    = segment.p_vaddr;
    const Elf64_Addr file_end = start + segment.p_filesz;
    const Elf64_Addr mem_end  = start + segment.p_memsz;

    PageFlag flags = PageFlag::Present | PageFlag::User;

    if (segment.p_flags & kSegmentWrite)
    {
        flags = flags | PageFlag::Writable;
    }

    for (Elf64_Addr page = start & PAGE_MASK; page < mem_end; page += vmm::PAGE_SIZE)
    {
        const PhysicalAddress phys = pmm_ptr->allocate();
        if (!phys)
        {
            return LoadError::kOutOfMemory;
        }

        // 確保したページには前の持ち主のデータが残っている。ユーザーに見せないよう、先に全部消す
        auto *dest = reinterpret_cast<uint8_t *>(phys_to_virt(*phys.address));
        memset(dest, 0, vmm::PAGE_SIZE);

        // p_memsz > p_fileszの時に p_memsz-p_fileszが0領域で埋められそこがbssになる
        // このページと [start, file_end) が重なる部分だけを写す。残りはゼロのまま (= .bss)
        // https://linuxjm.sourceforge.io/html/LDP_man-pages/man5/elf.5.html の PT_LOAD
        const Elf64_Addr copy_start = (page > start) ? page : start;
        const Elf64_Addr copy_end   = (page + vmm::PAGE_SIZE < file_end) ? page + vmm::PAGE_SIZE : file_end;
        if (copy_start < copy_end)
        {
            memcpy(dest + (copy_start - page), image + segment.p_offset + (copy_start - start), copy_end - copy_start);
        }

        if (!vmm_ptr->map_page_in(pml4, PageVirtualAddress{page}, phys, flags))
        {
            pmm_ptr->free(phys);
            return LoadError::kOutOfMemory;
        }
    }

    return {};
}


Status validate_elf(const Elf64_Ehdr &header, const uint8_t *image, size_t size)
{

    if (const auto result = validate_header(header, size); !result)
    {
        return result;
    }

    bool entry_is_executable = false; // e_entry が実行可能なセグメントの中にあるか
    uint64_t used_end        = 0;     // ここまでのセグメントが使うページの終わり
    for (uint16_t i = 0; i < header.e_phnum; i++)
    {
        const Elf64_Phdr segment = read_at<Elf64_Phdr>(image, header.e_phoff + i * sizeof(Elf64_Phdr));
        if (segment.p_type != kPT_LOAD || segment.p_memsz == 0)
            continue;
        if (!is_valid_segment(segment, size))
            return LoadError::kBadSegment;

        // PT_LOAD は p_vaddr の昇順に並ぶ (ELF の仕様)。前のセグメントと同じページを使うものは、
        // マップを上書きして前のページを失うので受け付けない。
        if ((segment.p_vaddr & PAGE_MASK) < used_end)
            return LoadError::kSegmentOverlap;
        const uint64_t segment_end = segment.p_vaddr + segment.p_memsz;
        used_end                   = (segment_end + vmm::PAGE_SIZE - 1) & PAGE_MASK;

        if ((segment.p_flags & kSegmentExecute) && header.e_entry >= segment.p_vaddr && header.e_entry < segment_end)
            entry_is_executable = true;
    }
    if (!entry_is_executable)
        return LoadError::kBadEntry;
    return {};
}

} // end namespace


Result<Elf64_Addr, LoadError> load(PhysicalAddress pml4, const uint8_t *image, size_t size)
{

    if (!pml4 || image == nullptr)
    {
        return LoadError::kInvalidArgument;
    }
    if (size < sizeof(Elf64_Ehdr))
    {
        return LoadError::kNotElf;
    }

    const Elf64_Ehdr header = read_at<Elf64_Ehdr>(image, 0);

    if (const auto result = validate_elf(header, image, size); !result)
    {
        return result.error();
    }


    for (uint16_t i = 0; i < header.e_phnum; i++)
    {
        const Elf64_Phdr segment = read_at<Elf64_Phdr>(image, header.e_phoff + i * sizeof(Elf64_Phdr));
        if (segment.p_type != kPT_LOAD || segment.p_memsz == 0)
            continue;

        if (const auto result = load_segment(pml4, image, segment); !result)
        {
            return result.error();
        }
    }
    return header.e_entry;
}
} // namespace elf
