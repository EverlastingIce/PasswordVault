#include "StringUtils.h"

#include <charconv>
#include <system_error>

namespace Core
{
    ////////////////////////////////////////////////////////////////////////////////
    std::string trim(std::string_view text)
    {
        constexpr std::string_view whitespace{" \t\r\n"};
        const std::size_t first = text.find_first_not_of(whitespace);
        if (first == std::string_view::npos)
        {
            return {};
        }
        const std::size_t last = text.find_last_not_of(whitespace);
        return std::string(text.substr(first, last - first + 1));
    }

    ////////////////////////////////////////////////////////////////////////////////
    char asciiLower(char character) noexcept
    {
        if (character >= 'A' && character <= 'Z')
        {
            return static_cast<char>(character - 'A' + 'a');
        }
        return character;
    }

    ////////////////////////////////////////////////////////////////////////////////
    char asciiUpper(char character) noexcept
    {
        if (character >= 'a' && character <= 'z')
        {
            return static_cast<char>(character - 'a' + 'A');
        }
        return character;
    }

    ////////////////////////////////////////////////////////////////////////////////
    bool isAsciiDigit(char character) noexcept
    {
        return character >= '0' && character <= '9';
    }

    ////////////////////////////////////////////////////////////////////////////////
    bool isAsciiLetter(char character) noexcept
    {
        return (character >= 'a' && character <= 'z') ||
            (character >= 'A' && character <= 'Z');
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::string toLowerAscii(std::string_view text)
    {
        std::string result;
        result.reserve(text.size());
        for (const char character : text)
        {
            result.push_back(asciiLower(character));
        }
        return result;
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::string toUpperAscii(std::string_view text)
    {
        std::string result;
        result.reserve(text.size());
        for (const char character : text)
        {
            result.push_back(asciiUpper(character));
        }
        return result;
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::optional<int> parseInteger(std::string_view text)
    {
        const std::string trimmed = trim(text);
        if (trimmed.empty())
        {
            return std::nullopt;
        }

        int parsed = 0;
        const char* begin = trimmed.data();
        const char* end = begin + trimmed.size();
        const auto [pointer, errorCode] = std::from_chars(begin, end, parsed);
        if (errorCode != std::errc{} || pointer != end)
        {
            return std::nullopt;
        }
        return parsed;
    }
}
