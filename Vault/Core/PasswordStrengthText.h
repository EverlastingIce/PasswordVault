#pragma once

#include <string>
#include <string_view>

#include "PasswordStrength.h"

namespace Core
{
    // labelPrefix and labelSuffix let a UI style the level label without duplicating
    // the surrounding text.
    [[nodiscard]] std::string formatLengthStrength(const PasswordStrength& strength,
        std::string_view labelPrefix = {}, std::string_view labelSuffix = {});

    [[nodiscard]] std::string formatContentStrength(const PasswordStrength& strength,
        std::string_view labelPrefix = {}, std::string_view labelSuffix = {});
}
