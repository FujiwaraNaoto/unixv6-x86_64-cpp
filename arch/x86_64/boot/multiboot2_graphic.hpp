#ifndef BOOT_MULTIBOOT2_GRAPHICS_HPP
#define BOOT_MULTIBOOT2_GRAPHICS_HPP

#include <cstdint>
#include "framebuffer_console.hpp"

constexpr uint32_t MULTIBOOT_TAG_TYPE_FRAMEBUFFER = 8;

using multiboot_uint8_t  = uint8_t;
using multiboot_uint16_t = uint16_t;
using multiboot_uint32_t = uint32_t;
using multiboot_uint64_t = uint64_t;

struct multiboot_tag_framebuffer_common
{
    multiboot_uint32_t type;
    multiboot_uint32_t size;

    multiboot_uint64_t framebuffer_addr;
    multiboot_uint32_t framebuffer_pitch;
    multiboot_uint32_t framebuffer_width;
    multiboot_uint32_t framebuffer_height;
    multiboot_uint8_t framebuffer_bpp;
#define MULTIBOOT_FRAMEBUFFER_TYPE_INDEXED  0
#define MULTIBOOT_FRAMEBUFFER_TYPE_RGB      1
#define MULTIBOOT_FRAMEBUFFER_TYPE_EGA_TEXT 2
    multiboot_uint8_t framebuffer_type;
    multiboot_uint16_t reserved;
};

struct multiboot_color
{
    multiboot_uint8_t red;
    multiboot_uint8_t green;
    multiboot_uint8_t blue;
};


struct multiboot_tag_framebuffer
{
    struct multiboot_tag_framebuffer_common common;

    union
    {
        struct
        {
            multiboot_uint16_t framebuffer_palette_num_colors;
            struct multiboot_color framebuffer_palette[0];
        };
        struct
        {
            multiboot_uint8_t framebuffer_red_field_position;
            multiboot_uint8_t framebuffer_red_mask_size;
            multiboot_uint8_t framebuffer_green_field_position;
            multiboot_uint8_t framebuffer_green_mask_size;
            multiboot_uint8_t framebuffer_blue_field_position;
            multiboot_uint8_t framebuffer_blue_mask_size;
        };
    };
};

multiboot_tag_framebuffer *find_graphictag(uint32_t multiboot_address);

bool draw_graphic(uint32_t multiboot_address);

bool find_framebuffer(uint32_t multiboot_address, fbcon::FramebufferInfo *info);

#endif // BOOT_MULTIBOOT2_GRAPHICS_HPP
