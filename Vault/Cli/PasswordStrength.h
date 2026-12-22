#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace Cli
{
    enum class StrengthLevel
    {
        Weak,
        Medium,
        Strong
    };

    struct PasswordStrength
    {
        std::size_t length{};
        StrengthLevel lengthLevel{StrengthLevel::Weak};
        bool hasLetters{};
        bool hasNumbers{};
        bool hasSymbols{};
        std::size_t categoryCount{};
        StrengthLevel contentLevel{StrengthLevel::Weak};

        bool operator==(const PasswordStrength&) const = default;
    };

    // Evaluates the two independent strength metrics:
    // - length: < 8 weak, 8..12 medium, > 12 good (represented as Strong)
    // - content: 0..1 categories weak, 2 categories medium, all 3 categories strong
    // Categories are letters, numbers and symbols.
    [[nodiscard]] PasswordStrength evaluatePasswordStrength(std::string_view password);

    // Formats the length row with ANSI color: red weak, yellow medium, green good.
    [[nodiscard]] std::string formatLengthStrength(const PasswordStrength& strength);

    // Formats the content row with ANSI color: red weak, yellow medium, green strong.
    [[nodiscard]] std::string formatContentStrength(const PasswordStrength& strength);
}
