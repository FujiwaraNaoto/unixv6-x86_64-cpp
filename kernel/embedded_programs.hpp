#ifndef KERNEL_EMBEDDED_PROGRAMS_HPP
#define KERNEL_EMBEDDED_PROGRAMS_HPP
#include <cstddef>
#include <cstdint>
#include <string_view>

// カーネルに埋め込んだユーザープログラムの ELF。
// メンバーの並びは embedded_programs.asm の program マクロと合わせる
struct EmbeddedProgram
{
    const char *name;
    // 実際のデータは [begin,end)
    const uint8_t *begin; // elfファイルの0バイト目のアドレス
    const uint8_t *end;

    size_t size() const
    {
        return static_cast<size_t>(end - begin);
    }
};
static_assert(sizeof(EmbeddedProgram) == 3 * sizeof(uint64_t));

// exec で引ける名前と ELF の対応表 [begin,end)。user/bin/*.cpp からビルド時に作られる
extern "C" const EmbeddedProgram embedded_programs_begin[];
extern "C" const EmbeddedProgram embedded_programs_end[];

// 名前に合うプログラムを返す。無ければ nullptr。
// TODO: ファイルシステムから実行ファイルを読めるようになったら、パスで引くように置き換える
inline const EmbeddedProgram *find_embedded_program(std::string_view name)
{
    for (const EmbeddedProgram *program = embedded_programs_begin; program != embedded_programs_end; program++)
    {
        if (name == program->name)
            return program;
    }
    return nullptr;
}

#endif // KERNEL_EMBEDDED_PROGRAMS_HPP
