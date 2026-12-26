#pragma once

#include <string>
#include <string_view>

#include "PasswordPattern.h"

namespace Core
{
    // warningPrefix and warningSuffix style the whole warning text when a
    // pattern is detected; clean passwords always return "Pattern: None".
    [[nodiscard]] std::string formatPatternWarning(const PasswordPatternResult& result,
        std::string_view warningPrefix = {}, std::string_view warningSuffix = {});
}
