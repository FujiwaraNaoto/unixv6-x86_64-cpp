#include "multiboot2_graphic.hpp"
#include "multiboot2.hpp"

multiboot_tag_framebuffer* find_graphictag(uint32_t multiboot_address){
    uint64_t virt = static_cast<uint64_t>(multiboot_address) + DIRECT_MAP_BASE;
    auto *tag     = reinterpret_cast<Multiboot2Tag *>(virt + 8); //
    while(tag->type!=MULTIBOOT_TAG_TYPE_FRAMEBUFFER){
        tag = find_next_tag(tag);   
    }
    struct multiboot_tag_framebuffer *tagfb
              = (struct multiboot_tag_framebuffer *) tag;

    return tagfb;
}


void draw(multiboot_tag_framebuffer *tagfb){
    uint8_t *fb = reinterpret_cast<uint8_t*>(tagfb->common.framebuffer_addr + DIRECT_MAP_BASE);

    multiboot_uint32_t color;

    switch (tagfb->common.framebuffer_type)
              {
              case MULTIBOOT_FRAMEBUFFER_TYPE_INDEXED:
                {
                  unsigned best_distance, distance;
                  struct multiboot_color *palette;
            
                  palette = tagfb->framebuffer_palette;

                  color = 0;
                  best_distance = 4*256*256;
            
                  for (unsigned int i = 0; i < tagfb->framebuffer_palette_num_colors; i++)
                    {
                      distance = (0xff - palette[i].blue) 
                        * (0xff - palette[i].blue)
                        + palette[i].red * palette[i].red
                        + palette[i].green * palette[i].green;
                      if (distance < best_distance)
                        {
                          color = i;
                          best_distance = distance;
                        }
                    }
                }
                break;

              case MULTIBOOT_FRAMEBUFFER_TYPE_RGB:
                color = ((1 << tagfb->framebuffer_blue_mask_size) - 1) 
                  << tagfb->framebuffer_blue_field_position;
                break;

              case MULTIBOOT_FRAMEBUFFER_TYPE_EGA_TEXT:
                color = '\\' | 0x0100;
                break;

              default:
                color = 0xffffffff;
                break;
              }
            
            for (unsigned int i = 0; i < tagfb->common.framebuffer_width
                   && i < tagfb->common.framebuffer_height; i++)
              {
                switch (tagfb->common.framebuffer_bpp)
                  {
                  case 8:
                    {
                      multiboot_uint8_t *pixel = (multiboot_uint8_t *)
                        (fb + tagfb->common.framebuffer_pitch * i + i);
                      *pixel = color;
                    }
                    break;
                  case 15:
                  case 16:
                    {
                      multiboot_uint16_t *pixel = (multiboot_uint16_t *)
                        (fb + tagfb->common.framebuffer_pitch * i + 2 * i);
                      *pixel = color;
                    }
                    break;
                  case 24:
                    {
                      multiboot_uint32_t *pixel = (multiboot_uint32_t *)
                        (fb + tagfb->common.framebuffer_pitch * i + 3 * i);
                      *pixel = (color & 0xffffff) | (*pixel & 0xff000000);
                    }
                    break;

                  case 32:
                    {
                      multiboot_uint32_t *pixel = (multiboot_uint32_t *)
                        (fb + tagfb->common.framebuffer_pitch * i + 4 * i);
                      *pixel = color;
                    }
                    break;
                  }
              }
}




bool draw_graphic(uint32_t multiboot_address){
    auto* tag = find_graphictag(multiboot_address);
    if(tag==nullptr) return false;
    draw(tag);
    return true;
}
