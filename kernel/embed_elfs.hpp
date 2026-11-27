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
extern "C" const uint8_t embedded_init_elf_start[];
extern "C" const uint8_t embedded_init_elf_end[];


// exec で引ける名前と、埋め込んだ ELF の対応表。プログラムを足したらここに並べる
struct EmbeddedProgramEntry
{
    const char *name;
    EmbeddedProgram program;
};

// constexpr にはできない。end - start は別々のシンボルの引き算で、リンク時まで値が決まらないため。
// 起動時に call_global_constructors() (init/main.cpp) が size を計算する
inline const EmbeddedProgramEntry kEmbeddedPrograms[] = {
    {"hello", 
        EmbeddedProgram{
        .data =embedded_hello_elf_start,
        .size = static_cast<size_t>(embedded_hello_elf_end - embedded_hello_elf_start)}
    },
    {"init",
        EmbeddedProgram{
        .data =embedded_init_elf_start,
        .size = static_cast<size_t>(embedded_init_elf_end - embedded_init_elf_start)}
    },
};

#endif // KERNEL_EMBED_ELFS_HPP
