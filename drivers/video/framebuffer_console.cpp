#include "framebuffer_console.hpp"
#include "console.hpp"
#include "serial.hpp"
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "font8x16.hpp"

extern "C" void *memcpy(void *dest, const void *src, size_t count);

namespace
{
struct Rgb
{
    uint8_t r, g, b;
};

// VGA テキストモードの 16 色に合わせた RGB
Rgb decide_rgb(Color color)
{
    switch (color)
    {
        case Color::Black:
            return {0x00, 0x00, 0x00};
        case Color::Blue:
            return {0x00, 0x00, 0xAA};
        case Color::Green:
            return {0x00, 0xAA, 0x00};
        case Color::Cyan:
            return {0x00, 0xAA, 0xAA};
        case Color::Red:
            return {0xAA, 0x00, 0x00};
        case Color::Magenta:
            return {0xAA, 0x00, 0xAA};
        case Color::Brown:
            return {0xAA, 0x55, 0x00};
        case Color::LightGrey:
            return {0xAA, 0xAA, 0xAA};
        case Color::DarkGrey:
            return {0x55, 0x55, 0x55};
        case Color::LightBlue:
            return {0x55, 0x55, 0xFF};
        case Color::LightGreen:
            return {0x55, 0xFF, 0x55};
        case Color::LightCyan:
            return {0x55, 0xFF, 0xFF};
        case Color::LightRed:
            return {0xFF, 0x55, 0x55};
        case Color::LightMagenta:
            return {0xFF, 0x55, 0xFF};
        case Color::Yellow:
            return {0xFF, 0xFF, 0x55};
        case Color::White:
            return {0xFF, 0xFF, 0xFF};
    }
    return {0xFF, 0xFF, 0xFF};
}

// 8bit の値を、フレームバッファの mask_size ビットのフィールドに詰める
uint32_t pack(uint8_t value, uint8_t position, uint8_t mask_size)
{
    return (static_cast<uint32_t>(value) >> (8 - mask_size)) << position;
}

} // namespace

namespace fbcon
{

FramebufferConsole::FramebufferConsole(const FramebufferInfo &info)
    : info_(info),
      cols_(info.width / font::WIDTH),
      rows_(info.height / font::HEIGHT),
      col_(0),
      row_(0)
{
    set_color(Color::LightGreen, Color::Black);
    for (size_t y = 0; y < info_.height; y++)
    {
        uint32_t *line = pixel_row(y);
        for (size_t x = 0; x < info_.width; x++)
        {
            line[x] = bg_;
        }
    }
    draw_cursor(fg_);
}

uint32_t FramebufferConsole::make_pixel(Color color) const
{
    Rgb rgb = decide_rgb(color);
    return pack(rgb.r, info_.red_position, info_.red_mask_size) |
           pack(rgb.g, info_.green_position, info_.green_mask_size) |
           pack(rgb.b, info_.blue_position, info_.blue_mask_size);
}

void FramebufferConsole::set_color(Color fg, Color bg)
{
    fg_ = make_pixel(fg);
    bg_ = make_pixel(bg);
}

uint32_t *FramebufferConsole::pixel_row(size_t y)
{
    return reinterpret_cast<uint32_t *>(info_.base + y * info_.pitch);
}

// フォントに無い文字は '?' で描く
void FramebufferConsole::draw_glyph(size_t col, size_t row, char c)
{
    if (c < font::FIRST || c > font::LAST)
    {
        c = '?';
    }
    const uint8_t *glyph = font::GLYPHS[c - font::FIRST];
    for (size_t gy = 0; gy < font::HEIGHT; gy++)
    {
        uint32_t *line = pixel_row(row * font::HEIGHT + gy) + col * font::WIDTH;
        for (size_t gx = 0; gx < font::WIDTH; gx++)
        {
            line[gx] = (glyph[gy] & (0x80 >> gx)) ? fg_ : bg_;
        }
    }
}

// カーソルはセルの最下行に引く横線。
// フォントの最下行はどのグリフでも空なので、消すときは背景色で塗るだけでよい。
void FramebufferConsole::draw_cursor(uint32_t color)
{
    uint32_t *line = pixel_row(row_ * font::HEIGHT + font::HEIGHT - 1) + col_ * font::WIDTH;
    for (size_t gx = 0; gx < font::WIDTH; gx++)
    {
        line[gx] = color;
    }
}

// 1 行ぶん (16 画素) 上に詰め、最下行を背景色で塗る
void FramebufferConsole::scroll()
{
    size_t copy_bytes = cols_ * font::WIDTH * sizeof(uint32_t);
    for (size_t y = 0; y < (rows_ - 1) * font::HEIGHT; y++)
    {
        memcpy(pixel_row(y), pixel_row(y + font::HEIGHT), copy_bytes);
    }
    for (size_t y = (rows_ - 1) * font::HEIGHT; y < rows_ * font::HEIGHT; y++)
    {
        uint32_t *line = pixel_row(y);
        for (size_t x = 0; x < cols_ * font::WIDTH; x++)
        {
            line[x] = bg_;
        }
    }
    row_ = rows_ - 1;
}

void FramebufferConsole::newline()
{
    col_ = 0;
    if (++row_ >= rows_)
        scroll();
}

// バイト列をまとめて出力する。シリアルへのミラーは 1 回で済ませ、
// 画面側は 1 文字ずつ put() に流す。
void FramebufferConsole::write(const char *s, size_t n)
{
    if (serial::serial != nullptr)
    {
        serial::serial->write(s, n); // 端末確認用にシリアルへもミラー出力
    }
    for (size_t i = 0; i < n; i++)
    {
        put(s[i]);
    }
}

void FramebufferConsole::put(char c)
{
    draw_cursor(bg_);
    if (c == '\n')
    {
        newline();
    }
    else if (c == '\r')
    {
        col_ = 0;
    }
    else if (c == '\t')
    {
        col_ = (col_ + 8) & ~7u;
        if (col_ >= cols_)
            newline();
    }
    else if (c == '\b') // Backspace: 直前の文字を消して戻る (Delete も keyboard 側で '\b' に正規化済み)
    {
        if (col_ > 0)
        {
            col_--;
        }
        else if (row_ > 0)
        {
            row_--;
            col_ = cols_ - 1;
        }
        draw_glyph(col_, row_, ' ');
    }
    else
    {
        draw_glyph(col_, row_, c);
        if (++col_ >= cols_)
            newline();
    }
    draw_cursor(fg_);
}

} // namespace fbcon
