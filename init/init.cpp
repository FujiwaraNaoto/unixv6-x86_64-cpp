#include "init.hpp"
#include "process.hpp"
#include "embedded_program.hpp"
#include "asm/user_entry.hpp"
#include <optional>
namespace InitProcess
{
void init_func(void * /*arg*/)
{
    Process *self = process::current_process();
    // init は user/bin/init.cpp を ELF にしてカーネルに埋め込んだもの
    const std::optional<EmbeddedProgram> program = find_embedded_program("init");
    if (program)
        usermode::arch_enter_user_elf(self, program->data, program->size);
}

} // namespace InitProcess
