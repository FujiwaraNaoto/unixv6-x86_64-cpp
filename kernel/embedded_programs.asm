
; NOTE: プログラムを足すときは、ここと embedded_programs.hpp の表に並べる。
BITS 64

section .rodata
GLOBAL embedded_hello_elf_start
GLOBAL embedded_hello_elf_end
GLOBAL embedded_init_elf_start
GLOBAL embedded_init_elf_end

GLOBAL embedded_uptime_elf_start
GLOBAL embedded_uptime_elf_end

GLOBAL embedded_sleep_elf_start
GLOBAL embedded_sleep_elf_end

GLOBAL embedded_echo_elf_start
GLOBAL embedded_echo_elf_end

align 16
embedded_hello_elf_start:
    incbin "build/user/bin/hello.elf" ; バイナリファイルをそのままプログラムに埋め込む
embedded_hello_elf_end:

embedded_init_elf_start:
    incbin "build/user/bin/init.elf"
embedded_init_elf_end:

embedded_uptime_elf_start:
    incbin "build/user/bin/uptime.elf"
embedded_uptime_elf_end:

embedded_sleep_elf_start:
    incbin "build/user/bin/sleep.elf"
embedded_sleep_elf_end:

embedded_echo_elf_start:
    incbin "build/user/bin/echo.elf"
embedded_echo_elf_end:
