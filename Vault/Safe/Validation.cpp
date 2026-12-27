#include "Validation.h"

namespace Safe
{
    ////////////////////////////////////////////////////////////////////////////////
    std::optional<std::string> appNameError(const SafeContents& contents,
        const std::string& appName, std::string_view safeName)
    {
        if (appName.empty())
        {
            return std::string("App name cannot be empty.");
        }
        if (contents.apps.contains(appName))
        {
            return "An app named [" + appName + "] already exists in safe [" +
                std::string(safeName) + "]";
        }
        return std::nullopt;
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::optional<std::string> missingAppError(const SafeContents& contents,
        const std::string& appName, std::string_view safeName)
    {
        if (contents.apps.contains(appName))
        {
            return std::nullopt;
        }
        return "App [" + appName + "] does not exist in safe [" + std::string(safeName) + "]";
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::optional<std::string> usernameError(std::string_view username)
    {
        if (username.empty())
        {
            return std::string("Username cannot be empty.");
        }
        return std::nullopt;
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::optional<std::string> passwordError(std::string_view password)
    {
        if (password.empty())
        {
            return std::string("Password cannot be empty.");
        }
        return std::nullopt;
    }
}
