#pragma once

#include <cstddef>
#include <cstdint>

#include "Progress.h"

namespace Safe
{
    // Argon2id version 0x13. The callback covers the memory-filling work and
    // reports values from 0 through 99; the caller reports final completion.
    // Throws std::bad_alloc when the work area cannot be allocated.
    void deriveArgon2Key(std::uint8_t* hash, std::size_t hashSize,
        const std::uint8_t* password, std::size_t passwordSize,
        const std::uint8_t* salt, std::size_t saltSize,
        const std::uint8_t* key, std::size_t keySize,
        const std::uint8_t* additionalData, std::size_t additionalDataSize,
        std::uint32_t memoryKiB, std::uint32_t iterations, std::uint32_t lanes,
        const ProgressCallback& progress);
}
