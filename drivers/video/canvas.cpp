#include "canvas.hpp"
#include "canvas_abi.hpp"
#include "framebuffer_console.hpp"
#include <cstdint>

namespace
{
fbcon::FramebufferInfo canvas_fb;
uint32_t canvas_left = 0;
bool canvas_ready    = false;

// 0x00RRGGBB の 8bit の値を、フレームバッファの mask_size ビットのフィールドに詰める
uint32_t pack(uint32_t rgb, int shift, uint8_t position, uint8_t mask_size)
{
    uint32_t value = (rgb >> shift) & 0xFF;
    return (value >> (8 - mask_size)) << position;
}

} // namespace

namespace canvas
{

bool initialize(const fbcon::FramebufferInfo &fb)
{
    if (fb.width < CANVAS_SIZE || fb.height < CANVAS_SIZE)
        return false;
    canvas_fb    = fb;
    canvas_left  = fb.width - CANVAS_SIZE;
    canvas_ready = true;
    return true;
}

bool draw(const uint32_t *pixels)
{
    if (!canvas_ready)
        return false;
    const fbcon::FramebufferInfo &fb = canvas_fb;
    for (int y = 0; y < CANVAS_SIZE; y++)
    {
        auto *line          = reinterpret_cast<uint32_t *>(fb.base + y * fb.pitch) + canvas_left;
        const uint32_t *src = pixels + y * CANVAS_SIZE;
        for (int x = 0; x < CANVAS_SIZE; x++)
        {
            uint32_t rgb = src[x];
            line[x]      = pack(rgb, 16, fb.red_position, fb.red_mask_size) |
                      pack(rgb, 8, fb.green_position, fb.green_mask_size) |
                      pack(rgb, 0, fb.blue_position, fb.blue_mask_size);
        }
    }
    return true;
}

} // namespace canvas
