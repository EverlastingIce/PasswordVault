#pragma once

#include <string>

#include "PasswordStrength.h"

namespace Core
{
    // Generates a password whose length and content ratings match difficulty:
    // Weak: 7 letters; Medium: 10 letters/numbers; Strong: 16 letters/numbers/symbols.
    [[nodiscard]] std::string generatePassword(StrengthLevel difficulty);

    [[nodiscard]] std::string passwordDifficultyLabel(StrengthLevel difficulty);
}
