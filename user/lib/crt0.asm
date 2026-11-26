; crt0.asm - ユーザープログラムの入口
;
; _start -> main(argc, argv) -> exit(main の戻り値)
;
; 入口でのスタック (System V ABI。ローダがこの形に積む):
;   [rsp]          argc
;   [rsp + 8]      argv[0]
;   ...
;   [rsp + 8*argc + 8]  nullptr (argv の終端)
;
; .bss のゼロ埋めはローダがやる前提なので、ここではしない。

BITS 64

SYS_EXIT equ 60 ; syscall_numbers.hpp の SyscallNo::kExit

section .text._start
GLOBAL _start
extern main

_start:
    xor  rbp, rbp           ; スタックトレースの終端の印 (呼び出し元が無い)
    mov  rdi, [rsp]         ; argc
    lea  rsi, [rsp + 8]     ; argv
    and  rsp, -16           ; call の直前で 16 バイト境界にそろえる (ABI の要求)
    call main

    mov  rdi, rax           ; main の戻り値 (int) を終了コードにする。rax の上位 32 ビットは不定だが、カーネル (sys_exit) が int にして捨てる
    mov  rax, SYS_EXIT
    syscall
.hang:                      ; exit は戻らないはずだが、万一戻っても先へ進まない
    jmp  .hang
