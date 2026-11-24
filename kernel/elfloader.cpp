#include "elfloader.hpp"
#include <optional>
#include "elf.hpp"
#include <cstring>

namespace elf{

    namespace {

        template <typename T>
        T read_at(const uint8_t *image, uint64_t offset)
        {
            T value;
            memcpy(&value, image + offset, sizeof(T));
            return value;
        }


        bool load_segment(PhysicalAddress pml4, const uint8_t *image, const Elf64_Phdr &segment){
            return true;
        }
    }


    std::optional<uint64_t> load(PhysicalAddress pml4, const uint8_t *image, size_t size){


        const Elf64_Ehdr header = read_at<Elf64_Ehdr>(image, 0);


        for (uint16_t i = 0; i < header.e_phnum; i++)
        {
            const Elf64_Phdr segment =
                read_at<Elf64_Phdr>(image, header.e_phoff + i * sizeof(Elf64_Phdr));
            if (segment.p_type != kSegmentLoad || segment.p_memsz == 0)
                continue;
            if (!load_segment(pml4, image, segment))
                return std::nullopt;
        }
        return std::nullopt;
    }
}
