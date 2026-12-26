#ifndef KERNEL_ELF_LOADER_HPP
#define KERNEL_ELF_LOADER_HPP

#include <cstddef>
#include <cstdint>
#include "address.hpp"
#include "result.hpp"
#include "elf.hpp"
namespace elf
{

// load() が失敗した理由
enum class LoadError : uint8_t
{
    kInvalidArgument,  // pml4 か image が無効
    kNotElf,           // ELF ファイルではない (ヘッダより短いものも含む)
    kUnsupported,      // ELF だが、このカーネルでは動かせない (32bit、PIE、別の CPU 用など)
    kBadProgramHeader, // プログラムヘッダの表がファイルに収まらないか、1 個の大きさが違う
    kBadSegment,       // セグメントがファイルかユーザー空間に収まらない
    kSegmentOverlap,   // セグメント同士が同じページを使う
    kBadEntry,         // エントリポイントが実行可能なセグメントの中に無い
    kOutOfMemory,      // 物理メモリが足りない
};

// メモリ上の ELF 実行ファイル [image, image + size) を検証し、PT_LOAD セグメントを
// pml4 のユーザー空間に配置する。成功したらエントリポイントの仮想アドレスを返す。
// 失敗したら理由を LoadError で返す。
//
// - pml4 は、ELF を置く範囲に何もマップされていないアドレス空間であること (既存のマップは調べない)。
// - 失敗したとき、途中までマップしたページは残る。呼び出し側が destroy_address_space() で pml4 ごと片付ける。
// - ユーザースタックは用意しない。
// 一独立コード(e_type=ET_EXEC)を前提にしておりp_vaddrをそのまま絶対アドレスとして使える
Result<Elf64_Addr, LoadError> load(PhysicalAddress pml4, const uint8_t *image, size_t size);

} // namespace elf

#endif // KERNEL_ELF_LOADER_HPP
