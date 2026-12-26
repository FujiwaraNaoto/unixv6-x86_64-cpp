#ifndef CANVAS_HPP
#define CANVAS_HPP
#include <cstdint>
#include "canvas_abi.hpp"
#include "framebuffer_console.hpp"

// 画面の右上の CANVAS_SIZE x CANVAS_SIZE を、ユーザープログラムの描画用に貸し出す。
// コンソールはこの領域を避けて、その左側に文字を描く。
namespace canvas
{

// fb の右上をキャンバスにする。小さすぎて置けなければ false
bool initialize(const fbcon::FramebufferInfo &fb);

// 0x00RRGGBB の画素 CANVAS_SIZE * CANVAS_SIZE 個をキャンバスに写す。
// initialize() していなければ何もせず false
bool draw(const uint32_t *pixels);

} // namespace canvas

#endif // CANVAS_HPP
