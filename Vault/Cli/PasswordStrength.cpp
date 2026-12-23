#include "PasswordStrength.h"

#include <cctype>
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
    static std::string_view colorFor(StrengthLevel level)
    {
        switch (level)
        {
        case StrengthLevel::Weak:
            return COLOR_RED;
        case StrengthLevel::Medium:
            return COLOR_YELLOW;
        case StrengthLevel::Strong:
            return COLOR_GREEN;
        }
        return {};
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::string_view levelLabel(StrengthLevel level)
    {
        switch (level)
        {
        case StrengthLevel::Weak:
            return "Weak";
        case StrengthLevel::Medium:
            return "Medium";
        case StrengthLevel::Strong:
            return "Strong";
        }
        return {};
    }

    ////////////////////////////////////////////////////////////////////////////////
    static StrengthLevel classifyCategoryCount(std::size_t categoryCount)
    {
        if (categoryCount >= 3)
        {
            return StrengthLevel::Strong;
        }
        if (categoryCount == 2)
        {
            return StrengthLevel::Medium;
        }
        return StrengthLevel::Weak;
    }

    ////////////////////////////////////////////////////////////////////////////////
    PasswordStrength evaluatePasswordStrength(std::string_view password)
    {
        PasswordStrength strength;
        strength.length = password.size();

        if (strength.length < 8)
        {
            strength.lengthLevel = StrengthLevel::Weak;
        }
        else if (strength.length <= 12)
        {
            strength.lengthLevel = StrengthLevel::Medium;
        }
        else
        {
            strength.lengthLevel = StrengthLevel::Strong;
        }

        for (const char character : password)
        {
            const unsigned char byte = static_cast<unsigned char>(character);
            if (std::isalpha(byte) != 0)
            {
                strength.hasLetters = true;
            }
            else if (std::isdigit(byte) != 0)
            {
                strength.hasNumbers = true;
            }
            else
            {
                strength.hasSymbols = true;
            }
        }

        strength.categoryCount = static_cast<std::size_t>(strength.hasLetters) +
            static_cast<std::size_t>(strength.hasNumbers) +
            static_cast<std::size_t>(strength.hasSymbols);
        strength.contentLevel = classifyCategoryCount(strength.categoryCount);
        return strength;
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::string formatLengthStrength(const PasswordStrength& strength)
    {
        std::string_view label = levelLabel(strength.lengthLevel);
        if (strength.lengthLevel == StrengthLevel::Strong)
        {
            label = "Good";
        }

        std::ostringstream stream;
        stream << "Length: " << colorFor(strength.lengthLevel) << label << COLOR_RESET
               << " (" << strength.length << (strength.length == 1 ? " character)" : " characters)");
        return stream.str();
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::string formatContentStrength(const PasswordStrength& strength)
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
