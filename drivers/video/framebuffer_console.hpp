#ifndef FRAMEBUFFER_CONSOLE_HPP
#define FRAMEBUFFER_CONSOLE_HPP
#include <cstddef>
#include <cstdint>
#include "console.hpp"
#include "font8x16.hpp"

namespace fbcon
{

// GRUB が渡したフレームバッファのうち、文字を描くのに要るもの。
// 対応するのは 1 画素 32bit の RGB だけ。
struct FramebufferInfo
{
    uint8_t *base; // フレームバッファの仮想アドレス (direct map 経由)
    uint32_t pitch; // 1 行のバイト数
    uint32_t width; // 画素数
    uint32_t height;
    uint8_t red_position;
    uint8_t red_mask_size;
    uint8_t green_position;
    uint8_t green_mask_size;
    uint8_t blue_position;
    uint8_t blue_mask_size;
};

// フレームバッファに 8x16 のフォントで文字を描くコンソール。
// VGA テキストモードの代わりに使う。シリアルへのミラーも VGA と同じく行う。
class FramebufferConsole final : public IConsole
{
  public:
    explicit FramebufferConsole(const FramebufferInfo &info);
    void write(const char *s, size_t n) override;
    void set_color(Color fg, Color bg) override;

  private:
    void put(char c); // 1文字を画面に反映する (カーソル移動・スクロール込み)
    void newline();
    void scroll();
    void draw_glyph(size_t col, size_t row, char c);
    void draw_cursor(uint32_t color);
    uint32_t *pixel_row(size_t y);
    uint32_t make_pixel(Color color) const;

    FramebufferInfo info_;
    size_t cols_;
    size_t rows_;
    size_t col_;
    size_t row_;
    uint32_t fg_;
    uint32_t bg_;
};

} // namespace fbcon

#endif // FRAMEBUFFER_CONSOLE_HPP
