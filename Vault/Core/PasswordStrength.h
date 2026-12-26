#pragma once

#include <cstddef>
#include <string_view>

namespace Core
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
        bool hasUppercase{};
        bool hasLowercase{};
        StrengthLevel caseLevel{StrengthLevel::Weak};

        bool operator==(const PasswordStrength&) const = default;
    };

    // Length: < 8 weak, 8-12 medium, > 12 good (Strong).
    // Content: 0-1 categories weak, 2 medium, 3 strong (letters, numbers, symbols).
    // Case: uppercase-only, lowercase-only, or no letters is weak; both cases is strong.
    [[nodiscard]] PasswordStrength evaluatePasswordStrength(std::string_view password);
}
