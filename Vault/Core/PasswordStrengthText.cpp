#include "PasswordStrengthText.h"

#include <vector>

namespace Core
{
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
    std::string formatLengthStrength(const PasswordStrength& strength,
        std::string_view labelPrefix, std::string_view labelSuffix)
    {
        const std::string_view label = strength.lengthLevel == StrengthLevel::Strong
            ? std::string_view{"Good"}
            : levelLabel(strength.lengthLevel);

        return "Length: " + std::string(labelPrefix) + std::string(label) +
            std::string(labelSuffix) + " (" + std::to_string(strength.length) +
            (strength.length == 1 ? " character)" : " characters)");
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::string formatContentStrength(const PasswordStrength& strength,
        std::string_view labelPrefix, std::string_view labelSuffix)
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

        std::string list;
        for (std::size_t index = 0; index < categories.size(); ++index)
        {
            if (index != 0)
            {
                list += ", ";
            }
            list += categories[index];
        }
        if (list.empty())
        {
            list = "none";
        }

        return "Content: " + std::string(labelPrefix) +
            std::string(levelLabel(strength.contentLevel)) + std::string(labelSuffix) +
            " (" + std::to_string(categories.size()) + "/3 types: " + list + ")";
    }
}
