#ifndef KERNEL_EMBEDDED_PROGRAMS_HPP
#define KERNEL_EMBEDDED_PROGRAMS_HPP
#include <optional>
#include <cstring>
#include "embed_elfs.hpp" // IWYU pragma: export (呼び出し側が EmbeddedProgram を使う)


// TODO: exec が名前で引く。ファイルシステムから読めるようになるまでの代わり
inline std::optional<EmbeddedProgram> find_embedded_program(const char *name)
{
    for (const EmbeddedProgramEntry &entry : kEmbeddedPrograms)
    {
        if (strcmp(entry.name, name) == 0)
            return entry.program();
    }
    return std::nullopt;
}

#endif // KERNEL_EMBEDDED_PROGRAMS_HPP
