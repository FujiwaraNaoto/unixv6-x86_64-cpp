
#ifndef KERNEL_ELF_HPP
#define KERNEL_ELF_HPP

#include <cstdint>

// https://linuxjm.sourceforge.io/html/LDP_man-pages/man5/elf.5.html

namespace elf {


constexpr int EI_NIDENT = 16;
using Elf64_Addr = uint64_t;
using Elf64_Off = uint64_t;

// Elf64_Ehdr;
struct Elf64Header{
    unsigned char e_ident[EI_NIDENT];
    uint16_t      e_type;
    uint16_t      e_machine;
    uint32_t      e_version;
    Elf64_Addr     e_entry;
    Elf64_Off      e_phoff;
    Elf64_Off      e_shoff;
    uint32_t      e_flags;
    uint16_t      e_ehsize;
    uint16_t      e_phentsize;
    uint16_t      e_phnum;
    uint16_t      e_shentsize;
    uint16_t      e_shnum;
    uint16_t      e_shstrndx;
};
static_assert(sizeof(Elf64Header) == 64);


// Elf64_Ehdr;
struct Elf64ProgramHeader{
    uint32_t   p_type;
    uint32_t   p_flags;
    Elf64_Off  p_offset;
    Elf64_Addr p_vaddr;
    Elf64_Addr p_paddr;
    uint64_t   p_filesz;
    uint64_t   p_memsz;
    uint64_t   p_align;
};
static_assert(sizeof(Elf64ProgramHeader) == 56);

}

#endif //KERNEL_ELF_HPP
