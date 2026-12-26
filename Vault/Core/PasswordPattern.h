#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace Core
{
    enum class PasswordPatternKind
    {
        CommonPassword,
        SequentialCharacters,
        KeyboardWalk,
        RepeatedCharacters,
        RepeatedChunk,
        YearOrDate
    };

    struct PasswordPatternWarning
    {
        PasswordPatternKind kind{PasswordPatternKind::CommonPassword};
        std::string matchedText;
        std::string message;

        bool operator==(const PasswordPatternWarning&) const = default;
    };

    struct PasswordPatternResult
    {
        std::vector<PasswordPatternWarning> warnings;

        [[nodiscard]] bool hasWarnings() const noexcept
        {
            return !warnings.empty();
        }

        bool operator==(const PasswordPatternResult&) const = default;
    };

    // Detects common weak patterns without affecting password strength levels.
    // Overlapping matches are resolved in category order, then warnings are
    // ordered by their position in the password.
    [[nodiscard]] PasswordPatternResult checkPasswordPatterns(std::string_view password);
}
