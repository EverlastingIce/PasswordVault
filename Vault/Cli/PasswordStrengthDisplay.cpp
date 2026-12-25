#include "PasswordStrengthDisplay.h"

#include <string_view>

#include "PasswordStrengthText.h"

namespace Cli
{
    constexpr std::string_view COLOR_RESET{"\x1b[0m"};
    constexpr std::string_view COLOR_RED{"\x1b[31m"};
    constexpr std::string_view COLOR_YELLOW{"\x1b[33m"};
    constexpr std::string_view COLOR_GREEN{"\x1b[32m"};

    ////////////////////////////////////////////////////////////////////////////////
    static std::string_view colorFor(Core::StrengthLevel level)
    {
        switch (level)
        {
        case Core::StrengthLevel::Weak:
            return COLOR_RED;
        case Core::StrengthLevel::Medium:
            return COLOR_YELLOW;
        case Core::StrengthLevel::Strong:
            return COLOR_GREEN;
        }
        return {};
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::string formatLengthStrength(const Core::PasswordStrength& strength)
    {
        return Core::formatLengthStrength(strength, colorFor(strength.lengthLevel), COLOR_RESET);
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::string formatContentStrength(const Core::PasswordStrength& strength)
    {
        return Core::formatContentStrength(strength, colorFor(strength.contentLevel), COLOR_RESET);
    }
}
