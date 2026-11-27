#ifndef KERNEL_EMBED_ELFS_HPP
#define KERNEL_EMBED_ELFS_HPP
#include <cstddef>
#include <cstdint>

struct EmbeddedProgram
{
    const uint8_t *data;
    size_t size;
};

// カーネルに埋め込んだユーザープログラムの ELF (embedded_programs.asm)。
extern "C" const uint8_t embedded_hello_elf_start[];
extern "C" const uint8_t embedded_hello_elf_end[];


inline EmbeddedProgram embedded_hello_elf()
{
    return EmbeddedProgram{embedded_hello_elf_start,
                           static_cast<size_t>(embedded_hello_elf_end - embedded_hello_elf_start)};
}

// exec で引ける名前と、埋め込んだ ELF の対応表。プログラムを足したらここに並べる
struct EmbeddedProgramEntry
{
    const char *name;
    EmbeddedProgram (*program)();
};

inline constexpr EmbeddedProgramEntry kEmbeddedPrograms[] = {
    {"hello", embedded_hello_elf},
};

#endif // KERNEL_EMBED_ELFS_HPP
