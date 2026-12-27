#include "PasswordStrengthDisplay.h"

#include <array>
#include <string_view>

#include "PasswordPatternText.h"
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
        std::string text;
        for (const Core::StrengthTextSegment& segment : Core::contentStrengthSegments(strength))
        {
            std::string_view color;
            switch (segment.style)
            {
            case Core::StrengthTextStyle::Normal:
                text.append(segment.text);
                continue;
            case Core::StrengthTextStyle::Level:
                color = colorFor(strength.contentLevel);
                break;
            case Core::StrengthTextStyle::Present:
                color = COLOR_GREEN;
                break;
            case Core::StrengthTextStyle::Absent:
                color = COLOR_RED;
                break;
            }
            text.append(color);
            text.append(segment.text);
            text.append(COLOR_RESET);
        }
        return text;
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::string formatCaseStrength(const Core::PasswordStrength& strength)
    {
        return Core::formatCaseStrength(strength, colorFor(strength.caseLevel), COLOR_RESET);
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::string formatPatternWarning(const Core::PasswordPatternResult& result)
    {
        return Core::formatPatternWarning(result, COLOR_YELLOW, COLOR_RESET);
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::array<std::string, 4> formatPasswordStrengthRows(
        const Core::PasswordStrength& strength, const Core::PasswordPatternResult& patterns)
    {
        return {
            Cli::formatLengthStrength(strength),
            Cli::formatContentStrength(strength),
            Cli::formatCaseStrength(strength),
            Cli::formatPatternWarning(patterns)
        };
    }
}
