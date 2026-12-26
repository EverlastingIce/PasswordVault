#include "PasswordStrength.h"

#include <cctype>
#include <string_view>

namespace Core
{
    ////////////////////////////////////////////////////////////////////////////////
    static StrengthLevel classifyCategoryCount(std::size_t categoryCount)
    {
        if (categoryCount >= 3)
        {
            return StrengthLevel::Strong;
        }
        if (categoryCount == 2)
        {
            return StrengthLevel::Medium;
        }
        return StrengthLevel::Weak;
    }

    ////////////////////////////////////////////////////////////////////////////////
    PasswordStrength evaluatePasswordStrength(std::string_view password)
    {
        PasswordStrength strength;
        strength.length = password.size();

        if (strength.length < 8)
        {
            strength.lengthLevel = StrengthLevel::Weak;
        }
        else if (strength.length <= 12)
        {
            strength.lengthLevel = StrengthLevel::Medium;
        }
        else
        {
            strength.lengthLevel = StrengthLevel::Strong;
        }

        for (const char character : password)
        {
            const unsigned char byte = static_cast<unsigned char>(character);
            if (std::isalpha(byte) != 0)
            {
                strength.hasLetters = true;
                if (std::isupper(byte) != 0)
                {
                    strength.hasUppercase = true;
                }
                if (std::islower(byte) != 0)
                {
                    strength.hasLowercase = true;
                }
            }
            else if (std::isdigit(byte) != 0)
            {
                strength.hasNumbers = true;
            }
            else
            {
                strength.hasSymbols = true;
            }
        }

        strength.categoryCount = static_cast<std::size_t>(strength.hasLetters) +
            static_cast<std::size_t>(strength.hasNumbers) +
            static_cast<std::size_t>(strength.hasSymbols);
        strength.contentLevel = classifyCategoryCount(strength.categoryCount);
        strength.caseLevel = strength.hasUppercase && strength.hasLowercase
            ? StrengthLevel::Strong
            : StrengthLevel::Weak;
        return strength;
    }
}
