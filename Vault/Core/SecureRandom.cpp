#include "SecureRandom.h"

#include <fstream>
#include <limits>
#include <stdexcept>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#endif

namespace Core
{
    ////////////////////////////////////////////////////////////////////////////////
    void fillSecureRandom(std::uint8_t* buffer, std::size_t size)
    {
        if (size == 0)
        {
            return;
        }

#ifdef _WIN32
        if (size > std::numeric_limits<ULONG>::max())
        {
            throw std::runtime_error("Random byte request is too large");
        }
        const NTSTATUS status = BCryptGenRandom(
            nullptr, buffer, static_cast<ULONG>(size), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
        if (status < 0)
        {
            throw std::runtime_error("Failed to generate cryptographically secure random bytes");
        }
#else
        std::ifstream source("/dev/urandom", std::ios::binary);
        if (!source || !source.read(reinterpret_cast<char*>(buffer), static_cast<std::streamsize>(size)))
        {
            throw std::runtime_error("Failed to generate cryptographically secure random bytes");
        }
#endif
    }
}
