#pragma once

#include <filesystem>
#include <iosfwd>
#include <string>
#include <string_view>

#include "SafeFile.h"

namespace Cli
{
    class Cli
    {
    public:
        Cli(std::istream& input, std::ostream& output, std::filesystem::path appDir);

        int run();

    private:
        enum class InputStatus
        {
            Ok,
            Invalid,
            EndOfInput
        };

        enum class YesNoAnswer
        {
            Yes,
            No,
            EndOfInput
        };

        enum class PasswordChoice : int
        {
            Invalid = -1,
            GoBack = 0,
            Manual = 1,
            Generate = 2
        };

        enum class DifficultyChoice : int
        {
            Invalid = -1,
            GoBack = 0,
            Weak = 1,
            Medium = 2,
            Strong = 3,
            Complex = 4
        };

        enum class ComplexOptionChoice : int
        {
            Invalid = -1,
            GoBack = 0,
            ToggleLowercase = 1,
            ToggleUppercase = 2,
            ToggleNumbers = 3,
            ToggleSymbols = 4,
            SetLength = 5,
            Generate = 6
        };

        enum class GeneratedPasswordDecision
        {
            Accept,
            Reject,
            EndOfInput
        };

        enum class ComplexGeneratorResult
        {
            Accepted,
            Back,
            EndOfInput
        };

        enum class EditPasswordChoice : int
        {
            Invalid = -1,
            GoBack = 0,
            Keep = 1,
            Manual = 2,
            Generate = 3
        };

        std::istream& m_in;
        std::ostream& m_out;
        std::filesystem::path m_appDir;
        bool m_endOfInput{false};
        std::string m_notice{};

        InputStatus readNumber(int& value);
        YesNoAnswer promptYesNo(std::string_view prompt, bool emptyMeansYes);
        bool promptPassword(std::string_view prompt, std::string& password, bool showStrength = true);
        bool isInteractiveConsole() const;
#ifdef _WIN32
        bool readPasswordInteractive(std::string_view prompt, std::string& password, bool showStrength);
#endif
        void clearScreen() const;
        void drawTitle(std::string_view title) const;
        void drawNotice();
        void showMainMenu();
        void startNewVault();
        void openFolderMenu();
        void runOpenedFolder(const std::filesystem::path& folderPath);
        void createSafeInVault(const std::filesystem::path& vaultPath);
        void openSafeMenu(const std::filesystem::path& vaultPath);
        void runOpenedSafe(const std::filesystem::path& vaultPath, const std::filesystem::path& safePath,
            const std::string& safePassword, Safe::SafeContents& contents);
        void showAppList(const std::filesystem::path& vaultPath, const std::filesystem::path& safePath,
            const std::string& safePassword, Safe::SafeContents& contents);
        void showAppEntry(const std::filesystem::path& vaultPath, const std::filesystem::path& safePath,
            const std::string& safePassword, Safe::SafeContents& contents, const std::string& appName);
        void addAppToSafe(const std::filesystem::path& safePath, const std::string& safePassword,
            Safe::SafeContents& contents);
        void editAppInSafe(const std::filesystem::path& safePath, const std::string& safePassword,
            Safe::SafeContents& contents, const std::string& appName);
        bool promptConfirmedPassword(std::string_view entryPrompt,
            std::string_view confirmationPrompt, std::string& password,
            const std::string& mismatchNotice);
        bool promptNewAppPassword(const std::string& appName, const std::string& safeName,
            bool editing, std::string& password);
        bool promptGeneratedPassword(const std::string& appName, std::string& password);
        GeneratedPasswordDecision confirmGeneratedPassword(const std::string& generated,
            std::string& password);
        ComplexGeneratorResult promptComplexGeneratedPassword(const std::string& appName,
            std::string& password);
    };
}
