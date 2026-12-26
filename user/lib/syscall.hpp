#ifndef USER_LIB_SYSCALL_HPP
#define USER_LIB_SYSCALL_HPP
#include <cstddef>
#include "fcntl.hpp" // IWYU pragma: export (open の flags。カーネルと共用)
#include "clock.hpp"
// ユーザープログラム用のシステムコールのラッパー。

std::size_t read(int fd, void *buffer, std::size_t count);
std::size_t write(int fd, const void *buffer, std::size_t count);
int close(int fd);
int fork();
int wait(int *status);
int exec(const char *name, char *const argv[]);
[[noreturn]] void exit(int code);
int open(const char *path, int flags);
// timespec は libc と同名なので、include-cleaner が <ctime> を要求する
// NOLINTBEGIN(misc-include-cleaner)
int clock_gettime(clockid_t clocikd, timespec *tp); // 成功 0 / 失敗 -1
int nanosleep(const timespec *req);

// カーネル独自
// 0x00RRGGBB の画素 CANVAS_SIZE * CANVAS_SIZE 個 (canvas_abi.hpp) を画面右上のキャンバスに写す。失敗は -1
int canvas_draw(const std::uint32_t *pixels);
// タイマー割り込み (約 100Hz) ticks 回ぶん寝る
void sleep_ticks(long ticks);
// 起動してからのタイマー割り込みの回数
long get_ticks();

// NOLINTEND(misc-include-cleaner)
#endif // USER_LIB_SYSCALL_HPP
