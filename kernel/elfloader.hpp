#ifndef KERNEL_ELF_LOADER_HPP
#define KERNEL_ELF_LOADER_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include "address.hpp"

namespace elf
{

// メモリ上の ELF 実行ファイル [image, image + size) を検証し、PT_LOAD セグメントを
// pml4 のユーザー空間に配置する。成功したらエントリポイントの仮想アドレスを返す。
// 形式が不正か、物理メモリが足りなければ nullopt。
//
// - pml4 は、ELF を置く範囲に何もマップされていないアドレス空間であること (既存のマップは調べない)。
// - 失敗したとき、途中までマップしたページは残る。呼び出し側が destroy_address_space() で pml4 ごと片付ける。
// - ユーザースタックは用意しない。
[[nodiscard]] std::optional<uint64_t> load(PhysicalAddress pml4, const uint8_t *image, size_t size);

} // namespace elf

#endif // KERNEL_ELF_LOADER_HPP
