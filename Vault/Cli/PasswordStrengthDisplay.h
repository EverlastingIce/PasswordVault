#pragma once

#include <string>

#include "PasswordStrength.h"

namespace Cli
{
    [[nodiscard]] std::string formatLengthStrength(const Core::PasswordStrength& strength);

    [[nodiscard]] std::string formatContentStrength(const Core::PasswordStrength& strength);

    [[nodiscard]] std::string formatCaseStrength(const Core::PasswordStrength& strength);
}
