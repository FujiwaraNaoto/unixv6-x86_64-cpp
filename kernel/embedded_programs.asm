; embedded_programs.asm - ユーザープログラムの ELF を、カーネルのイメージに丸ごと埋め込む
;
; ファイルシステムから実行ファイルを読めるようになるまでの間、ローダに渡す ELF をここから取る。
; パスは make を実行するディレクトリ (リポジトリの直下) からの相対。
; Makefile がこの .o を build/user/bin/*.elf に依存させているので、ELF を作り直すと埋め込み直される。

BITS 64

section .rodata
GLOBAL embedded_hello_elf_start
GLOBAL embedded_hello_elf_end
GLOBAL embedded_init_elf_start
GLOBAL embedded_init_elf_end

align 16
embedded_hello_elf_start:
    incbin "build/user/bin/hello.elf"
embedded_hello_elf_end:

align 16
embedded_init_elf_start:
    incbin "build/user/bin/init.elf"
embedded_init_elf_end:
