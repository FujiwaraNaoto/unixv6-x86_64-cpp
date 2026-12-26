#ifndef KERNEL_EMBEDDED_PROGRAMS_HPP
#define KERNEL_EMBEDDED_PROGRAMS_HPP
#include <cstddef>
#include <cstdint>
#include <string_view>

// カーネルに埋め込んだユーザープログラムの ELF
extern "C" const uint8_t embedded_hello_elf_start[];
extern "C" const uint8_t embedded_hello_elf_end[];
extern "C" const uint8_t embedded_init_elf_start[];
extern "C" const uint8_t embedded_init_elf_end[];
extern "C" const uint8_t embedded_uptime_elf_start[];
extern "C" const uint8_t embedded_uptime_elf_end[];
extern "C" const uint8_t embedded_sleep_elf_start[];
extern "C" const uint8_t embedded_sleep_elf_end[];
extern "C" const uint8_t embedded_echo_elf_start[];
extern "C" const uint8_t embedded_echo_elf_end[];


struct EmbeddedProgram
{
    std::string_view name;
    // 実際のデータは [begin,end)
    const uint8_t *begin; // elfファイルの0バイト目のアドレス
    const uint8_t *end;

    size_t size() const
    {
        return static_cast<size_t>(end - begin);
    }
};

// exec で引ける名前と ELF の対応表。プログラムを足したらここに並べる
inline constexpr EmbeddedProgram kEmbeddedPrograms[] = {
    {"hello", embedded_hello_elf_start, embedded_hello_elf_end},
    {"init", embedded_init_elf_start, embedded_init_elf_end},
    {"uptime", embedded_uptime_elf_start, embedded_uptime_elf_end},
    {"sleep", embedded_sleep_elf_start, embedded_sleep_elf_end},
    {"echo", embedded_echo_elf_start, embedded_echo_elf_end},
};

// 名前に合うプログラムを返す。無ければ nullptr。
// TODO: ファイルシステムから実行ファイルを読めるようになったら、パスで引くように置き換える
inline const EmbeddedProgram *find_embedded_program(std::string_view name)
{
    for (const EmbeddedProgram &program : kEmbeddedPrograms)
    {
        if (program.name == name)
            return &program;
    }
    return nullptr;
}

#endif // KERNEL_EMBEDDED_PROGRAMS_HPP
