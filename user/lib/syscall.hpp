#ifndef USER_LIB_SYSCALL_HPP
#define USER_LIB_SYSCALL_HPP
#include <cstddef>
#include "fcntl.hpp" // IWYU pragma: export (open の flags。カーネルと共用)

// ユーザープログラム用のシステムコールのラッパー。

std::size_t read(int fd, void *buffer, std::size_t count);
std::size_t write(int fd, const void *buffer, std::size_t count);
int close(int fd);
int fork();
int wait(int *status);
int exec(const char *name);
[[noreturn]] void exit(int code);
int open(const char *path, int flags);

#endif // USER_LIB_SYSCALL_HPP
