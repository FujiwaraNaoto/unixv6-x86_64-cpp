# コンパイラはバージョンまで明示して固定する。素の g++ だとディストリ既定の
# バージョンになり、手元と CI で別物になる (Ubuntu 22.04 は 11、24.04 は 13)
CC       = g++-13
LD       = ld
NASM     = nasm
GRUB     = grub-mkrescue
QEMU     = qemu-system-x86_64

# -nostdinc で標準インクルードを切った上で、libstdc++ の C++ ヘッダ
# (<array> など) を使うために必要なパスだけを -isystem で足す。
# バージョン/ターゲットはコンパイラから取得してハードコードを避ける。
# (g++-13 が無いホストで docker-* を使うときに毎回エラーが出ないよう stderr は捨てる)
GCC_VER    := $(shell $(CC) -dumpversion 2>/dev/null)
GCC_TRIPLE := $(shell $(CC) -dumpmachine 2>/dev/null)
STD_INC    = -isystem /usr/include/c++/$(GCC_VER) \
             -isystem /usr/include/$(GCC_TRIPLE)/c++/$(GCC_VER) \
             -isystem /usr/lib/gcc/$(GCC_TRIPLE)/$(GCC_VER)/include \
             -isystem /usr/include/$(GCC_TRIPLE) \
             -isystem /usr/include

# ─── ビルド構成の切り替え (通常 / テスト) ─────────────────────────
# TESTS=1 のとき tests/ 以下を一緒にコンパイルし、-DENABLE_TESTS で
# kernel_main から tests::run_all() を呼ぶ。既定 (TESTS=0) では tests/ は
# 1 つもコンパイルされず、カーネルは初期化して hlt ループに入るだけになる。
#
#   make         … 通常カーネル       build/kernel/ + unixv6.iso
#   make tests   … テスト入りを起動   build/tests/  + unixv6-tests.iso
#
# 生成物のディレクトリと ISO 名を分けてあるので、両者を行き来しても
# make clean は不要 (フラグの違う .o が混ざらない)。
TESTS ?= 0

