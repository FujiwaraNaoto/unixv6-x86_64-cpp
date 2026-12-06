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

int printf(const char *format, ...) __attribute__((format(printf, 1, 2)));

#endif // COMMAND_HPP
