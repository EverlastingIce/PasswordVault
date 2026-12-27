#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace Safe
{
    [[nodiscard]] std::string base64Encode(const std::uint8_t* data, std::size_t size);
    [[nodiscard]] std::vector<std::uint8_t> base64Decode(std::string_view text,
        const std::string& fieldName);
}
