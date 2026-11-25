/* user.ld - ユーザープログラム (user/bin/*.elf) のリンカスクリプト
 *
 * カーネルの kernel.ld とは別物。低位アドレスに置く静的な ELF を作る。
 *
 * - 0x400000 から置く。fork の copy_user_pages が複製するのは PML4[0] 配下 (512GiB 未満) だけなので、
 *   低位に置けばそのまま複製の対象になる
 * - ユーザースタックは今 0x600000 の 1 ページ (usermode.hpp の kUserStack) なので、
 *   イメージがそこまで伸びないように末尾で ASSERT する
 * - セグメントはページ単位でそろえ、権限ごとに分ける (text: R+X、rodata: R、data/bss: R+W)。
 *   ローダ がページごとに User / Writable を付け分けられるようにするため
 */

OUTPUT_FORMAT(elf64-x86-64)
OUTPUT_ARCH(i386:x86-64)
ENTRY(_start)

USER_BASE  = 0x400000;
USER_LIMIT = 0x600000; /* usermode::kUserStack */

PHDRS
{
    text   PT_LOAD FLAGS(5); /* R + X */
    rodata PT_LOAD FLAGS(4); /* R     */
    data   PT_LOAD FLAGS(6); /* R + W */
}

SECTIONS
{
    . = USER_BASE;

    .text : {
        *(.text._start)      /* crt0 を先頭に置く (逆アセンブルで追いやすい) */
        *(.text .text.*)
        /* user/lib/syscall.cpp などはカーネルの .user と共用なので [[gnu::section(".user")]] が付いている */
        *(.user .user.*)
    } :text

    . = ALIGN(4096);
    .rodata : {
        *(.rodata .rodata.*)
    } :rodata

    . = ALIGN(4096);
    .data : {
        *(.data .data.*)
    } :data

    /* グローバル変数のコンストラクタは crt0 が呼ばないので、あったらリンクで止める */
    .init_array : {
        KEEP(*(.init_array .init_array.* .ctors .ctors.*))
    } :data

    /* bss はファイルに中身を持たない。ゼロで埋めるのはローダの仕事 */
    .bss : {
        *(.bss .bss.*)
        *(COMMON)
    } :data

    user_end = .;

    /DISCARD/ : {
        *(.comment)
        *(.note .note.*)
        *(.eh_frame .eh_frame_hdr)
    }
}

ASSERT(SIZEOF(.init_array) == 0, "user program has global constructors, but crt0 does not run them")
ASSERT(user_end <= USER_LIMIT, "user program overlaps the user stack at 0x600000")
