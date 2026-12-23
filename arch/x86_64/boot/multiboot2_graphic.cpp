#include "multiboot2_graphic.hpp"
#include "multiboot2.hpp"

namespace
{
// framebuffer_bpp (1 ピクセルのビット数) の値。1 ピクセルに書くバイト数がこれで決まる
constexpr multiboot_uint8_t kBpp8  = 8;  // 1 バイト (パレットの番号など)
constexpr multiboot_uint8_t kBpp15 = 15; // 2 バイト (RGB555。最上位ビットは使わない)
constexpr multiboot_uint8_t kBpp16 = 16; // 2 バイト (RGB565)
constexpr multiboot_uint8_t kBpp24 = 24; // 3 バイト (RGB888)
constexpr multiboot_uint8_t kBpp32 = 32; // 4 バイト (XRGB8888)
} // namespace

multiboot_tag_framebuffer *find_graphictag(uint32_t multiboot_address)
{
    uint64_t virt = static_cast<uint64_t>(multiboot_address) + DIRECT_MAP_BASE;
    auto *tag     = reinterpret_cast<Multiboot2Tag *>(virt + 8); //
    while (tag->type != MULTIBOOT2_TAG_END)
    {
        if (tag->type == MULTIBOOT_TAG_TYPE_FRAMEBUFFER)
        {
            return reinterpret_cast<struct multiboot_tag_framebuffer *>(tag);
        }
        tag = find_next_tag(tag);
    }
    return nullptr;
}


void draw(multiboot_tag_framebuffer *tagfb)
{
    uint8_t *fb = reinterpret_cast<uint8_t *>(tagfb->common.framebuffer_addr + DIRECT_MAP_BASE);

    multiboot_uint32_t color;

    switch (tagfb->common.framebuffer_type)
    {
        case MULTIBOOT_FRAMEBUFFER_TYPE_INDEXED:
        {
            unsigned best_distance, distance;
            struct multiboot_color *palette;

            palette = tagfb->framebuffer_palette;

            color         = 0;
            best_distance = 4 * 256 * 256;

            for (unsigned int i = 0; i < tagfb->framebuffer_palette_num_colors; i++)
            {
                distance = (0xff - palette[i].blue) * (0xff - palette[i].blue) + palette[i].red * palette[i].red +
                           palette[i].green * palette[i].green;
                if (distance < best_distance)
                {
                    color         = i;
                    best_distance = distance;
                }
            }
        }
        break;

        case MULTIBOOT_FRAMEBUFFER_TYPE_RGB:
            color = ((1 << tagfb->framebuffer_blue_mask_size) - 1) << tagfb->framebuffer_blue_field_position;
            break;

        case MULTIBOOT_FRAMEBUFFER_TYPE_EGA_TEXT:
            color = '\\' | 0x0100;
            break;

        default:
            color = 0xffffffff;
            break;
    }

    for (unsigned int i = 0; i < tagfb->common.framebuffer_width && i < tagfb->common.framebuffer_height; i++)
    {
        switch (tagfb->common.framebuffer_bpp)
        {
            case kBpp8:
            {
                auto *pixel = reinterpret_cast<multiboot_uint8_t *>(fb + tagfb->common.framebuffer_pitch * i + i);
                *pixel      = color;
            }
            break;
            case kBpp15:
            case kBpp16:
            {
                auto *pixel = reinterpret_cast<multiboot_uint16_t *>(fb + tagfb->common.framebuffer_pitch * i + 2 * i);
                *pixel      = color;
            }
            break;
            case kBpp24:
            {
                auto *pixel = reinterpret_cast<multiboot_uint32_t *>(fb + tagfb->common.framebuffer_pitch * i + 3 * i);
                *pixel      = (color & 0xffffff) | (*pixel & 0xff000000);
            }
            break;

            case kBpp32:
            {
                auto *pixel = reinterpret_cast<multiboot_uint32_t *>(fb + tagfb->common.framebuffer_pitch * i + 4 * i);
                *pixel      = color;
            }
            break;
        }
    }
}


bool draw_graphic(uint32_t multiboot_address)
{
    auto *tag = find_graphictag(multiboot_address);
    if (tag == nullptr)
        return false;
    draw(tag);
    return true;
}
