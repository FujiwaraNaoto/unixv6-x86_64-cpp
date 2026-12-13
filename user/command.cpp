#include "command.hpp"
#include "lib/syscall.hpp"
#include <cstddef>
#include <cstdarg>

[[gnu::section(".user")]] void put(const char *s, std::size_t len)
{
    write(1, s, len);
}

[[gnu::section(".user")]] void put_char(char c)
{
    put(&c, 1);
}

[[gnu::section(".user")]] long read_line(char *line, std::size_t capacity)
{
    std::size_t length = 0;
    char c             = 0;
    while (read(0, &c, 1) == 1)
    {
        if (c == '\b')
        {
            if (length > 0)
            {
                length--;
                put_char(c);
            }
            continue;
        }
        put_char(c);
        if (c == '\n')
            break;
        if (length < capacity - 1)
            line[length++] = c;
    }
    line[length] = '\0';
    return length;
}

[[gnu::section(".user")]] int split(char *line, char **argv, int max_args)
{
    int argc = 0;
    while (*line != '\0' && argc < max_args)
    {
        while (*line == ' ' || *line == '\t')
            *line++ = '\0';
        if (*line == '\0')
            break;
        argv[argc++] = line;
        while (*line != '\0' && *line != ' ' && *line != '\t')
            line++;
    }
    argv[argc] = nullptr;
    return argc;
}

// libc と同名なので include-cleaner が <cstring> を要求し、引数やローカル変数まで誤検出する
// NOLINTBEGIN(misc-include-cleaner)
[[gnu::section(".user")]] std::size_t strlen(const char *s)
{
    std::size_t n = 0;
    while (s[n] != '\0')
        n++;
    return n;
}

// カーネルの strcmp は .text (スーパーバイザページ) にあり ring3 から呼べないので自前で持つ
[[gnu::section(".user")]] int strcmp(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b)
    {
        a++;
        b++;
    }
    return static_cast<unsigned char>(*a) - static_cast<unsigned char>(*b);
}


// 先頭の空白を飛ばし、符号を 1 つ読み、数字が続く間だけ読む。数字が無ければ 0
int atoi(const char *s)
{
    while (*s == ' ' || *s == '\t' || *s == '\n')
        s++;
    bool negative = false;
    if (*s == '+' || *s == '-')
    {
        negative = (*s == '-');
        s++;
    }
    int value = 0;
    while (*s >= '0' && *s <= '9')
    {
        value = value * 10 + (*s - '0');
        s++;
    }
    return negative ? -value : value;
}


namespace
{

// 長さ修飾子。C の printf と同じ意味で解釈する。
enum class Length
{
    None,     // int / unsigned int
    Char,     // hh (可変長引数では int に昇格済み)
    Short,    // h  (同上)
    Long,     // l
    LongLong, // ll
    Size,     // z
};

// 出力をためて、いっぱいになったときと最後にまとめて write する。
// 1 文字ずつ書くと、そのたびにシステムコールになるため
class OutputBuffer
{
  public:
    void put(char c)
    {
        if (length_ == sizeof(buffer_))
            flush();
        buffer_[length_++] = c;
        total_++;
    }

    void put(const char *s, std::size_t n)
    {
        for (std::size_t i = 0; i < n; i++)
            put(s[i]);
    }

    void flush()
    {
        if (length_ > 0)
            write(1, buffer_, length_);
        length_ = 0;
    }

    int total() const
    {
        return total_;
    }

  private:
    char buffer_[128];
    std::size_t length_ = 0;
    int total_          = 0;
};

void print_number(OutputBuffer &out, unsigned long long value, unsigned base, int width, char pad)
{
    static const char digits[] = "0123456789abcdef";
    char reversed[64];
    int count = 0;

    do
    {
        reversed[count++] = digits[value % base];
        value /= base;
    } while (value != 0);
    while (count < width && count < static_cast<int>(sizeof(reversed)))
        reversed[count++] = pad;

    while (count-- > 0)
        out.put(reversed[count]);
}

} // namespace

int printf(const char *format, ...)
{
    va_list ap;
    va_start(ap, format);
    OutputBuffer out;

    for (; *format != '\0'; format++)
    {
        if (*format != '%')
        {
            out.put(*format);
            continue;
        }

        format++;
        if (*format == '\0')
            break; // 末尾の '%' は捨てる

        // ゼロ埋めフラグと幅
        char pad = ' ';
        if (*format == '0')
        {
            pad = '0';
            format++;
        }
        int width = 0;
        while (*format >= '0' && *format <= '9')
        {
            width = width * 10 + (*format - '0');
            format++;
        }

        // 長さ修飾子
        Length length = Length::None;
        if (*format == 'h')
        {
            format++;
            length = Length::Short;
            if (*format == 'h')
            {
                format++;
                length = Length::Char;
            }
        }
        else if (*format == 'l')
        {
            format++;
            length = Length::Long;
            if (*format == 'l')
            {
                format++;
                length = Length::LongLong;
            }
        }
        else if (*format == 'z')
        {
            format++;
            length = Length::Size;
        }

        switch (*format)
        {
            case 'd':
            case 'i':
            {
                long long value = 0;
                switch (length)
                {
                    case Length::LongLong:
                        value = va_arg(ap, long long);
                        break;
                    case Length::Long:
                        value = va_arg(ap, long);
                        break;
                    case Length::Size:
                        value = static_cast<long long>(va_arg(ap, std::size_t));
                        break;
                    // char / short は可変長引数の既定昇格で int になっている
                    default:
                        value = va_arg(ap, int);
                        break;
                }
                // 最小値でもあふれないよう、符号を外すのは unsigned にしてから
                auto magnitude = static_cast<unsigned long long>(value);
                if (value < 0)
                {
                    out.put('-');
                    magnitude = 0 - magnitude;
                }
                print_number(out, magnitude, 10, width, pad);
                break;
            }
            case 'u':
            case 'x':
            {
                unsigned long long value = 0;
                switch (length)
                {
                    case Length::LongLong:
                        value = va_arg(ap, unsigned long long);
                        break;
                    case Length::Long:
                        value = va_arg(ap, unsigned long);
                        break;
                    case Length::Size:
                        value = va_arg(ap, std::size_t);
                        break;
                    default:
                        value = va_arg(ap, unsigned int);
                        break;
                }
                print_number(out, value, (*format == 'x') ? 16 : 10, width, pad);
                break;
            }
            case 'p':
                out.put("0x", 2);
                print_number(out, reinterpret_cast<unsigned long long>(va_arg(ap, void *)), 16, 16, '0');
                break;
            case 's':
            {
                const char *s = va_arg(ap, const char *);
                out.put(s, strlen(s));
                break;
            }
            case 'c':
                out.put(static_cast<char>(va_arg(ap, int)));
                break;
            case '%':
                out.put('%');
                break;
            default:
                break; // 未知の変換は捨てる
        }
    }

    va_end(ap);
    out.flush();
    return out.total();
}
// NOLINTEND(misc-include-cleaner)
