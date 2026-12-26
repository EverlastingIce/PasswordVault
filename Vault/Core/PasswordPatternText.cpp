#include "PasswordPatternText.h"

#include <string>

namespace Core
{
    ////////////////////////////////////////////////////////////////////////////////
    std::string formatPatternWarning(const PasswordPatternResult& result,
        std::string_view warningPrefix, std::string_view warningSuffix)
    {
        if (!result.hasWarnings())
        {
            return "Pattern: None";
        }

        std::string details = result.warnings.front().message;
        if (result.warnings.size() > 1)
        {
            details += " (+" + std::to_string(result.warnings.size() - 1) + " more)";
        }
        return "Pattern: " + std::string(warningPrefix) + "Warning (" + details + ")" +
            std::string(warningSuffix);
    }
}
