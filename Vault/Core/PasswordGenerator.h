#pragma once

#include <string>

#include "PasswordStrength.h"

namespace Core
{
    // Generates a password whose length, content, and letter-case ratings match difficulty:
    // Weak: 7 lowercase letters; Medium: 10 letters/numbers with both letter cases;
    // Strong: 16 letters/numbers/symbols with both letter cases.
    [[nodiscard]] std::string generatePassword(StrengthLevel difficulty);

    [[nodiscard]] std::string passwordDifficultyLabel(StrengthLevel difficulty);
}
