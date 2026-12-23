#include "StringUtils.h"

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
}
