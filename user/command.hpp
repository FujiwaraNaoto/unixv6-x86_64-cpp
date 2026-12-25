#ifndef COMMAND_HPP
#define COMMAND_HPP

#include <cstddef>
#include "clock.hpp"

void put(const char *s, std::size_t n);
void put_char(char c);
long read_line(char *line, std::size_t capacity);
int split(char *line, char **argv, int max_args);
std::size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
int atoi(const char *s);
int printf(const char *format, ...) __attribute__((format(printf, 1, 2)));
int clock_gettime(clockid_t clock_id, timespec *tp);
int nanosleep(const timespec *req);
#endif // COMMAND_H
