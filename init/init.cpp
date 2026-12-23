#include "init.hpp"
#include "process.hpp"
#include "user_init.hpp"
#include "asm/user_entry.hpp"
#include "embedded_programs.hpp"
namespace InitProcess
{
void init_func(void * /*arg*/)
{
    Process *self = process::current_process();
    const EmbeddedProgram *program = find_embedded_program("init");
    usermode::arch_enter_user(self, program->begin,program->size());
}

} // namespace InitProcess
