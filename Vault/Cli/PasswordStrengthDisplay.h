#pragma once

#include <array>
#include <string>

#include "PasswordPattern.h"
#include "PasswordStrength.h"

namespace Cli
{
    [[nodiscard]] std::string formatLengthStrength(const Core::PasswordStrength& strength);

    [[nodiscard]] std::string formatContentStrength(const Core::PasswordStrength& strength);

    [[nodiscard]] std::string formatCaseStrength(const Core::PasswordStrength& strength);

    [[nodiscard]] std::string formatPatternWarning(const Core::PasswordPatternResult& result);

    [[nodiscard]] std::array<std::string, 4> formatPasswordStrengthRows(
        const Core::PasswordStrength& strength, const Core::PasswordPatternResult& patterns);
}
