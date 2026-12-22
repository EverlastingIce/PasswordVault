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

        // Runs the interactive menu loop until the user exits or input ends.
        // Returns the process exit code.
        int run();

    private:
        enum class InputStatus
        {
            Ok,
            Invalid,
            EndOfInput
        };

        std::istream& m_in;
        std::ostream& m_out;
        std::filesystem::path m_appDir;
        bool m_endOfInput{false};
        std::string m_notice{};

        InputStatus readNumber(int& value);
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
            const Safe::SafeContents& contents);
        void showAppEntry(const std::filesystem::path& vaultPath, const std::filesystem::path& safePath,
            const std::string& appName, const Safe::AppEntry& entry);
        void addAppToSafe(const std::filesystem::path& safePath, const std::string& safePassword,
            Safe::SafeContents& contents);

        static std::string trim(const std::string& text);
    };
}
