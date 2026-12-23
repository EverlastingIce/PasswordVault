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

    // Length: < 8 weak, 8-12 medium, > 12 good (Strong).
    // Content: 0-1 categories weak, 2 medium, 3 strong (letters, numbers, symbols).
    [[nodiscard]] PasswordStrength evaluatePasswordStrength(std::string_view password);

    [[nodiscard]] std::string formatLengthStrength(const PasswordStrength& strength);

    [[nodiscard]] std::string formatContentStrength(const PasswordStrength& strength);
}
