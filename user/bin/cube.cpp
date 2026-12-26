// cube - 画面右上のキャンバスで、ワイヤーフレームの立方体を回す。
// 使い方: cube [秒数]  (省略すると 10 秒)
//
// シェルで "cube &" と打つと後ろで回したまま、ほかのコマンドを使える。
// 立方体はリング3で動くので、タイマー割り込みで他のプロセスと切り替わりながら回る。
#include "syscall.hpp"
#include "command.hpp"
#include "canvas_abi.hpp"
#include "clock.hpp"
#include <cstdint>

namespace
{
// ─── 固定小数点の三角関数 ─────────────────────────────────────
// ユーザーも -mno-sse でコンパイルしているので浮動小数点は使わない
// (カーネルがコンテキストスイッチで SSE のレジスタを保存しないため)。
// 角度は 1 周 = 256 の整数、値は 1.0 = 16384 (Q14)。
constexpr std::int32_t ONE = 16384;
constexpr int SHIFT        = 14;

// sin の 0〜90 度 (角度 0〜64)。残りの象限は対称性から求める
constexpr std::int32_t QUARTER_SIN[65] = {
    0,     402,   804,   1205,  1606,  2006,  2404,  2801,  3196,  3590,  3981,  4370,  4756,
    5139,  5520,  5897,  6270,  6639,  7005,  7366,  7723,  8076,  8423,  8765,  9102,  9434,
    9760,  10080, 10394, 10702, 11003, 11297, 11585, 11866, 12140, 12406, 12665, 12916, 13160,
    13395, 13623, 13842, 14053, 14256, 14449, 14635, 14811, 14978, 15137, 15286, 15426, 15557,
    15679, 15791, 15893, 15986, 16069, 16143, 16207, 16261, 16305, 16340, 16364, 16379, ONE,
};

std::int32_t fixed_sin(std::uint32_t angle)
{
    angle &= 255;
    if (angle < 64)
        return QUARTER_SIN[angle];
    if (angle < 128)
        return QUARTER_SIN[128 - angle];
    if (angle < 192)
        return -QUARTER_SIN[angle - 128];
    return -QUARTER_SIN[256 - angle];
}

std::int32_t fixed_cos(std::uint32_t angle)
{
    return fixed_sin(angle + 64);
}

// ─── 立方体の形 ───────────────────────────────────────────────
constexpr std::int32_t HALF = 100; // 中心から面までの距離 (モデル座標)

struct Vec3
{
    std::int32_t x, y, z;
};

constexpr Vec3 VERTICES[8] = {
    {-HALF, -HALF, -HALF},
    {HALF, -HALF, -HALF},
    {HALF, HALF, -HALF},
    {-HALF, HALF, -HALF},
    {-HALF, -HALF, HALF},
    {HALF, -HALF, HALF},
    {HALF, HALF, HALF},
    {-HALF, HALF, HALF},
};

constexpr int EDGES[12][2] = {
    {0, 1},
    {1, 2},
    {2, 3},
    {3, 0}, // 奥の面
    {4, 5},
    {5, 6},
    {6, 7},
    {7, 4}, // 手前の面
    {0, 4},
    {1, 5},
    {2, 6},
    {3, 7}, // 前後をつなぐ辺
};

// 奥の面は青、手前の面は黄、前後をつなぐ辺はマゼンタ (0x00RRGGBB)
constexpr std::uint32_t BACK_COLOR  = 0x5599FF;
constexpr std::uint32_t FRONT_COLOR = 0xFFDD55;
constexpr std::uint32_t SIDE_COLOR  = 0xFF55FF;

// 透視投影: 画面上の位置 = 中心 + 座標 * FOCAL / (z + CAMERA)
// 回転すると頂点は中心から最大 HALF * √3 ≒ 173 まで離れる。z が最も手前 (-173) でも
// 半径が FOCAL * 173 / (400 - 173) ≒ 145 画素に収まるように選んである (キャンバスの半分は 160)
constexpr std::int32_t CAMERA = 400;
constexpr std::int32_t FOCAL  = 190;

constexpr int DEFAULT_SECONDS = 10;
// 1 コマごとに寝る時間。タイマーは 10 ミリ秒刻みで、nanosleep は指定より短くならないよう
// 1 刻み余分に寝るので、実際は約 20 ミリ秒 (約 50 コマ/秒) になる
constexpr timespec FRAME_INTERVAL = {.tv_sec = 0, .tv_nsec = 10'000'000};

// 起動からの経過時間 (ミリ秒)。失敗したら -1
std::int64_t now_ms()
{
    timespec ts;
    if (clock_gettime(ClockId::kMonotonic, &ts) < 0)
        return -1;
    return ts.tv_sec * 1000 + ts.tv_nsec / 1'000'000;
}

struct Point
{
    std::int32_t x, y;
};

// 描いてからまとめてカーネルに渡す (ちらつかない)。.bss に置くのでスタックは使わない
std::uint32_t pixels[CANVAS_SIZE * CANVAS_SIZE];

void clear()
{
    for (std::uint32_t &p : pixels)
        p = 0;
}

void plot(std::int32_t x, std::int32_t y, std::uint32_t color)
{
    if (x < 0 || y < 0 || x >= CANVAS_SIZE || y >= CANVAS_SIZE)
        return;
    pixels[y * CANVAS_SIZE + x] = color;
}

// Bresenham の直線
void draw_line(Point a, Point b, std::uint32_t color)
{
    std::int32_t dx  = b.x > a.x ? b.x - a.x : a.x - b.x;
    std::int32_t dy  = b.y > a.y ? a.y - b.y : b.y - a.y; // 負の値
    std::int32_t sx  = a.x < b.x ? 1 : -1;
    std::int32_t sy  = a.y < b.y ? 1 : -1;
    std::int32_t err = dx + dy;
    while (true)
    {
        plot(a.x, a.y, color);
        if (a.x == b.x && a.y == b.y)
            break;
        std::int32_t e2 = 2 * err;
        if (e2 >= dy)
        {
            err += dy;
            a.x += sx;
        }
        if (e2 <= dx)
        {
            err += dx;
            a.y += sy;
        }
    }
}

// Y 軸まわりに yaw、X 軸まわりに pitch 回してから画面に投影する
Point project(const Vec3 &v, std::uint32_t yaw, std::uint32_t pitch)
{
    std::int64_t cy = fixed_cos(yaw), sy = fixed_sin(yaw);
    std::int64_t cp = fixed_cos(pitch), sp = fixed_sin(pitch);

    std::int64_t x1 = (v.x * cy + v.z * sy) >> SHIFT;
    std::int64_t z1 = (-v.x * sy + v.z * cy) >> SHIFT;
    std::int64_t y2 = (v.y * cp - z1 * sp) >> SHIFT;
    std::int64_t z2 = (v.y * sp + z1 * cp) >> SHIFT;

    std::int32_t center = CANVAS_SIZE / 2;
    return {static_cast<std::int32_t>(center + x1 * FOCAL / (z2 + CAMERA)),
            static_cast<std::int32_t>(center + y2 * FOCAL / (z2 + CAMERA))};
}

void draw_cube(std::int64_t ms)
{
    // 回転の速さを実時間基準にしておくと、他のプロセスが CPU を使って
    // コマが飛んでも、立方体は同じ速さで回る
    auto yaw   = static_cast<std::uint32_t>(ms / 10); // 1 周 (256) に 2.56 秒
    auto pitch = static_cast<std::uint32_t>(ms / 15);

    Point points[8];
    for (int i = 0; i < 8; i++)
        points[i] = project(VERTICES[i], yaw, pitch);

    for (int i = 0; i < 12; i++)
    {
        std::uint32_t color = i < 4 ? BACK_COLOR : i < 8 ? FRONT_COLOR : SIDE_COLOR;
        draw_line(points[EDGES[i][0]], points[EDGES[i][1]], color);
    }
}

} // namespace

int main(int argc, char *argv[])
{
    if (argc > 2)
    {
        printf("usage cube [second]\n");
        return 1;
    }
    int second = DEFAULT_SECONDS;
    if (argc == 2)
    {
        second = atoi(argv[1]);
    }
    printf("cube: spinning for %d seconds\n", second);

    const std::int64_t start  = now_ms();
    const std::int64_t run_ms = static_cast<std::int64_t>(second) * 1000;
    long frames               = 0;
    if (start < 0)
    {
        printf("cube: clock_gettime failed\n");
        return 1;
    }
    while (true)
    {
        const std::int64_t now = now_ms();
        if (now - start >= run_ms)
            break;
        clear();
        draw_cube(now);
        if (canvas_draw(pixels) < 0)
        {
            printf("cube: no canvas (graphics mode is off)\n");
            return 1;
        }
        frames++;
        if (nanosleep(&FRAME_INTERVAL) < 0)
        {
            printf("cube: nanosleep failed\n");
            return 1;
        }
    }

    // 終わったらキャンバスを消しておく
    clear();
    canvas_draw(pixels);
    printf("cube: done (%ld frames)\n", frames);
    return 0;
}
