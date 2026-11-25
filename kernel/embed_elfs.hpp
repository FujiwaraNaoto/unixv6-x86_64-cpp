


// カーネルに埋め込んだユーザープログラムの ELF (embedded_programs.asm)。
extern "C" const uint8_t embedded_hello_elf_start[];
extern "C" const uint8_t embedded_hello_elf_end[];


inline EmbeddedProgram embedded_hello_elf()
{
    return EmbeddedProgram{embedded_hello_elf_start,
                           static_cast<size_t>(embedded_hello_elf_end - embedded_hello_elf_start)};
}
