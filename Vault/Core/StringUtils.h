#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace Core
{
    [[nodiscard]] std::string trim(std::string_view text);
    [[nodiscard]] char asciiLower(char character) noexcept;
    [[nodiscard]] char asciiUpper(char character) noexcept;
    [[nodiscard]] bool isAsciiDigit(char character) noexcept;
    [[nodiscard]] bool isAsciiLetter(char character) noexcept;
    [[nodiscard]] std::string toLowerAscii(std::string_view text);
    [[nodiscard]] std::string toUpperAscii(std::string_view text);
    [[nodiscard]] std::optional<int> parseInteger(std::string_view text);
}
