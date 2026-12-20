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
    mov  rdi, [rsp]         ; 普通の関数と異なり_startは [rsp]の中身はargc
    lea  rsi, [rsp + 8]     ; argv. argc + sizeof(uint64_t)
    and  rsp, -16           ; call の直前で 16 バイト境界にそろえる (ABI の要求)
    call main

    movsxd  rdi, eax           ; main の戻り値を終了コードにする. 32bitを64bitレジスタに拡張しながらコピーする
    mov  rax, SYS_EXIT
    syscall                    ; 通常の関数(callで呼ばれる)と異なり呼び出し元がないためreturnで戻らずexit()で戻る
.hang:                      ; exit は戻らないはずだが、万一戻っても先へ進まない
    jmp  .hang
