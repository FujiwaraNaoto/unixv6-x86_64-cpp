; boot.asm - Multiboot2 ヘッダ + x86-64 エントリポイント
; GRUB が本ファイルをロードし、64-bit long mode へ移行する

BITS 32

; 高位仮想オフセット (この値を引くと物理アドレスになる) high-half kernel の仮想アドレスは 0xFFFFFFFF80000000 から始まる上のアドレス空間に配置される。リンカがこの値を加えたアドレスを焼き込むので、低位で実行中のブートコードは物理アドレスに変換するためにこの値を引く必要がある。
KERNEL_VMA equ 0xFFFFFFFF80000000

; リンカが高位アドレスを付けるので、低位で使うシンボルは
; (シンボル - KERNEL_VMA) で物理アドレスに変換する
%define PHYS(x) ((x) - KERNEL_VMA)


; ─── Multiboot2 マジック定数 ───────────────────────────────────────
MB2_MAGIC    equ 0xE85250D6
MB2_ARCH     equ 0           ; i386/x86
MB2_HDRLEN   equ (mb2_end - mb2_start)
MB2_CHECKSUM equ -(MB2_MAGIC + MB2_ARCH + MB2_HDRLEN) & 0xFFFFFFFF


; --- Paging/ Long Mode 関連ビット ---

PAGE_PRESENT  equ (1 << 0)  ; ページが存在する
PAGE_WRITABLE equ (1 << 1)  ; 書き込み可能
PAGE_USER     equ (1 << 2)  ; ユーザーモード

CR4_PAE      equ (1 << 5)  ; Physical Address Extension
CR0_PAGING   equ (1 << 31) ; ページング有効化
CR0_PROTECT  equ (1 << 0)  ; 保護モード有効

IA32_EFER_MSR equ 0xC0000080
EFER_LME      equ (1 << 8)  ; Long Mode Enable



section .multiboot2
ALIGN 8
mb2_start:
    dd MB2_MAGIC
    dd MB2_ARCH
    dd MB2_HDRLEN
    dd MB2_CHECKSUM
    ; 終端タグ (type=0, flags=0, size=8)
    dw 0
    dw 0
    dd 8
mb2_end:

; ─── 初期スタック (16 KiB) ────────────────────────────────────────
section .bss
ALIGN 16
stack_bottom:
    resb 16384
stack_top:

; ─── GDT (64-bit 用) ──────────────────────────────────────────────
; NOTE: This is the minimal GDT at boot. It will be rebuilt with user segments + TSS in kernel_main.
section .rodata
ALIGN 8
; ローカルラベル (.xxx) は直前の非ローカルラベル GDT にぶら下がり、
; 外からは GDT.code のように参照できる。セレクタ = GDT.xxx - GDT。
GDT:   dq 0x00_0000_000000_0000 ; NULL ディスクリプタ (8byte)
.code: dq 0x00_2098_000000_0000 ; 0x08 64-bit コード: E(43bit目 実行可能コードセグメント) | S(44bit目 システムではなく通常のコード/データ) | P(47bit目 有効) | L(53bit目 64-bitコード)
                                ;      (= (1<<43)|(1<<44)|(1<<47)|(1<<53))
.data: dq 0x00_0092_000000_0000 ; 0x10 データ: W(41bit目 書き込み可能) | S(44bit目 システムではなく通常のコード/データ) | P(47bit目 有効)
                                ;      (= (1<<41)|(1<<44)|(1<<47))
.end:

GDTR:  dw GDT.end - GDT - 1     ; limit (GDTR は非ローカルラベルなので .end ではなく GDT.end と書く)
       dq GDT                   ; base: リンカは高位アドレスを入れる (移行後の再ロード用)

; 低位ブート時用の物理アドレス版 GDTR
GDTR_PHYS: dw GDT.end - GDT - 1
           dq PHYS(GDT)


; ─── 初期ページテーブル (identity map 0-2MiB) ─────────────────────
section .bss
ALIGN 4096
pml4_table: resb 4096
pdpt_table:  resb 4096
pd_table:    resb 4096
pt_table:    resb 4096 ; 2MiB page table  8byte * 512entries = 4096 bytes

; 高位カーネルマップ用
pdpt_high:   resb 4096
pd_high:     resb 4096
; direct map 用 (段階2で使うが先に確保)
pdpt_direct: resb 4096
pd_direct:   resb 4096 ;direct map 用のPD (2MiBページx512 = 1GiB)

