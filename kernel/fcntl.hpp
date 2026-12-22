#ifndef KERNEL_FCNTL_HPP
#define KERNEL_FCNTL_HPP

// 値はLinuxに合わせr
namespace OpenFlag
{
constexpr int kReadOnly   = 0x000; // O_RDONLY
constexpr int kWriteOnly  = 0x001; // O_WRONLY
constexpr int kReadWrite  = 0x002; // O_RDWR
constexpr int kAccessMode = 0x003; // 上の 3 つを取り出すマスク (O_ACCMODE)
constexpr int kCreate     = 0x040; // O_CREAT
} // namespace OpenFlag

#endif // KERNEL_FCNTL_HPP
