#include "Cli.h"

#include <array>
#include <exception>
#include <string>
#include <string_view>
#include <utility>

#include "PasswordGenerator.h"
#include "PasswordStrengthDisplay.h"
#include "Validation.h"

namespace Cli
{
    ////////////////////////////////////////////////////////////////////////////////
    bool Cli::promptConfirmedPassword(std::string_view entryPrompt,
        std::string_view confirmationPrompt, std::string& password,
        const std::string& mismatchNotice)
    {
        for (;;)
        {
            std::string entry;
            if (!promptPassword(entryPrompt, entry))
            {
                if (!m_endOfInput)
                {
                    m_notice = "Password entry cancelled.";
                }
                return false;
            }
            if (const auto error = Safe::passwordError(entry))
            {
                m_notice = *error;
                return false;
            }

            std::string confirmation;
            if (!promptPassword(confirmationPrompt, confirmation, false))
            {
                if (!m_endOfInput)
                {
                    m_notice = "Password entry cancelled.";
                }
                return false;
            }

            if (entry == confirmation)
            {
                password = std::move(entry);
                return true;
            }

            m_out << "\nPasswords do not match.\n";
            const YesNoAnswer answer =
                promptYesNo("Do you want to retry entering the password? (y/n): ", false);
            if (answer == YesNoAnswer::EndOfInput)
            {
                return false;
            }
            if (answer == YesNoAnswer::No)
            {
                m_notice = mismatchNotice;
                return false;
            }
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    bool Cli::promptNewAppPassword(const std::string& appName, const std::string& safeName,
        bool editing, std::string& password)
    {
        const std::string entryPrompt = editing
            ? "Enter a new password for app [" + appName + "]: "
            : "Enter a password for app [" + appName + "]: ";
        const std::string confirmationPrompt = editing
            ? "Confirm the new password for app [" + appName + "]: "
            : "Confirm the password for app [" + appName + "]: ";
        const std::string mismatchNotice = "Passwords do not match. App [" + appName + "] was not " +
            std::string(editing ? "updated in safe [" : "added to safe [") + safeName + "].";

        return promptConfirmedPassword(entryPrompt, confirmationPrompt, password, mismatchNotice);
    }

    ////////////////////////////////////////////////////////////////////////////////
    bool Cli::promptGeneratedPassword(const std::string& appName, std::string& password)
    {
        for (;;)
        {
            m_out << "\nGenerate a new password for app [" << appName << "]:\n";
            m_out << "  0. Go back\n";
            m_out << "  1. " << Core::passwordDifficultyLabel(Core::StrengthLevel::Weak) << "\n";
            m_out << "  2. " << Core::passwordDifficultyLabel(Core::StrengthLevel::Medium) << "\n";
            m_out << "  3. " << Core::passwordDifficultyLabel(Core::StrengthLevel::Strong) << "\n";
            m_out << "  4. Complex generation (choose length and character types)\n";
            m_out << "Choose a difficulty: ";

            int rawChoice = static_cast<int>(DifficultyChoice::Invalid);
            const InputStatus status = readNumber(rawChoice);
            if (status == InputStatus::EndOfInput)
            {
                return false;
            }
            if (status == InputStatus::Invalid ||
                rawChoice < static_cast<int>(DifficultyChoice::GoBack) ||
                rawChoice > static_cast<int>(DifficultyChoice::Complex))
            {
                m_out << "Invalid option. Please choose a number from the menu.\n";
                continue;
            }

            Core::StrengthLevel difficulty = Core::StrengthLevel::Weak;
            switch (static_cast<DifficultyChoice>(rawChoice))
            {
            case DifficultyChoice::GoBack:
                return false;
            case DifficultyChoice::Complex:
            {
                const ComplexGeneratorResult result = promptComplexGeneratedPassword(appName, password);
                if (result == ComplexGeneratorResult::Accepted)
                {
                    return true;
                }
                if (result == ComplexGeneratorResult::EndOfInput)
                {
                    return false;
                }
                continue;
            }
            case DifficultyChoice::Weak:
                difficulty = Core::StrengthLevel::Weak;
                break;
            case DifficultyChoice::Medium:
                difficulty = Core::StrengthLevel::Medium;
                break;
            case DifficultyChoice::Strong:
                difficulty = Core::StrengthLevel::Strong;
                break;
            case DifficultyChoice::Invalid:
                continue;
            }

            std::string generated;
            try
            {
                generated = Core::generatePassword(difficulty);
            }
            catch (const std::exception& error)
            {
                m_out << "Could not generate password: " << error.what() << "\n";
                continue;
            }

            const GeneratedPasswordDecision decision = confirmGeneratedPassword(generated, password);
            if (decision == GeneratedPasswordDecision::Accept)
            {
                return true;
            }
            if (decision == GeneratedPasswordDecision::EndOfInput)
            {
                return false;
            }
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    Cli::GeneratedPasswordDecision Cli::confirmGeneratedPassword(const std::string& generated,
        std::string& password)
    {
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength(generated);
        const Core::PasswordPatternResult patterns = Core::checkPasswordPatterns(generated);
        const std::array<std::string, 4> rows = formatPasswordStrengthRows(strength, patterns);
        m_out << "\nGenerated password: " << generated << "\n";
        for (const std::string& row : rows)
        {
            m_out << row << "\n";
        }

        const YesNoAnswer answer = promptYesNo("Accept this password? (y/n): ", false);
        if (answer == YesNoAnswer::EndOfInput)
        {
            return GeneratedPasswordDecision::EndOfInput;
        }
        if (answer == YesNoAnswer::No)
        {
            return GeneratedPasswordDecision::Reject;
        }
        password = generated;
        return GeneratedPasswordDecision::Accept;
    }

    ////////////////////////////////////////////////////////////////////////////////
    Cli::ComplexGeneratorResult Cli::promptComplexGeneratedPassword(const std::string& appName,
        std::string& password)
    {
        Core::PasswordGenerationOptions options;
        for (;;)
        {
            m_out << "\nComplex password generation for app [" << appName << "]:\n";
            m_out << "  0. Go back\n";
            m_out << "  1. Lowercase letters [" << (options.includeLowercase ? "on" : "off") << "]\n";
            m_out << "  2. Uppercase letters [" << (options.includeUppercase ? "on" : "off") << "]\n";
            m_out << "  3. Numbers [" << (options.includeNumbers ? "on" : "off") << "]\n";
            m_out << "  4. Symbols [" << (options.includeSymbols ? "on" : "off") << "]\n";
            m_out << "  5. Password length: " << options.length << "\n";
            m_out << "  6. Generate password\n";
            m_out << "Choose an option: ";

            int rawChoice = static_cast<int>(ComplexOptionChoice::Invalid);
            const InputStatus status = readNumber(rawChoice);
            if (status == InputStatus::EndOfInput)
            {
                return ComplexGeneratorResult::EndOfInput;
            }
            if (status == InputStatus::Invalid ||
                rawChoice < static_cast<int>(ComplexOptionChoice::GoBack) ||
                rawChoice > static_cast<int>(ComplexOptionChoice::Generate))
            {
                m_out << "Invalid option. Please choose a number from the menu.\n";
                continue;
            }

            switch (static_cast<ComplexOptionChoice>(rawChoice))
            {
            case ComplexOptionChoice::GoBack:
                return ComplexGeneratorResult::Back;
            case ComplexOptionChoice::ToggleLowercase:
                options.includeLowercase = !options.includeLowercase;
                break;
            case ComplexOptionChoice::ToggleUppercase:
                options.includeUppercase = !options.includeUppercase;
                break;
            case ComplexOptionChoice::ToggleNumbers:
                options.includeNumbers = !options.includeNumbers;
                break;
            case ComplexOptionChoice::ToggleSymbols:
                options.includeSymbols = !options.includeSymbols;
                break;
            case ComplexOptionChoice::SetLength:
            {
                m_out << "Enter the password length ("
                      << Core::MIN_GENERATED_PASSWORD_LENGTH << '-'
                      << Core::MAX_GENERATED_PASSWORD_LENGTH << "): ";
                int length = 0;
                const InputStatus lengthStatus = readNumber(length);
                if (lengthStatus == InputStatus::EndOfInput)
                {
                    return ComplexGeneratorResult::EndOfInput;
                }
                if (lengthStatus == InputStatus::Invalid ||
                    length < static_cast<int>(Core::MIN_GENERATED_PASSWORD_LENGTH) ||
                    length > static_cast<int>(Core::MAX_GENERATED_PASSWORD_LENGTH))
                {
                    m_out << "Invalid length. Please enter a number between "
                          << Core::MIN_GENERATED_PASSWORD_LENGTH << " and "
                          << Core::MAX_GENERATED_PASSWORD_LENGTH << ".\n";
                    continue;
                }
                options.length = static_cast<std::size_t>(length);
                break;
            }
            case ComplexOptionChoice::Generate:
            {
                std::string generated;
                try
                {
                    generated = Core::generatePassword(options);
                }
                catch (const std::exception& error)
                {
                    m_out << "Could not generate password: " << error.what() << "\n";
                    continue;
                }

                const GeneratedPasswordDecision decision =
                    confirmGeneratedPassword(generated, password);
                if (decision == GeneratedPasswordDecision::Accept)
                {
                    return ComplexGeneratorResult::Accepted;
                }
                if (decision == GeneratedPasswordDecision::EndOfInput)
                {
                    return ComplexGeneratorResult::EndOfInput;
                }
                continue;
            }
            case ComplexOptionChoice::Invalid:
                continue;
            }
        }
    }
}