; ─── 32-bit スタートアップ ────────────────────────────────────────
section .text
GLOBAL _start
_start:
    ; GRUBから: eax=Multiboot2マジック, ebx=情報構造体アドレス
    mov edi, eax        ; 後でカーネルに渡すため保存
    mov esi, ebx

    ; スタックも物理アドレスで設定 (まだ低位実行中)
    mov esp, PHYS(stack_top)

    ; ページテーブル構築
    call setup_paging

    ; long mode 有効化
    call enable_long_mode

    ; 64-bit GDT ロード
    lgdt [PHYS(GDTR_PHYS)]

    ; 64-bit コードセグメントへジャンプ
    jmp GDT.code - GDT:PHYS(long_mode_entry)

; ─── ページテーブル設定 ───────────────────────────────────────────
setup_paging:
    ; PML4[0] → PDPT
    ; ─── 低位 identity map (PML4[0], ブート実行用) ───
    mov eax, PHYS(pdpt_table)
    or  eax, 0x3        ; Present(bit0) + Writable(bit1)
    mov [PHYS(pml4_table)], eax

    ; PDPT[0] → PD
    mov eax, PHYS(pd_table)
    or  eax, 0x3
    mov [PHYS(pdpt_table)], eax

    ; PD[0] → PT (巨大ページフラグなし)
    mov eax, PHYS(pt_table)
    or  eax, 0x3          ; Present + Writable
    mov [PHYS(pd_table)], eax

    ; PT[0..511] → 物理アドレス 0x0000 〜 0x1FF000 (各4KiB)
    mov ecx, 0             ; ループカウンタ
.pt_loop:
    mov eax, ecx
    shl eax, 12            ; index × 4096 = 物理アドレス
    or  eax, 0x3           ; Present + Writable
    mov [PHYS(pt_table) + ecx*8], eax
    inc ecx
    cmp ecx, 512
    jl  .pt_loop

    ; ─── 高位カーネルマップ (0xFFFFFFFF80000000) ───
    ; 0xFFFFFFFF80000000 の分解:
    ;   PML4 index = 511
    ;   PDPT index = 510
    ;   PD   index = 0
    ; PML4[511] → pdpt_high
    mov eax, PHYS(pdpt_high)
    or  eax, 0x3
    mov [PHYS(pml4_table) + 511*8], eax

    ; PDPT[510] → pd_high
    mov eax, PHYS(pd_high)
    or  eax, 0x3
    mov [PHYS(pdpt_high) + 510*8], eax
    ; PD[0] → 同じ pt_table を再利用 (物理0-2MiB を高位にマップ)
    mov eax, PHYS(pt_table)
    or  eax, 0x3
    mov [PHYS(pd_high) + 0*8], eax

    ; ---direct map (0xFFFF800000000000) ---
    ; PML4[256] → pdpt_direct
    mov eax, PHYS(pdpt_direct)
    or  eax, 0x3
    mov [PHYS(pml4_table) + 256*8], eax

    ; PDPT[0] -> pd_direct
    mov eax, PHYS(pd_direct)
    or  eax, 0x3
    mov [PHYS(pdpt_direct) + 0*8], eax

    ; PD[0..511] -> 2MiB巨大ページで物理0-1GiBをdirect map
    mov ecx, 0
.direct_loop:
    mov eax, ecx
    shl eax, 21            ; index × 2MiB = 物理
    or  eax, 0x83          ; Present + Writable + PS
    mov [PHYS(pd_direct) + ecx*8], eax
    inc ecx
    cmp ecx, 512
    jl  .direct_loop

    ; CR3 ← PML4
    mov eax, PHYS(pml4_table)
    mov cr3, eax
    ret

; ─── Long Mode 有効化 ─────────────────────────────────────────────
enable_long_mode:
    ; PAE(= Physical Address Extension) を有効化
    mov eax, cr4
    or  eax, CR4_PAE
    mov cr4, eax

    ; EFER.LME(= Long Mode Enable) セット
    mov ecx, IA32_EFER_MSR
    rdmsr
    or  eax, EFER_LME
    wrmsr

    ; ページングと保護モード有効化. CR0に PG(=Paging bit31) + PE(=Protection Enable bit0) をセットする
    mov eax, cr0
    or  eax, CR0_PAGING | CR0_PROTECT
    mov cr0, eax
    ret

