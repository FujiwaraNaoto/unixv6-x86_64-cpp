#ifndef KERNEL_CANVAS_ABI_HPP
#define KERNEL_CANVAS_ABI_HPP

// ユーザープログラムが絵を描く「キャンバス」の取り決め。カーネルとユーザーで共有する。
//
// キャンバスは画面の右上にある CANVAS_SIZE x CANVAS_SIZE の正方形。
// ユーザーは 1 画素 32bit (0x00RRGGBB) の配列を CANVAS_SIZE * CANVAS_SIZE 個用意し、
// canvas_draw システムコールで丸ごと渡す。行は上から、各行は左から並べる。
constexpr int CANVAS_SIZE = 320;

#endif // KERNEL_CANVAS_ABI_HPP
