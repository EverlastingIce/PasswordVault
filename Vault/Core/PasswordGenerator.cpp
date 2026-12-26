#include "PasswordGenerator.h"

#include <cstdint>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "PasswordPattern.h"
#include "SecureRandom.h"

namespace Core
{
    constexpr std::size_t WEAK_LENGTH{7};
    constexpr std::size_t MEDIUM_LENGTH{10};
    constexpr std::size_t STRONG_LENGTH{16};
    constexpr std::string_view LOWERCASE_CHARACTERS{"abcdefghijklmnopqrstuvwxyz"};
    constexpr std::string_view UPPERCASE_CHARACTERS{"ABCDEFGHIJKLMNOPQRSTUVWXYZ"};
    constexpr std::string_view NUMBER_CHARACTERS{"0123456789"};
    constexpr std::string_view SYMBOL_CHARACTERS{"!@#$%^&*()-_=+[]{};:,.?"};

    ////////////////////////////////////////////////////////////////////////////////
    static std::uint32_t randomValue()
    {
        std::uint8_t bytes[4]{};
        fillSecureRandom(bytes, sizeof(bytes));
        return (static_cast<std::uint32_t>(bytes[0]) << 24) |
            (static_cast<std::uint32_t>(bytes[1]) << 16) |
            (static_cast<std::uint32_t>(bytes[2]) << 8) |
            static_cast<std::uint32_t>(bytes[3]);
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::size_t randomIndex(std::size_t bound)
    {
        const std::uint64_t range = std::uint64_t{1} << 32;
        const std::uint64_t limit = range - (range % bound);
        std::uint32_t value = 0;
        do
        {
            value = randomValue();
        } while (value >= limit);
        return static_cast<std::size_t>(value % bound);
    }

    ////////////////////////////////////////////////////////////////////////////////
    static char randomCharacter(std::string_view characters)
    {
        return characters[randomIndex(characters.size())];
    }

    ////////////////////////////////////////////////////////////////////////////////
    static void shuffle(std::string& text)
    {
        for (std::size_t index = text.size(); index > 1; --index)
        {
            const std::size_t swapIndex = randomIndex(index);
            std::swap(text[index - 1], text[swapIndex]);
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::size_t selectedCharacterTypeCount(const PasswordGenerationOptions& options)
    {
        return static_cast<std::size_t>(options.includeLowercase) +
            static_cast<std::size_t>(options.includeUppercase) +
            static_cast<std::size_t>(options.includeNumbers) +
            static_cast<std::size_t>(options.includeSymbols);
    }

    ////////////////////////////////////////////////////////////////////////////////
    static void validateGenerationOptions(const PasswordGenerationOptions& options)
    {
        if (options.length < MIN_GENERATED_PASSWORD_LENGTH ||
            options.length > MAX_GENERATED_PASSWORD_LENGTH)
        {
            throw std::invalid_argument("Password length must be between " +
                std::to_string(MIN_GENERATED_PASSWORD_LENGTH) + " and " +
                std::to_string(MAX_GENERATED_PASSWORD_LENGTH) + ".");
        }

        const std::size_t selectedTypes = selectedCharacterTypeCount(options);
        if (selectedTypes == 0)
        {
            throw std::invalid_argument("Select at least one character type.");
        }
        if (options.length < selectedTypes)
        {
            throw std::invalid_argument(
                "Password length must be at least the number of selected character types.");
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::string generateCandidate(const PasswordGenerationOptions& options)
    {
        std::string password;
        password.reserve(options.length);
        std::string allowed;

        if (options.includeLowercase)
        {
            allowed += LOWERCASE_CHARACTERS;
            password.push_back(randomCharacter(LOWERCASE_CHARACTERS));
        }
        if (options.includeUppercase)
        {
            allowed += UPPERCASE_CHARACTERS;
            password.push_back(randomCharacter(UPPERCASE_CHARACTERS));
        }
        if (options.includeNumbers)
        {
            allowed += NUMBER_CHARACTERS;
            password.push_back(randomCharacter(NUMBER_CHARACTERS));
        }
        if (options.includeSymbols)
        {
            allowed += SYMBOL_CHARACTERS;
            password.push_back(randomCharacter(SYMBOL_CHARACTERS));
        }

        while (password.size() < options.length)
        {
            password.push_back(randomCharacter(allowed));
        }

        shuffle(password);
        return password;
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::string generatePassword(const PasswordGenerationOptions& options)
    {
        validateGenerationOptions(options);

        std::string password;
        do
        {
            password = generateCandidate(options);
        } while (checkPasswordPatterns(password).hasWarnings());
        return password;
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::string generatePassword(StrengthLevel difficulty)
    {
        PasswordGenerationOptions options;
        switch (difficulty)
        {
        case StrengthLevel::Weak:
            options.length = WEAK_LENGTH;
            options.includeUppercase = false;
            options.includeNumbers = false;
            options.includeSymbols = false;
            break;
        case StrengthLevel::Medium:
            options.length = MEDIUM_LENGTH;
            options.includeSymbols = false;
            break;
        case StrengthLevel::Strong:
            options.length = STRONG_LENGTH;
            break;
        }
        return generatePassword(options);
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::string passwordDifficultyLabel(StrengthLevel difficulty)
    {
        switch (difficulty)
        {
        case StrengthLevel::Weak:
            return "Weak (" + std::to_string(WEAK_LENGTH) + " letters)";
        case StrengthLevel::Medium:
            return "Medium (" + std::to_string(MEDIUM_LENGTH) + " letters and numbers)";
        case StrengthLevel::Strong:
            return "Strong (" + std::to_string(STRONG_LENGTH) +
                " letters, numbers, and symbols)";
        }
        return {};
    }
}