; ─── 64-bit エントリ ──────────────────────────────────────────────
BITS 64
long_mode_entry:
    ; まだ低位で実行中。データセグメントを設定
    mov ax, GDT.data - GDT
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    ; ─── 高位アドレスへジャンプ ───
    ; 高位の higher_half_entry のアドレスを取得して jmp
    ; ここまでは物理 (低位) アドレスで実行中。RIP を高位に移す。
    ;
    ; なぜ rax を経由するのか:
    ;   `jmp higher_half_entry` と直接書くと、x86-64 の直接 near jmp は
    ;   rel8/rel32 (次命令からの相対距離) しか形式が無いため、
    ;   NASM は「+N バイト先」という差分を焼き込む。この差分は
    ;   long_mode_entry と higher_half_entry が同一 .text 内にある以上
    ;   リンカが高位アドレスを割り当てても変わらないので、低位で実行中に
    ;   踏むと 低位RIP + 差分 = 低位のまま となり高位へ移れない。
    ;   (そもそも 0x100000 → 0xFFFFFFFF80100000 は rel32 の ±2GiB 外)
    ;
    ;   64-bit 絶対アドレスへ飛ぶには間接 jmp (FF /4) しか無く、
    ;   その値は imm64 を取れる唯一の命令 mov r64, imm64 で用意する。
    ;   この即値はオブジェクト中では 0 で空けられ、リンカが再配置
    ;   (R_X86_64_64) により最終仮想アドレス 0xFFFFFFFF801010xx を書き込む。
    ;
    ; 前提: この瞬間は低位 identity map (命令フェッチ用) と高位マップ
    ;       (ジャンプ先用) の両方が有効。setup_paging で両方張ってある。
    mov rax, higher_half_entry   ; リンカが絶対アドレス(高位)を即値に埋める
    jmp rax                      ; 間接 jmp: RIP ← rax で高位に移る


; ─── 以降は高位アドレスで実行 ───
higher_half_entry:
    ; スタックを高位アドレスに切り替え
    mov rsp, stack_top            ; 高位アドレス (リンカ値そのまま)

    ; ─── GDTR を高位アドレス版へ張り替える ───
    ; ブート時は lgdt [GDTR_PHYS] で「物理(低位)アドレス」を GDTR に
    ; 入れてある。GDTR に入るのは linear address なので、低位マップを外すと
    ; CPU が GDT を読めなくなる (割り込みの CS ロードで #PF → #DF → トリプル
    ; フォルト)。GDTR の base はリンカが高位アドレスを埋めているので、
    ; identity map を消す前にこちらへ差し替えておく。
    ; セグメントの中身は同じなので、CS/SS の再ロードは不要。
    mov rax, GDTR
    lgdt [rax]

    ; ─── 低位 identity map (PML4[0]) の撤去 ───
    ; RIP もスタックも高位に移った時点で、低位マップを使う物はもう無い。
    ;   - カーネルのコード/データ/スタック : 高位マップ (PML4[511])
    ;   - 物理メモリ (ページテーブル, VGA, multiboot情報) : direct map (PML4[256])
    ; 残したままだと、低位VA はユーザ空間として使う領域なのに
    ; カーネルの物理 0-2MiB が User=0 で見えてしまい、
    ; プロセスごとの PML4[0] 分離も NULL 参照の検出もできない。
    ;
    ; pml4_table は .bss (物理 0-2MiB 内) にあるので高位マップ経由で書ける。
    ; mov r64, imm64 でリンカが埋めた高位アドレスを使う。
    mov rax, pml4_table
    mov qword [rax], 0

    ; cr3=control register 3 = 現在有効なページテーブルのルート(PML4)のphysical addressを指す。
    ; cr3を再ロードするとTLBがクリアされるので、低位マップのTLBエントリを捨てることができる
    mov rax, cr3
    mov cr3, rax

    ; Multiboot情報のポインタは物理 (低位) なので、
    ; そのまま kernel_main に渡す (kernel_main側でdirect map経由で読む)
    ; edi/esi は _start で保存済み

    ; カーネル main へ
    extern kernel_main
    call kernel_main

    ; カーネルが返ってきた場合は停止
.halt:
    cli
    hlt
    jmp .halt
