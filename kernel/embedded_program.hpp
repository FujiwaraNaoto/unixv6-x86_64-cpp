#ifndef KERNEL_EMBEDDED_PROGRAMS_HPP
#define KERNEL_EMBEDDED_PROGRAMS_HPP
#include <cstddef>
#include <cstdint>
#include <optional>
#include <cstring>

// カーネルに埋め込んだユーザープログラムの ELF (embedded_programs.asm)。
extern "C" const uint8_t embedded_hello_elf_start[];
extern "C" const uint8_t embedded_hello_elf_end[];

struct EmbeddedProgram
{
    const uint8_t *data;
    size_t size;
};

// user/bin/hello.cpp
inline EmbeddedProgram embedded_hello_elf()
{
    return EmbeddedProgram{embedded_hello_elf_start,
                           static_cast<size_t>(embedded_hello_elf_end - embedded_hello_elf_start)};
}

// TODO: exec が名前で引く。ファイルシステムから読めるようになるまでの代わり
inline std::optional<EmbeddedProgram> find_embedded_program(const char *name)
{
    struct Entry
    {
        const char *name;
        EmbeddedProgram (*program)();
    };
    const Entry table[] = {
        {"hello", embedded_hello_elf},
    };

    for (const Entry &entry : table)
    {
        // strcmp はカーネルに無いので 1 文字ずつ比べる
        if(strcmp(entry.name,name)==0)
            return entry.program();
    }
    return std::nullopt;
}

#endif // KERNEL_EMBEDDED_PROGRAMS_HPP
