#pragma once

#include <cstddef>
#include <string>

#include "PasswordStrength.h"

namespace Core
{
    constexpr std::size_t MIN_GENERATED_PASSWORD_LENGTH{1};
    constexpr std::size_t MAX_GENERATED_PASSWORD_LENGTH{128};
    constexpr std::size_t DEFAULT_GENERATED_PASSWORD_LENGTH{16};

    struct PasswordGenerationOptions
    {
        std::size_t length{DEFAULT_GENERATED_PASSWORD_LENGTH};
        bool includeLowercase{true};
        bool includeUppercase{true};
        bool includeNumbers{true};
        bool includeSymbols{true};

        bool operator==(const PasswordGenerationOptions &) const = default;
    };

    // Generates a password whose length, content, and letter-case ratings match difficulty:
    // Weak: 7 lowercase letters; Medium: 10 letters/numbers with both letter cases;
    // Strong: 16 letters/numbers/symbols with both letter cases.
    [[nodiscard]] std::string generatePassword(StrengthLevel difficulty);

    [[nodiscard]] std::string generatePassword(const PasswordGenerationOptions &options);

    [[nodiscard]] std::string passwordDifficultyLabel(StrengthLevel difficulty);
}