ifeq ($(TESTS),1)
  BUILD_NAME = tests
  TEST_FLAGS = -DENABLE_TESTS -Itests
  TEST_SRC   = $(wildcard tests/*.cpp)
  ISO        = unixv6-tests.iso
  GRUB_TITLE = UnixV6 x86-64 C++ (tests)
else
  BUILD_NAME = kernel
  TEST_FLAGS =
  TEST_SRC   =
  ISO        = unixv6.iso
  GRUB_TITLE = UnixV6 x86-64 C++ Ph1
endif

# ─── 単体テスト構成 (ONLY=<テスト名>) ─────────────────────────────
# run_all() に入れられない「呼ぶと戻ってこない」テスト を 1 つだけ走らせるための構成。
# tests.cpp を書き換えずに起動できるので、手元と CI で同じ手順になる。
#
#   make ONLY=keyboard_echo tests      … そのテストだけ入った ISO を起動
#   make ONLY=keyboard_echo iso        … ISO を作るだけ
#
# ONLY を付けた時点でテスト入りビルドになるので TESTS=1 は不要。出力先と ISO 名も
# テストごとに分かれるため、通常構成やテスト構成と .o が混ざらない。
ONLY ?=

ifneq ($(ONLY),)
  BUILD_NAME = tests-$(ONLY)
  TEST_FLAGS = -DENABLE_TESTS -Itests -DTEST_ONLY=$(ONLY)
  TEST_SRC   = $(wildcard tests/*.cpp)
  ISO        = unixv6-tests-$(ONLY).iso
  GRUB_TITLE = UnixV6 x86-64 C++ (only: $(ONLY))
endif

# NOTE: ubuntuのg++はデフォルトで --enable-default-pie が有効になっている．-mcmodel=kernelと競合するため、-fno-pie を明示的に指定する必要がある。
CFLAGS   = -m64 -std=c++20 -g \
           -ffreestanding -fno-stack-protector -fno-builtin \
           -fno-exceptions -fno-rtti \
           -nostdlib -nostdinc \
           -Wall -Wextra -O2 \
           -Werror=return-type -Werror=uninitialized \
		   -mcmodel=kernel	\
           -fno-pic -fno-pie \
           -mno-red-zone -mno-mmx -mno-sse -mno-sse2 \
		   -MMD -MP \
           $(addprefix -I,$(INC_DIRS)) $(TEST_FLAGS) $(STD_INC)

ARCH     ?= x86_64
ARCH_DIR  = arch/$(ARCH)

# ヘッダはまだ "vga.hpp" のようにディレクトリ無しで include しているので、
# ヘッダを置いているディレクトリをすべて -I に並べる。
INC_DIRS = $(ARCH_DIR)/include $(ARCH_DIR)/include/asm \
           $(ARCH_DIR)/boot $(ARCH_DIR)/kernel $(ARCH_DIR)/mm \
           init kernel mm fs lib \
           drivers/block drivers/virtio drivers/pci drivers/tty drivers/tty/serial \
           drivers/video drivers/input \
           user

LDFLAGS  = -T $(ARCH_DIR)/kernel.ld -nostdlib -z max-page-size=0x1000
NASMFLAGS = -f elf64 -I$(ARCH_DIR)/kernel

ASM_SRC  = $(ARCH_DIR)/boot/boot.asm $(ARCH_DIR)/lib/io.asm $(ARCH_DIR)/kernel/isr.asm $(ARCH_DIR)/kernel/irq_helper.asm \
           $(ARCH_DIR)/kernel/switch.asm $(ARCH_DIR)/entry/syscall_entry.asm $(ARCH_DIR)/entry/syscall_helper.asm \
           user/arch/$(ARCH)/usermode_entry.asm $(ARCH_DIR)/entry/fork_ret.asm $(ARCH_DIR)/kernel/gdt_helper.asm
CPP_SRC  = init/main.cpp \
           $(wildcard $(ARCH_DIR)/*/*.cpp) \
           $(wildcard init/init.cpp fs/*.cpp kernel/*.cpp mm/*.cpp lib/*.cpp) \
           $(wildcard drivers/*/*.cpp drivers/*/*/*.cpp) \
           $(wildcard user/*.cpp user/lib/*.cpp user/arch/$(ARCH)/*.cpp) \
           $(TEST_SRC)

OBJ_DIR  = build/$(BUILD_NAME)
ISO_DIR  = $(OBJ_DIR)/iso
ASM_OBJ  = $(ASM_SRC:%.asm=$(OBJ_DIR)/%.o)
CPP_OBJ  = $(CPP_SRC:%.cpp=$(OBJ_DIR)/%.o)
# ユーザープログラムの ELF を埋め込む .o。ELF のビルドに依存するので ASM_SRC とは分けてある
EMBED_OBJ = $(OBJ_DIR)/kernel/embedded_programs.o
EMBED_LIST = $(OBJ_DIR)/kernel/embedded_programs.inc
OBJS     = $(ASM_OBJ) $(CPP_OBJ) $(EMBED_OBJ)
DEPS     = $(CPP_OBJ:.o=.d) $(patsubst %.cpp,build/user/%.d,$(USER_LIB_SRC) $(USER_BIN_SRC))

KERNEL   = $(OBJ_DIR)/kernel.elf


# ─── ユーザープログラム (user/bin/*.cpp) ──────────────────────────
# カーネルとは別の静的 ELF。user/user.ld で 0x400000 にリンクし、(-fno-pieで位置独立コードを無効化)
# kernel/embedded_programs.asm が incbin でカーネルに埋め込む。
# user/bin/ に .cpp を置くだけでよく、埋め込みと exec の対応表はビルド時に作られる。
# プログラム 1 つにつき .cpp 1 つで、USER_LIB_SRC を全プログラムにリンクする
# (同じソースを、カーネルの .user に入っているシェルとも共用している)。
#
# カーネルとの違い:
#   -mcmodel=small … 低位 2GiB にリンクするので kernel モデルは使えない
#   red zone を許す … syscall_entry はすぐカーネルスタックへ移り、割り込みも TSS の RSP0 へ移るので、
#                     ユーザースタックの rsp より下は壊されない
# 同じもの:
#   -mno-sse など   … コンテキストスイッチで FPU/SSE のレジスタを保存していないので、ユーザーも使えない
USER_OBJ_DIR = build/user
USER_CFLAGS  = -m64 -std=c++20 -g \
               -ffreestanding -fno-stack-protector -fno-builtin \
               -fno-exceptions -fno-rtti -fno-asynchronous-unwind-tables \
               -nostdlib -nostdinc \
               -Wall -Wextra -O2 \
               -Werror=return-type -Werror=uninitialized \
               -mcmodel=small -fno-pic -fno-pie \
               -mno-mmx -mno-sse -mno-sse2 \
               -MMD -MP \
               -Iuser -Iuser/lib -Ikernel -Idrivers/tty $(STD_INC)
USER_LDFLAGS = -T user/user.ld -nostdlib -static -z max-page-size=0x1000 -z noexecstack

USER_LIB_SRC = user/command.cpp $(wildcard user/lib/*.cpp user/arch/$(ARCH)/*.cpp)
USER_LIB_OBJ = $(USER_OBJ_DIR)/user/lib/crt0.o $(USER_LIB_SRC:%.cpp=$(USER_OBJ_DIR)/%.o)
USER_BIN_SRC = $(wildcard user/bin/*.cpp)
USER_BIN_OBJ = $(USER_BIN_SRC:%.cpp=$(USER_OBJ_DIR)/%.o)
USER_PROGS   = $(USER_BIN_SRC:user/bin/%.cpp=$(USER_OBJ_DIR)/bin/%.elf)

fs.img :
	dd if=/dev/zero of=fs.img bs=512 count=2048
	echo "HELLO VIRTIO BLOCK DEVICE" | dd of=fs.img conv=notrunc

# 共通フラグ
QEMU_COMMON    = -cdrom $(ISO) -boot d -m 128M -no-reboot -no-shutdown  -d int,cpu_reset -D qemu.log \
				  -drive file=fs.img,format=raw,if=none,id=disk0 \
				  -device virtio-blk-pci,drive=disk0,disable-modern=on



# VSCode 等のターミナルに直結 (シリアル = 標準入出力)。終了は Ctrl-A X
QEMU_TERM      = $(QEMU_COMMON) -nographic
# 別ウィンドウ表示。Linux は GTK (要 DISPLAY)、macOS は Homebrew の QEMU に GTK が無いので Cocoa。
# シリアルは serial.log に出す
ifeq ($(shell uname -s),Darwin)
  QEMU_DISPLAY = cocoa
else
  QEMU_DISPLAY = gtk
endif
QEMU_GUI       = $(QEMU_COMMON) -display $(QEMU_DISPLAY) -serial file:serial.log

QEMU_GDB_FLAGS = $(QEMU_TERM) -s -S

.PHONY: all iso run run-vscode run-gui run-gdb tests tests-build tests-gui tests-gdb clean format include-check \
        docker-image docker-iso docker-run docker-run-gui docker-tests

all: $(KERNEL)
iso: $(ISO)

# 既定: ターミナル直結 (VSCode 統合ターミナルでもそのまま出る)
run: run-vscode

run-vscode: $(ISO)
	$(QEMU) $(QEMU_TERM)

run-gui: $(ISO)
	$(QEMU) $(QEMU_GUI)

run-gdb: $(ISO)
	$(QEMU) $(QEMU_GDB_FLAGS)

# ─── テスト構成 (TESTS=1 で自分を呼び直す) ───────────────────────
# NOTE: tests/ というディレクトリが存在するので、.PHONY の宣言は必須。
#       (無いと make が「tests は最新」と判断してレシピを実行しない)
tests: fs.img
	@$(MAKE) --no-print-directory TESTS=1 run

tests-build:
	@$(MAKE) --no-print-directory TESTS=1 all

tests-gui: fs.img
	@$(MAKE) --no-print-directory TESTS=1 run-gui

tests-gdb: fs.img
	@$(MAKE) --no-print-directory TESTS=1 run-gdb

# ─── Docker でビルド (macOS など g++-13 / grub-pc-bin が無いホスト向け) ──────
# ビルドだけを Dockerfile のイメージ内で行い、起動はホストの QEMU で行う。
#
#   make docker-iso                … ISO を作るだけ (TESTS=1 / ONLY=<名前> も渡せる)
#   make docker-run                … ビルドしてターミナル直結で起動
#   make docker-run-gui            … ビルドして別ウィンドウで起動
#   make docker-tests              … テスト入りでビルドしてターミナル直結で起動
#
# docker-run 系は $(ISO) に依存させない。依存させると、ホストの make が ISO を
# 古いと判断したときにホストの g++-13 でビルドしようとしてしまう。
DOCKER          = docker
DOCKER_IMAGE    = unixv6-x86_64-cpp-build
# grub-pc-bin が amd64 にしか無いので、Apple Silicon でも amd64 で動かす
DOCKER_PLATFORM = linux/amd64
# 生成物の所有者をホストのユーザーにする (root 所有だとホストで make clean できない)
DOCKER_RUN      = $(DOCKER) run --rm --platform $(DOCKER_PLATFORM) \
                  -u $(shell id -u):$(shell id -g) -e HOME=/tmp \
                  -v "$(CURDIR)":/work -w /work $(DOCKER_IMAGE)

docker-image:
	$(DOCKER) build --platform $(DOCKER_PLATFORM) -t $(DOCKER_IMAGE) .

docker-iso: docker-image
	$(DOCKER_RUN) make iso TESTS=$(TESTS) ONLY=$(ONLY)

docker-run: docker-iso
	$(QEMU) $(QEMU_TERM)

docker-run-gui: docker-iso
	$(QEMU) $(QEMU_GUI)

docker-tests: fs.img
	@$(MAKE) --no-print-directory TESTS=1 docker-run

# asm/cpp とも build/ 以下にソースのディレクトリ構造をそのまま掘って出力する。
# (ベース名だけにすると interrupt/helper.asm と syscall/helper.asm のように
#  別ディレクトリの同名ファイルが同じ .o に潰れてシンボルが消える)
$(OBJ_DIR)/%.o: %.asm
	@mkdir -p $(@D)
	$(NASM) $(NASMFLAGS) -o $@ $<

# NASM の %include 依存は Make からは見えないので、明示的に依存を張っておく。
# (これが無いと .inc を書き換えても再アセンブルされず、古いセレクタ値が残る)
# 注意: この行は `all:` より後に置くこと。レシピの無いルールでも「最初のターゲット」に
#       なりうるため、上の方に書くと make の既定ゴールが .o に奪われる。
$(ASM_OBJ): $(ARCH_DIR)/kernel/gdt_selectors.inc

$(OBJ_DIR)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -c -o $@ $<

# embedded_programs.asm は ELF を incbin で取り込むので、ELF が変わったら組み立て直す
$(EMBED_OBJ): $(USER_PROGS) $(EMBED_LIST)
$(EMBED_OBJ): NASMFLAGS += -I$(OBJ_DIR)/kernel

# 埋め込むプログラムの一覧を user/bin/*.cpp から作る。毎回作り直すが、中身が同じなら
# 置き換えないので、プログラムを足したり消したりしたときだけ再アセンブルされる
$(EMBED_LIST): FORCE
	@mkdir -p $(@D)
	@printf 'program "%s"\n' $(basename $(notdir $(USER_PROGS))) > $@.tmp
	@cmp -s $@.tmp $@ && rm $@.tmp || mv $@.tmp $@

.PHONY: FORCE
FORCE:

$(USER_OBJ_DIR)/%.o: %.asm
	@mkdir -p $(@D)
	$(NASM) -f elf64 -o $@ $<

$(USER_OBJ_DIR)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CC) $(USER_CFLAGS) -c -o $@ $<

$(USER_PROGS): $(USER_OBJ_DIR)/bin/%.elf: $(USER_OBJ_DIR)/user/bin/%.o $(USER_LIB_OBJ) user/user.ld
	@mkdir -p $(@D)
	$(LD) $(USER_LDFLAGS) -o $@ $(USER_LIB_OBJ) $<


$(KERNEL): $(OBJS)
	$(LD) $(LDFLAGS) -o $@ $^
	@echo ">>> build complete: $@"
	@size $@

# ISO のステージングも構成ごとに分ける (通常/テストで中身が違うため)
$(ISO): $(KERNEL)
	mkdir -p $(ISO_DIR)/boot/grub
	cp $(KERNEL) $(ISO_DIR)/boot/kernel.elf
	@echo 'set timeout=0'                       >  $(ISO_DIR)/boot/grub/grub.cfg
	@echo 'set default=0'                       >> $(ISO_DIR)/boot/grub/grub.cfg
	@echo 'set gfxpayload=text'                 >> $(ISO_DIR)/boot/grub/grub.cfg
	@echo 'menuentry "$(GRUB_TITLE)" {'         >> $(ISO_DIR)/boot/grub/grub.cfg
	@echo '  multiboot2 /boot/kernel.elf'       >> $(ISO_DIR)/boot/grub/grub.cfg
	@echo '  boot'                              >> $(ISO_DIR)/boot/grub/grub.cfg
	@echo '}'                                   >> $(ISO_DIR)/boot/grub/grub.cfg
	$(GRUB) -o $@ $(ISO_DIR)
	@echo ">>> ISO ready: $@"

clean:
	rm -rf build iso unixv6.iso unixv6-tests.iso unixv6-tests-*.iso qemu.log serial.log

format:
	@echo "[format] Running clang-format..."
	@find . -type f \( -name '*.c' -o -name '*.cpp' -o -name '*.h' -o -name '*.hpp' \) -print0 | xargs -0 clang-format -i
	@echo "[format] Done."

# include の過不足を clang-tidy (misc-include-cleaner) で調べる。報告だけで、ファイルは書き換えない。
# 検出が 1 件でもあれば失敗する (CI も同じ)。
# clang-tidy 17 以上が必要。Ubuntu 22.04 の apt には無いので、CI と同じ版を venv に入れる:
#   python3 -m venv ~/.ctvenv && ~/.ctvenv/bin/pip install clang-tidy==18.1.8
#   make include-check CLANG_TIDY=~/.ctvenv/bin/clang-tidy
# build/compile_commands.json もここで作られる (clangd からも使える)。
CLANG_TIDY ?= clang-tidy-18
include-check:
	@CLANG_TIDY=$(CLANG_TIDY) python3 scripts/include_check.py $(INCLUDE_CHECK_FLAGS)

# コンパイル時に -MMD -MP で生成したヘッダ依存 (.d) を取り込む。
# ヘッダを変えたとき、それをインクルードしている .cpp も再コンパイルされる。
# 先頭の - で、初回ビルドなど .d がまだ無いときもエラーにしない。
-include $(DEPS)
