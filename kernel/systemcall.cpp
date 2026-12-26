#include "systemcall.hpp"
#include "serial.hpp"
#include "file.hpp"
#include "console.hpp"
#include "process.hpp"
#include "asm/irqflags.hpp"
#include "asm/syscall.hpp"
#include <cstdint>
#include <limits>
#include "embedded_programs.hpp"
#include <cstring>
#include "enum_util.hpp"
#include "types.hpp"
#include <string_view>
#include "asm/user_entry.hpp"
#include "fcntl.hpp"
#include "clock.hpp"
#include "directory.hpp"
#include "path.hpp"
#include "inode.hpp"
#include "file_system.hpp"
#include <utility>
#include "exception.hpp"
#include "pic.hpp"
#include "canvas.hpp"
#include "exception.hpp"
namespace
{
// システムコールの出力先。SystemCall::init() で登録される。
// syscall_dispatch は引数で受け取れないので、ここに保持する。
// syscall は init() で有効にするので、登録前に dispatch が走ることはない。
IConsole *syscall_console = nullptr;

// 現在のプロセスの fd 表の 1 マスを引く。範囲外・閉じている fd は nullptr。
FileRef *lookup_file(uint64_t fd)
{
    Process *proc = process::current_process();
    if (proc == nullptr || fd >= proc->files.size() || !proc->files[fd])
        return nullptr;
    return &proc->files[fd];
}

long sys_read(uint64_t fd, uint64_t buf, uint64_t len)
{
    FileRef *file = lookup_file(fd);
    if (file == nullptr || len > std::numeric_limits<uint32_t>::max())
        return static_cast<long>(-1);
    return (*file)->read(reinterpret_cast<void *>(buf), len); // 失敗は kError (-1) のまま返る
}

long sys_write(uint64_t fd, uint64_t buf, uint64_t len)
{
    FileRef *file = lookup_file(fd);
    if (file == nullptr || len > std::numeric_limits<uint32_t>::max())
        return static_cast<long>(-1);
    return (*file)->write(reinterpret_cast<const void *>(buf), len);
}

long sys_close(uint64_t fd)
{
    FileRef *file = lookup_file(fd);
    if (file == nullptr)
        return static_cast<long>(-1);
    file->reset();
    return 0;
}

long sys_exit(uint64_t code)
{
    syscall_console->set_color(Color::Yellow, Color::Black);
    syscall_console->printf("\n[SYS]  exit(%u) called\n", (unsigned)code);
    syscall_console->set_color(Color::LightGrey, Color::Black);

    if (process::current_process() != nullptr)
    {
        process::exit(static_cast<int>(code));
    }
    while (1)
        cpu_idle();
    return 0;
}

long sys_fork()
{
    return static_cast<long>(process::fork());
}

long sys_wait(uint64_t status_ptr)
{
    // ユーザー空間へは rax 経由の生の整数で返すので、ここで optional をほどく。
    auto pid = process::wait(reinterpret_cast<int *>(status_ptr));
    if (!pid)
    {
        return -1; // 子プロセスが居ない
    }
    return static_cast<long>(pid->value);
}


InodeRef create_file(std::string_view path)
{
    auto parent = FileSystem::resolve_parent(path);
    if (not parent)
        return InodeRef{};
    InodeRef inode = FileSystem::allocate_inode(InodeType::kFile);
    if (not inode)
        return InodeRef{};

    inode->disk.nlink = 1;

    if (!FileSystem::update_inode(*inode.get()) ||
        !FileSystem::directory_link(*parent->parent.get(), parent->name, inode->inode_number))
    {
        // どこからも指されない inode が残らないよう、空きに戻す
        inode->disk = DiskInode{};
        FileSystem::update_inode(*inode.get());
        return InodeRef{};
    }
    return inode;
}


long sys_open(uint64_t path_ptr, uint64_t flags)
{
    Process *proc = process::current_process();
    if (proc == nullptr)
        return kError;

    const uint64_t access = flags & OpenFlag::kAccessMode;

    if (access != OpenFlag::kReadOnly && access != OpenFlag::kWriteOnly && access != OpenFlag::kReadWrite)
        return kError;

    size_t fd = 0;
    while (fd < proc->files.size() && proc->files[fd])
        fd++;
    if (fd == proc->files.size())
        return kError;

    const bool readable = access != OpenFlag::kWriteOnly;
    const bool writable = access != OpenFlag::kReadOnly;


    const int kMaxPath = 100;
    char path[kMaxPath];
    const char *user_path = reinterpret_cast<const char *>(path_ptr);
    for (size_t i = 0; i < kMaxPath; i++)
    {
        path[i] = user_path[i];
        if (path[i] == '\0')
            break;
    }
    auto inode = FileSystem::resolve_path(path);
    if (!inode && (flags & OpenFlag::kCreate) != 0)
    {
        inode = create_file(path);
    }
    if (not inode)
        return kError;

    if (inode->disk.type == InodeType::kDirectory && writable)
        return kError;

    FileRef file = FileSystem::open_file(std::move(inode), readable, writable);
    if (not file)
        return kError;
    proc->files[fd] = std::move(file);
    return static_cast<long>(fd);
}


constexpr size_t kMaxProgramName    = 64; // exec に渡せる名前の長さ (NUL を含む)
constexpr size_t kMaxArgumentNum    = 16; // シェルの kMaxArgs と同じ
constexpr size_t kMaxArgumentLength = 64;

long sys_exec(uint64_t name_ptr, uint64_t arg_vec)
{
    // exec は呼び出し元のアドレス空間を捨てるので、名前は先にカーネルへ写しておく。
    // TODO: name_ptr がユーザー空間を指しているかを確かめていない (sys_read / sys_write と同じ)
    const char *user_name = reinterpret_cast<const char *>(name_ptr);
    const size_t length   = strlen(user_name);
    if (length >= kMaxProgramName)
    {
        return kError;
    }
    char name[kMaxProgramName];
    memcpy(name, user_name, length);

    const auto *user_argv = reinterpret_cast<const char *const *>(arg_vec);
    char arg_buf[kMaxArgumentNum][kMaxArgumentLength];
    const char *argv[kMaxArgumentNum]; // arg_buf の各行を指す
    size_t argc = 0;
    for (; user_argv[argc] != nullptr; argc++)
    {
        if (argc >= kMaxArgumentNum)
            return kError;
        const size_t len = strlen(user_argv[argc]);
        if (len >= kMaxArgumentLength)
            return kError;
        memcpy(arg_buf[argc], user_argv[argc], len + 1); // NUL も写す
        argv[argc] = arg_buf[argc];
    }


    const EmbeddedProgram *program = find_embedded_program(std::string_view(name, length));
    if (program == nullptr)
    {
        return kError;
    }

    const auto result = usermode::arch_exec(process::current_process(), program->begin, program->size(), argc, argv);
    if (!result)
    {
        syscall_console->printf("[SYS]  exec failed: LoadError %u\n", (unsigned)to_underlying(result.error()));
        return kError;
    }
    return 0;
}

long sys_dup(uint64_t oldfd)
{
    FileRef *file = lookup_file(oldfd);
    if (file == nullptr)
        return static_cast<long>(-1);

    Process *proc = process::current_process();
    size_t new_fd = 0;
    while (new_fd < proc->files.size() && proc->files[new_fd])
        new_fd++;
    if (new_fd == proc->files.size())
        return kError;
    proc->files[new_fd] = proc->files[oldfd];

    return new_fd;
}


long sys_dup2(uint64_t oldfd, uint64_t newfd)
{

    FileRef *file = lookup_file(oldfd);
    Process *proc = process::current_process();
    if (file == nullptr || newfd >= proc->files.size())
        return kError;

    //　使用中のものはFileRefで代入される
    proc->files[newfd] = *file;
    return static_cast<long>(newfd);
}

long sys_clock_gettime(uint64_t clock_id, uint64_t ts_ptr)
{
    if (clock_id != kMonotonic)
        return kError;
    const uint64_t ticks = exception::timer_tick_count();
    auto *ts             = reinterpret_cast<timespec *>(ts_ptr); // NOLINT(misc-include-cleaner): 自前の timespec
    ts->tv_sec           = ticks / pic::kTimerHz;
    ts->tv_nsec          = (ticks % pic::kTimerHz) * (1'000'000'000 / pic::kTimerHz);
    return 0;
}

long sys_nanosleep(uint64_t req_ptr)
{
    constexpr int64_t kNsPerSec  = 1'000'000'000;
    constexpr int64_t kNsPerTick = kNsPerSec / pic::kTimerHz;

    // NOLINTNEXTLINE(misc-include-cleaner): 自前の timespec
    const timespec req = *reinterpret_cast<const timespec *>(req_ptr);
    if (req.tv_sec < 0 || req.tv_nsec < 0 || req.tv_nsec >= kNsPerSec)
        return kError;

    // 端数は切り上げる。今の tick は途中まで進んでいるので、さらに 1 足す
    const uint64_t ticks = static_cast<uint64_t>(req.tv_sec) * pic::kTimerHz +
                           (req.tv_nsec + kNsPerTick - 1) / kNsPerTick + 1;
    const uint64_t start = exception::timer_tick_count();
    while (exception::timer_tick_count() - start < ticks)
        exception::sleep_until_next_tick();
    return 0;
}

namespace graphic
{

// ユーザープログラムのイメージが置かれる範囲 (user/user.ld の USER_BASE〜USER_LIMIT)。
// ローダがページを張るのはこの中だけなので、ユーザーが渡したバッファがここに収まっていれば読める
constexpr uint64_t kUserImageBase  = 0x400000;
constexpr uint64_t kUserImageLimit = 0x600000;

long sys_canvas_draw(uint64_t pixels_ptr)
{
    // TODO: uaccess を入れたら、そちらで範囲とページの有無を確かめる
    constexpr uint64_t size = static_cast<uint64_t>(CANVAS_SIZE) * CANVAS_SIZE * sizeof(uint32_t);
    if (pixels_ptr < kUserImageBase || pixels_ptr > kUserImageLimit - size || pixels_ptr % alignof(uint32_t) != 0)
        return kError;
    return canvas::draw(reinterpret_cast<const uint32_t *>(pixels_ptr)) ? 0 : kError;
}

long sys_sleep_ticks(uint64_t ticks)
{
    const uint64_t until = exception::timer_tick_count() + ticks;
    while (exception::timer_tick_count() < until)
    {
        exception::sleep_until_next_tick();
    }
    return 0;
}

long sys_get_ticks()
{
    return static_cast<long>(exception::timer_tick_count());
}
}


} // namespace

namespace SystemCall
{

extern "C" long syscall_dispatch(uint64_t num, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t /*a4*/, uint64_t /*a5*/)
{
    switch (num)
    {
        case SyscallNo::kRead:
            return sys_read(a1, a2, a3);
        case SyscallNo::kWrite:
            return sys_write(a1, a2, a3);
        case SyscallNo::kClose:
            return sys_close(a1);
        case SyscallNo::kNanosleep:
            return sys_nanosleep(a1);
        case SyscallNo::kFork:
            return sys_fork();
        case SyscallNo::kWait:
            return sys_wait(a1);
        case SyscallNo::kExec:
            return sys_exec(a1, a2);
        case SyscallNo::kExit:
            return sys_exit(a1);
        case SyscallNo::kOpen:
            return sys_open(a1, a2);
        case SyscallNo::kDup:
            return sys_dup(a1);
        case SyscallNo::kDup2:
            return sys_dup2(a1, a2);
        case SyscallNo::kClockGettime:
            return sys_clock_gettime(a1, a2);
        case SyscallNo::kCanvasDraw:
            return graphic::sys_canvas_draw(a1);
        case SyscallNo::kSleepTicks:
            return graphic::sys_sleep_ticks(a1);
        case SyscallNo::kGetTicks:
            return graphic::sys_get_ticks();
        default:
            syscall_console->set_color(Color::LightRed, Color::Black);
            syscall_console->printf("[SYS]  unknown syscall %u\n", (unsigned)num);
            syscall_console->set_color(Color::LightGrey, Color::Black);
            return static_cast<long>(-1);
    }
}

void init(IConsole *console)
{
    // syscall を有効にする前に出力先を登録しておく
    syscall_console = (console != nullptr) ? console : serial::serial;
    FileSystem::file_set_console(syscall_console);

    arch_syscall_init(syscall_console);
}

} // namespace SystemCall
