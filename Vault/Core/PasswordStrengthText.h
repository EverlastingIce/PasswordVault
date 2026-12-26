#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "PasswordStrength.h"

namespace Core
{
    enum class StrengthTextStyle
    {
        Normal,
        Level,
        Present,
        Absent
    };

    struct StrengthTextSegment
    {
        std::string_view text;
        StrengthTextStyle style{StrengthTextStyle::Normal};
    };

    // labelPrefix and labelSuffix let a UI style the level label without duplicating
    // the surrounding text.
    [[nodiscard]] std::string formatLengthStrength(const PasswordStrength& strength,
        std::string_view labelPrefix = {}, std::string_view labelSuffix = {});

    [[nodiscard]] std::vector<StrengthTextSegment> contentStrengthSegments(
        const PasswordStrength& strength);

    [[nodiscard]] std::string formatContentStrength(const PasswordStrength& strength);

    [[nodiscard]] std::string formatCaseStrength(const PasswordStrength& strength,
        std::string_view labelPrefix = {}, std::string_view labelSuffix = {});
}
