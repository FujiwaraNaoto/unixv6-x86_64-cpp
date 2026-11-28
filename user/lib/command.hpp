#ifndef COMMAND_HPP
#define COMMAND_HPP

#include <cstddef>

void put(const char *s, std::size_t n);
void put_char(char c);
long read_line(char *line, std::size_t capacity);
int split(char *line, char **argv, int max_args);
std::size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
int atoi(const char *s);

// 標準出力 (fd 1) に書く簡易 printf。戻り値は書いた文字数。
// 対応する変換はカーネルの IConsole::printf と同じで、%d %i %u %x %p %s %c %%、
// 幅指定 (%8u)、ゼロ埋め (%08x)、長さ修飾子 (h/hh/l/ll/z)。
// format 属性があるので、書式と引数の型が合わなければ -Wformat が警告する
int printf(const char *format, ...) __attribute__((format(printf, 1, 2)));

#endif // COMMAND_HPP
