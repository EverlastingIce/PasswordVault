#include "PasswordStrengthDisplay.h"

#include <sstream>
#include <string_view>
#include <vector>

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
    static std::string_view levelLabel(Core::StrengthLevel level)
    {
        switch (level)
        {
        case Core::StrengthLevel::Weak:
            return "Weak";
        case Core::StrengthLevel::Medium:
            return "Medium";
        case Core::StrengthLevel::Strong:
            return "Strong";
        }
        return {};
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::string formatLengthStrength(const Core::PasswordStrength& strength)
    {
        std::string_view label = levelLabel(strength.lengthLevel);
        if (strength.lengthLevel == Core::StrengthLevel::Strong)
        {
            label = "Good";
        }

        std::ostringstream stream;
        stream << "Length: " << colorFor(strength.lengthLevel) << label << COLOR_RESET
               << " (" << strength.length << (strength.length == 1 ? " character)" : " characters)");
        return stream.str();
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::string formatContentStrength(const Core::PasswordStrength& strength)
    {
        std::vector<std::string_view> categories;
        if (strength.hasLetters)
        {
            categories.push_back("letters");
        }
        if (strength.hasNumbers)
        {
            categories.push_back("numbers");
        }
        if (strength.hasSymbols)
        {
            categories.push_back("symbols");
        }

        std::ostringstream stream;
        stream << "Content: " << colorFor(strength.contentLevel) << levelLabel(strength.contentLevel)
               << COLOR_RESET << " (" << categories.size() << "/3 types: ";
        if (categories.empty())
        {
            stream << "none";
        }
        else
        {
            for (std::size_t index = 0; index < categories.size(); ++index)
            {
                if (index != 0)
                {
                    stream << ", ";
                }
                stream << categories[index];
            }
        }
        stream << ")";
        return stream.str();
    }
}
