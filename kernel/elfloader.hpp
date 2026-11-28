
#ifndef KERNEL_ELF_LOADER_HPP
#define KERNEL_ELF_LOADER_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include "address.hpp"

namespace elf{
    std::optional<uint64_t> load(PhysicalAddress pml4, const uint8_t *image, size_t size);
}

#endif //KERNEL_ELF_LOADER_HPP
