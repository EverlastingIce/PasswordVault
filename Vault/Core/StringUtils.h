#pragma once

#include <string>
#include <string_view>

namespace Core
{
    [[nodiscard]] std::string trim(std::string_view text);
}
