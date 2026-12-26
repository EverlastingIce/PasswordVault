#include "PasswordStrengthText.h"

#include <iterator>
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
    std::vector<StrengthTextSegment> contentStrengthSegments(const PasswordStrength& strength)
    {
        struct ContentType
        {
            std::string_view name;
            bool present;
        };
        const ContentType types[]{
            {"letters", strength.hasLetters},
            {"numbers", strength.hasNumbers},
            {"symbols", strength.hasSymbols}
        };

        std::vector<StrengthTextSegment> segments;
        segments.push_back({"Content: ", StrengthTextStyle::Normal});
        segments.push_back({levelLabel(strength.contentLevel), StrengthTextStyle::Level});
        segments.push_back({" (", StrengthTextStyle::Normal});
        for (std::size_t index = 0; index < std::size(types); ++index)
        {
            if (index != 0)
            {
                segments.push_back({", ", StrengthTextStyle::Normal});
            }
            segments.push_back({types[index].name, types[index].present
                ? StrengthTextStyle::Present
                : StrengthTextStyle::Absent});
        }
        segments.push_back({")", StrengthTextStyle::Normal});
        return segments;
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::string formatContentStrength(const PasswordStrength& strength)
    {
        std::string text;
        for (const StrengthTextSegment& segment : contentStrengthSegments(strength))
        {
            text.append(segment.text);
        }
        return text;
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::string formatCaseStrength(const PasswordStrength& strength,
        std::string_view labelPrefix, std::string_view labelSuffix)
    {
        std::string_view description;
        if (strength.hasUppercase && strength.hasLowercase)
        {
            description = "uppercase and lowercase";
        }
        else if (strength.hasUppercase)
        {
            description = "uppercase only";
        }
        else if (strength.hasLowercase)
        {
            description = "lowercase only";
        }
        else
        {
            description = "no letters";
        }

        return "Case: " + std::string(labelPrefix) +
            std::string(levelLabel(strength.caseLevel)) + std::string(labelSuffix) +
            " (" + std::string(description) + ")";
    }
}
