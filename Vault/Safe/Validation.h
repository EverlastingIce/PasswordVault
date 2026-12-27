#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "SafeFile.h"

namespace Safe
{
    [[nodiscard]] std::optional<std::string> appNameError(const SafeContents& contents,
        const std::string& appName, std::string_view safeName);
    [[nodiscard]] std::optional<std::string> missingAppError(const SafeContents& contents,
        const std::string& appName, std::string_view safeName);
    [[nodiscard]] std::optional<std::string> usernameError(std::string_view username);
    [[nodiscard]] std::optional<std::string> passwordError(std::string_view password);
}
