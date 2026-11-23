#include "elfloader.hpp"
#include <optional>

namespace elf{

    namespace {

        template <typename T>
        T read_at(const uint8_t *image, uint64_t offset)
        {
            T value;
            memcpy(&value, image + offset, sizeof(T));
            return value;
        }


        bool load_segment(PhysicalAddress pml4, const uint8_t *image, const Elf64ProgramHeader &segment){
            return true;
        }
    }


    std::optional<uint64_t> load(PhysicalAddress pml4, const uint8_t *image, size_t size){


        const Elf64Header header = read_at<Elf64Header>(image, 0);


        for (uint16_t i = 0; i < header.program_header_count; i++)
        {
            const Elf64ProgramHeader segment =
                read_at<Elf64ProgramHeader>(image, header.program_header_offset + i * sizeof(Elf64ProgramHeader));
            if (segment.type != kSegmentLoad || segment.memory_size == 0)
                continue;
            if (!load_segment(pml4, image, segment))
                return std::nullopt;
        }
        return nullopt;
    }
}
