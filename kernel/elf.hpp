
#ifndef KERNEL_ELF_HPP
#define KERNEL_ELF_HPP

#include <cstdint>
#include "console.hpp"

// https://linuxjm.sourceforge.io/html/LDP_man-pages/man5/elf.5.html

namespace elf
{


constexpr uint8_t EI_MAGO = 0x7f;
constexpr uint8_t EI_MAG1 = 'E';
constexpr uint8_t EI_MAG2 = 'L';
constexpr uint8_t EI_MAG3 = 'F';


constexpr uint8_t kMagic[4]     = {EI_MAGO, EI_MAG1, EI_MAG2, EI_MAG3};
constexpr uint8_t kClass64      = 2; // e_ident[EI_CLASS] = ELFCLASS64
constexpr uint8_t kLittleEndian = 1; // e_ident[EI_DATA]  = ELFDATA2LSB
constexpr uint16_t kET_EXEC = 2; // e_type    = ET_EXEC (仮想メモリアドレスが絶対値として固定されている)
constexpr uint16_t kMachineX64 = 62; // e_machine = EM_X86_64

constexpr int kIdentClass = 4; // e_ident の添字 EI_CLASS
constexpr int kIdentData  = 5; // e_ident の添字 EI_DATA

constexpr uint32_t kPT_LOAD = 1; // p_type = PT_LOADのこと

// p_flags
constexpr uint32_t kSegmentExecute = 1 << 0; // PF_X
constexpr uint32_t kSegmentWrite   = 1 << 1; // PF_W
constexpr uint32_t kSegmentRead    = 1 << 2; // PF_R


constexpr int EI_NIDENT = 16;
using Elf64_Addr        = uint64_t;
using Elf64_Off         = uint64_t;

struct Elf64_Ehdr
{
    unsigned char e_ident[EI_NIDENT];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    Elf64_Addr e_entry; //最初に実行する命令の仮想アドレス
    Elf64_Off e_phoff;  // Program Headerテーブルの開始位置
    Elf64_Off e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum; // Program Header内部のエントリ(セグメント)数
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
};
static_assert(sizeof(Elf64_Ehdr) == 64);


struct Elf64_Phdr
{
    uint32_t p_type;
    uint32_t p_flags;
    Elf64_Off p_offset;
    Elf64_Addr p_vaddr;
    Elf64_Addr p_paddr;
    uint64_t p_filesz;
    uint64_t p_memsz;
    uint64_t p_align;
};
static_assert(sizeof(Elf64_Phdr) == 56);

// debug用
inline void print_elf_header(const Elf64_Ehdr &header)
{
    kernel_console->printf("e_type=%d,e_machine=%d,e_version=%d,e_entry=0x%lx,e_phoff=%lu,e_shoff=%lu,e_flags=%d,e_"
                           "ehsize=%d,"
                           "e_phentsize=%d,e_phnum=%d,e_shentsize=%d,e_shnum=%d,e_shstrndx=%d\n",
                           header.e_type,
                           header.e_machine,
                           header.e_version,
                           header.e_entry,
                           header.e_phoff,
                           header.e_shoff,
                           header.e_flags,
                           header.e_ehsize,
                           header.e_phentsize,
                           header.e_phnum,
                           header.e_shentsize,
                           header.e_shnum,
                           header.e_shstrndx);
}

inline void print_program_header(const Elf64_Phdr &header)
{
    kernel_console->printf("p_type=%d,p_flags=%d,p_offset=%lu,p_vaddr=0x%lx,p_paddr=0x%lx,p_filesz=%lu,p_memsz=%lu,p_"
                           "align=%"
                           "lu\n",
                           header.p_type,
                           header.p_flags,
                           header.p_offset,
                           header.p_vaddr,
                           header.p_paddr,
                           header.p_filesz,
                           header.p_memsz,
                           header.p_align);
};


} // namespace elf

#endif // KERNEL_ELF_HPP
