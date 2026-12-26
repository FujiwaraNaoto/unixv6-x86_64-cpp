; user/bin/*.cpp から作った ELF をすべてカーネルに埋め込み、exec で引く対応表を作る。
; プログラムの一覧 (embedded_programs.inc) は Makefile が生成するので、足すときにここを直す必要はない。
BITS 64

; 表の 1 行分。並びは embedded_programs.hpp の EmbeddedProgram と合わせる
%macro program 1
    %strcat %%path "build/user/bin/", %1, ".elf"

section .rodata
%%name:
    db %1, 0
    align 16
%%begin:
    incbin %%path ; バイナリファイルをそのままプログラムに埋め込む
%%end:

section .rodata.embedded_programs
    dq %%name, %%begin, %%end
%endmacro

section .rodata.embedded_programs align=8
GLOBAL embedded_programs_begin
GLOBAL embedded_programs_end
embedded_programs_begin:

%include "embedded_programs.inc" ; program "hello" のような行が並ぶ

section .rodata.embedded_programs
embedded_programs_end:
