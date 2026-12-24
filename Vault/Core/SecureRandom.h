#pragma once

#include <cstddef>
#include <cstdint>

namespace Core
{
    // Fills buffer with cryptographically secure random bytes; throws std::runtime_error on failure.
    void fillSecureRandom(std::uint8_t* buffer, std::size_t size);
}
