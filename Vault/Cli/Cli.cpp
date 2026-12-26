#include "Cli.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <iostream>
#include <istream>
#include <ostream>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <conio.h>
#include <io.h>
#include <windows.h>
#endif

#include "PasswordGenerator.h"
#include "PasswordPattern.h"
#include "PasswordStrength.h"
#include "PasswordStrengthDisplay.h"
#include "ProgressBar.h"
#include "Safe.h"
#include "SafeFile.h"
#include "StringUtils.h"

namespace Cli
{
    // Clears the visible screen and scrollback, then moves the cursor home.
    constexpr std::string_view CLEAR_SCREEN_SEQUENCE{"\x1b[2J\x1b[3J\x1b[H"};
    // DECSC/DECRC save and restore the cursor without clearing or scrolling.
    constexpr std::string_view SAVE_CURSOR{"\x1b" "7"};
    constexpr std::string_view RESTORE_CURSOR{"\x1b" "8"};
    constexpr std::string_view ERASE_LINE{"\x1b[2K"};
    constexpr std::string_view ERASE_TO_LINE_END{"\x1b[K"};
    // The strength meter always occupies exactly four rows above the prompt.
    constexpr std::string_view MOVE_UP_FOUR_LINES{"\x1b[4A"};

#ifdef _WIN32
    ////////////////////////////////////////////////////////////////////////////////
    static std::size_t consoleColumns()
    {
        CONSOLE_SCREEN_BUFFER_INFO info{};
        const HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
        if (handle != nullptr && handle != INVALID_HANDLE_VALUE &&
            GetConsoleScreenBufferInfo(handle, &info))
        {
            const int width = info.srWindow.Right - info.srWindow.Left + 1;
            if (width > 0)
            {
                return static_cast<std::size_t>(width);
            }
        }
        return 80;
    }
#endif

    ////////////////////////////////////////////////////////////////////////////////
    static std::string normalizedAnswer(std::string_view answer)
    {
        std::string normalized = Core::trim(answer);
        std::transform(normalized.begin(), normalized.end(), normalized.begin(),
            [](unsigned char character)
            {
                return static_cast<char>(std::tolower(character));
            });
        return normalized;
    }

    ////////////////////////////////////////////////////////////////////////////////
    Cli::Cli(std::istream& input, std::ostream& output, std::filesystem::path appDir)
        : m_in(input), m_out(output), m_appDir(std::move(appDir))
    {
    }

    ////////////////////////////////////////////////////////////////////////////////
    int Cli::run()
    {
        while (!m_endOfInput)
        {
            showMainMenu();

            int choice = -1;
            const InputStatus status = readNumber(choice);
            if (status == InputStatus::EndOfInput)
            {
                break;
            }
            if (status == InputStatus::Invalid)
            {
                m_notice = "Invalid option. Please choose a number from the menu.";
                continue;
            }

            switch (choice)
            {
            case 0:
                m_out << "Goodbye.\n";
                return 0;
            case 1:
                startNewVault();
                break;
            case 2:
                openFolderMenu();
                break;
            default:
                m_notice = "Invalid option. Please choose a number from the menu.";
                break;
            }
        }

        return 0;
    }

    ////////////////////////////////////////////////////////////////////////////////
    void Cli::clearScreen() const
    {
        m_out << CLEAR_SCREEN_SEQUENCE;
        m_out.flush();
    }

    ////////////////////////////////////////////////////////////////////////////////
    void Cli::drawTitle(std::string_view title) const
    {
        m_out << "========================================\n";
        m_out << title << "\n";
        m_out << "========================================\n";
    }

    ////////////////////////////////////////////////////////////////////////////////
    void Cli::drawNotice()
    {
        if (!m_notice.empty())
        {
            m_out << m_notice << "\n\n";
            m_notice.clear();
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void Cli::showMainMenu()
    {
        clearScreen();
        drawTitle("Password Vault");
        drawNotice();

        m_out << "  0. Quit\n";
        m_out << "  1. Start a new vault (Create the basic folder)\n";
        m_out << "  2. Open a folder\n";
        m_out << "Choose an option: ";
    }

    ////////////////////////////////////////////////////////////////////////////////
    void Cli::startNewVault()
    {
        m_out << "\nEnter a name for the new vault (leave empty for the default \"Vault\"): ";
        m_out.flush();

        std::string name;
        if (!std::getline(m_in, name))
        {
            m_endOfInput = true;
            return;
        }

        name = Core::trim(name);
        if (name.empty())
        {
            name = std::string(Safe::Safe::VAULT_DIR_NAME);
        }

        try
        {
            if (!Safe::Safe::isValidVaultFolderName(name))
            {
                m_notice = "Invalid vault name [" + name + "]. Use a single folder name without reserved characters.";
                return;
            }

            const std::filesystem::path folderPath = m_appDir / name;
            std::error_code ec;
            if (std::filesystem::exists(folderPath, ec) && !ec)
            {
                m_notice = "A vault folder named [" + name + "] already exists at " + folderPath.string();
                return;
            }

            Safe::Safe safe(m_appDir, name);
            m_notice = "Created vault folder [" + name + "] at " + safe.vaultDir().string() +
                "\nOpen the folder to create a new safe.";
        }
        catch (const std::exception& error)
        {
            m_notice = std::string("Could not create vault: ") + error.what();
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void Cli::openFolderMenu()
    {
        while (!m_endOfInput)
        {
            std::vector<std::filesystem::path> folders;
            try
            {
                folders = Safe::Safe::listVaultFolders(m_appDir);
            }
            catch (const std::exception& error)
            {
                m_notice = std::string("Could not list vault folders: ") + error.what();
                return;
            }

            if (folders.empty())
            {
                m_notice = "No vault folders exist yet. Start a new vault first.";
                return;
            }

            clearScreen();
            drawTitle("Open a folder");
            drawNotice();

            m_out << "Existing folders:\n";
            m_out << "  0. Go back\n";
            for (std::size_t index = 0; index < folders.size(); ++index)
            {
                m_out << "  " << (index + 1) << ". " << folders[index].filename().string() << "\n";
            }
            m_out << "Select a folder: ";

            int choice = -1;
            const InputStatus status = readNumber(choice);
            if (status == InputStatus::EndOfInput)
            {
                return;
            }
            if (status == InputStatus::Invalid || choice < 0 || choice > static_cast<int>(folders.size()))
            {
                m_notice = "Invalid option. Please choose a number from the list.";
                continue;
            }
            if (choice == 0)
            {
                return;
            }

            runOpenedFolder(folders[static_cast<std::size_t>(choice - 1)]);
            return;
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void Cli::runOpenedFolder(const std::filesystem::path& folderPath)
    {
        const std::string folderName = folderPath.filename().string();

        while (!m_endOfInput)
        {
            clearScreen();
            drawTitle("Folder: " + folderName);
            drawNotice();

            m_out << "  0. Go back (close folder)\n";
            m_out << "  1. Create a new safe\n";
            m_out << "  2. Open a safe\n";
            m_out << "Choose an option: ";

            int choice = -1;
            const InputStatus status = readNumber(choice);
            if (status == InputStatus::EndOfInput)
            {
                return;
            }
            if (status == InputStatus::Invalid)
            {
                m_notice = "Invalid option. Please choose a number from the menu.";
                continue;
            }

            switch (choice)
            {
            case 1:
                createSafeInVault(folderPath);
                break;
            case 2:
                openSafeMenu(folderPath);
                break;
            case 0:
                return;
            default:
                m_notice = "Invalid option. Please choose a number from the menu.";
                break;
            }
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void Cli::createSafeInVault(const std::filesystem::path& vaultPath)
    {
        const std::string vaultName = vaultPath.filename().string();

        m_out << "\nEnter a name for the new safe (must end in .vt): ";
        m_out.flush();

        std::string name;
        if (!std::getline(m_in, name))
        {
            m_endOfInput = true;
            return;
        }

        name = Core::trim(name);

        try
        {
            if (!Safe::Safe::isValidVaultFileName(name))
            {
                m_notice = "Invalid safe name [" + name + "]. Expected a plain file name ending in .vt.";
                return;
            }

            const std::filesystem::path safePath = vaultPath / name;
            std::error_code ec;
            if (std::filesystem::exists(safePath, ec) && !ec)
            {
                m_notice = "A safe named [" + name + "] already exists in vault [" + vaultName + "]";
                return;
            }

            for (;;)
            {
                std::string password;
                if (!promptPassword("Enter a password for the new safe: ", password))
                {
                    if (!m_endOfInput)
                    {
                        m_notice = "Password entry cancelled.";
                    }
                    return;
                }
                if (password.empty())
                {
                    m_notice = "Password cannot be empty.";
                    return;
                }

                std::string confirmation;
                if (!promptPassword("Confirm the password for the new safe: ", confirmation, false))
                {
                    if (!m_endOfInput)
                    {
                        m_notice = "Password entry cancelled.";
                    }
                    return;
                }

                if (password == confirmation)
                {
                    ProgressBar progress(m_out, "Encrypting safe");
                    Safe::Safe safe(m_appDir, vaultName);
                    safe.createNewSafeFile(name, password,
                        [&progress](int percent) { progress.update(percent); });
                    m_notice = "Created safe [" + name + "] in vault [" + vaultName + "]";
                    return;
                }

                m_out << "\nPasswords do not match.\n";
                for (;;)
                {
                    m_out << "Do you want to retry entering the password? (y/n): ";
                    m_out.flush();

                    std::string answer;
                    if (!std::getline(m_in, answer))
                    {
                        m_endOfInput = true;
                        return;
                    }

                    answer = normalizedAnswer(answer);

                    if (answer == "y" || answer == "yes")
                    {
                        break;
                    }
                    if (answer == "n" || answer == "no" || answer.empty())
                    {
                        m_notice = "Passwords do not match. Safe [" + name + "] was not created.";
                        return;
                    }

                    m_out << "Please answer yes or no.\n";
                }
            }
        }
        catch (const std::exception& error)
        {
            m_notice = std::string("Could not create safe: ") + error.what();
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void Cli::openSafeMenu(const std::filesystem::path& vaultPath)
    {
        const std::string vaultName = vaultPath.filename().string();

        while (!m_endOfInput)
        {
            std::vector<std::filesystem::path> safes;
            try
            {
                safes = Safe::Safe::listSafeFiles(vaultPath);
            }
            catch (const std::exception& error)
            {
                m_notice = std::string("Could not list safes: ") + error.what();
                return;
            }

            if (safes.empty())
            {
                m_notice = "No safes exist yet in vault [" + vaultName + "]. Create a new safe first.";
                return;
            }

            clearScreen();
            drawTitle("Folder: " + vaultName + " > Open a safe");
            drawNotice();

            m_out << "Existing safes:\n";
            m_out << "  0. Go back\n";
            for (std::size_t index = 0; index < safes.size(); ++index)
            {
                m_out << "  " << (index + 1) << ". " << safes[index].filename().string() << "\n";
            }
            m_out << "Select a safe: ";

            int choice = -1;
            const InputStatus status = readNumber(choice);
            if (status == InputStatus::EndOfInput)
            {
                return;
            }
            if (status == InputStatus::Invalid || choice < 0 || choice > static_cast<int>(safes.size()))
            {
                m_notice = "Invalid option. Please choose a number from the list.";
                continue;
            }
            if (choice == 0)
            {
                return;
            }

            const std::filesystem::path& safePath = safes[static_cast<std::size_t>(choice - 1)];
            const std::string safeName = safePath.filename().string();

            std::string password;
            if (!promptPassword("Enter the password for safe [" + safeName + "]: ", password, false))
            {
                if (!m_endOfInput)
                {
                    m_notice = "Password entry cancelled.";
                }
                return;
            }

            Safe::SafeContents contents;
            try
            {
                ProgressBar progress(m_out, "Decrypting safe");
                contents = Safe::SafeFile::load(safePath, password,
                    [&progress](int percent) { progress.update(percent); });
            }
            catch (const Safe::AuthenticationError&)
            {
                m_notice = "Incorrect password for safe [" + safeName + "]";
                continue;
            }
            catch (const std::exception& error)
            {
                m_notice = "Could not open safe [" + safeName + "]: " + error.what();
                continue;
            }

            runOpenedSafe(vaultPath, safePath, password, contents);
            return;
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void Cli::runOpenedSafe(const std::filesystem::path& vaultPath, const std::filesystem::path& safePath,
        const std::string& safePassword, Safe::SafeContents& contents)
    {
        const std::string title = "Folder: " + vaultPath.filename().string() +
            " > Safe: " + safePath.filename().string();

        while (!m_endOfInput)
        {
            clearScreen();
            drawTitle(title);
            drawNotice();

            m_out << "  0. Go back (close safe)\n";
            m_out << "  1. Check the safe app list\n";
            m_out << "  2. Add a new app\n";
            m_out << "Choose an option: ";

            int choice = -1;
            const InputStatus status = readNumber(choice);
            if (status == InputStatus::EndOfInput)
            {
                return;
            }
            if (status == InputStatus::Invalid)
            {
                m_notice = "Invalid option. Please choose a number from the menu.";
                continue;
            }

            switch (choice)
            {
            case 0:
                return;
            case 1:
                showAppList(vaultPath, safePath, safePassword, contents);
                break;
            case 2:
                addAppToSafe(safePath, safePassword, contents);
                break;
            default:
                m_notice = "Invalid option. Please choose a number from the menu.";
                break;
            }
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void Cli::showAppList(const std::filesystem::path& vaultPath, const std::filesystem::path& safePath,
        const std::string& safePassword, Safe::SafeContents& contents)
    {
        const std::string safeName = safePath.filename().string();
        const std::string listTitle = "Folder: " + vaultPath.filename().string() +
            " > Safe: " + safeName + " > App list";

        if (contents.apps.empty())
        {
            m_notice = "Safe [" + safeName + "] has no apps yet.";
            return;
        }

        while (!m_endOfInput)
        {
            clearScreen();
            drawTitle(listTitle);
            drawNotice();

            const std::vector<std::string> appNames = Safe::appNames(contents);

            m_out << "Apps in safe [" << safeName << "]:\n";
            m_out << "  0. Go back\n";
            for (std::size_t index = 0; index < appNames.size(); ++index)
            {
                m_out << "  " << (index + 1) << ". " << appNames[index] << "\n";
            }
            m_out << "Select an app: ";

            int choice = -1;
            const InputStatus status = readNumber(choice);
            if (status == InputStatus::EndOfInput)
            {
                return;
            }
            if (status == InputStatus::Invalid || choice < 0 || choice > static_cast<int>(appNames.size()))
            {
                m_notice = "Invalid option. Please choose a number from the list.";
                continue;
            }
            if (choice == 0)
            {
                return;
            }

            const std::string& appName = appNames[static_cast<std::size_t>(choice - 1)];
            showAppEntry(vaultPath, safePath, safePassword, contents, appName);
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void Cli::showAppEntry(const std::filesystem::path& vaultPath, const std::filesystem::path& safePath,
        const std::string& safePassword, Safe::SafeContents& contents, const std::string& appName)
    {
        const std::string title = "Folder: " + vaultPath.filename().string() +
            " > Safe: " + safePath.filename().string() + " > App: " + appName;

        while (!m_endOfInput)
        {
            const auto iterator = contents.apps.find(appName);
            if (iterator == contents.apps.end())
            {
                return;
            }
            const Safe::AppEntry& entry = iterator->second;

            clearScreen();
            drawTitle(title);
            drawNotice();

            m_out << "App: " << appName << "\n";
            m_out << "Username: " << entry.username << "\n";
            m_out << "Password: " << entry.password << "\n";
            m_out << "Additional information: " << entry.additionalInformation << "\n\n";
            m_out << "0. Go back\n";
            m_out << "1. Edit app\n";
            m_out << "Choose an option: ";

            int choice = -1;
            const InputStatus status = readNumber(choice);
            if (status == InputStatus::EndOfInput)
            {
                return;
            }
            if (status == InputStatus::Ok && choice == 0)
            {
                return;
            }
            if (status == InputStatus::Ok && choice == 1)
            {
                editAppInSafe(safePath, safePassword, contents, appName);
                continue;
            }

            m_notice = "Invalid option. Please choose a number from the menu.";
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void Cli::addAppToSafe(const std::filesystem::path& safePath, const std::string& safePassword,
        Safe::SafeContents& contents)
    {
        const std::string safeName = safePath.filename().string();

        m_out << "\nEnter a name for the new app: ";
        m_out.flush();

        std::string appName;
        if (!std::getline(m_in, appName))
        {
            m_endOfInput = true;
            return;
        }

        appName = Core::trim(appName);
        if (appName.empty())
        {
            m_notice = "App name cannot be empty.";
            return;
        }
        if (contents.apps.contains(appName))
        {
            m_notice = "An app named [" + appName + "] already exists in safe [" + safeName + "]";
            return;
        }

        m_out << "Enter the username for app [" << appName << "]: ";
        m_out.flush();

        std::string username;
        if (!std::getline(m_in, username))
        {
            m_endOfInput = true;
            return;
        }

        username = Core::trim(username);
        if (username.empty())
        {
            m_notice = "Username cannot be empty.";
            return;
        }

        std::string appPassword;
        for (;;)
        {
            m_out << "\nSet the password for app [" << appName << "]:\n";
            m_out << "  0. Go back\n";
            m_out << "  1. Enter a new password\n";
            m_out << "  2. Generate a new password\n";
            m_out << "Choose an option: ";

            int rawPasswordChoice = static_cast<int>(PasswordChoice::Invalid);
            const InputStatus status = readNumber(rawPasswordChoice);
            if (status == InputStatus::EndOfInput)
            {
                return;
            }
            if (status == InputStatus::Invalid ||
                rawPasswordChoice < static_cast<int>(PasswordChoice::GoBack) ||
                rawPasswordChoice > static_cast<int>(PasswordChoice::Generate))
            {
                m_out << "Invalid option. Please choose a number from the menu.\n";
                continue;
            }

            bool passwordReady = false;
            switch (static_cast<PasswordChoice>(rawPasswordChoice))
            {
            case PasswordChoice::GoBack:
                return;
            case PasswordChoice::Generate:
                passwordReady = promptGeneratedPassword(appName, appPassword);
                if (!passwordReady && m_endOfInput)
                {
                    return;
                }
                break;
            case PasswordChoice::Manual:
                if (!promptNewAppPassword(appName, safeName, false, appPassword))
                {
                    return;
                }
                passwordReady = true;
                break;
            case PasswordChoice::Invalid:
                break;
            }

            if (passwordReady)
            {
                break;
            }
        }

        m_out << "\nEnter additional information for app [" << appName << "]: ";
        m_out.flush();

        std::string additionalInformation;
        if (!std::getline(m_in, additionalInformation))
        {
            m_endOfInput = true;
            return;
        }
        additionalInformation = Core::trim(additionalInformation);

        try
        {
            Safe::SafeContents updated;
            {
                ProgressBar progress(m_out, "Encrypting safe");
                updated = Safe::SafeFile::addApp(safePath, contents, appName,
                    Safe::AppEntry{username, appPassword, additionalInformation}, safePassword,
                    [&progress](int percent) { progress.update(percent); });
            }
            contents = std::move(updated);
            m_notice = "Added app [" + appName + "] to safe [" + safeName + "]";
        }
        catch (const std::exception& error)
        {
            m_notice = std::string("Could not add app: ") + error.what();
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
            if (entry.empty())
            {
                m_notice = "Password cannot be empty.";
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
            for (;;)
            {
                m_out << "Do you want to retry entering the password? (y/n): ";
                m_out.flush();

                std::string answer;
                if (!std::getline(m_in, answer))
                {
                    m_endOfInput = true;
                    return false;
                }

                answer = normalizedAnswer(answer);

                if (answer == "y" || answer == "yes")
                {
                    break;
                }
                if (answer == "n" || answer == "no" || answer.empty())
                {
                    m_notice = "Passwords do not match. App [" + appName + "] was not " +
                        std::string(editing ? "updated in safe [" : "added to safe [") + safeName + "].";
                    return false;
                }

                m_out << "Please answer yes or no.\n";
            }
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void Cli::editAppInSafe(const std::filesystem::path& safePath, const std::string& safePassword,
        Safe::SafeContents& contents, const std::string& appName)
    {
        const std::string safeName = safePath.filename().string();
        const auto iterator = contents.apps.find(appName);
        if (iterator == contents.apps.end())
        {
            m_notice = "App [" + appName + "] does not exist in safe [" + safeName + "]";
            return;
        }
        const Safe::AppEntry currentEntry = iterator->second;

        m_out << "\nEdit app [" << appName << "] (the app name cannot be changed)\n";
        m_out << "Current username: " << currentEntry.username << "\n";
        m_out << "Enter the new username for app [" << appName << "] (leave empty to keep current): ";
        m_out.flush();

        std::string usernameLine;
        if (!std::getline(m_in, usernameLine))
        {
            m_endOfInput = true;
            return;
        }
        std::string username = Core::trim(usernameLine);
        if (username.empty())
        {
            username = currentEntry.username;
        }
        if (username.empty())
        {
            m_notice = "Username cannot be empty.";
            return;
        }

        std::string appPassword;
        for (;;)
        {
            m_out << "\nSet the password for app [" << appName << "]:\n";
            m_out << "  0. Go back\n";
            m_out << "  1. Keep the current password\n";
            m_out << "  2. Enter a new password\n";
            m_out << "  3. Generate a new password\n";
            m_out << "Choose an option: ";

            int rawPasswordChoice = static_cast<int>(EditPasswordChoice::Invalid);
            const InputStatus status = readNumber(rawPasswordChoice);
            if (status == InputStatus::EndOfInput)
            {
                return;
            }
            if (status == InputStatus::Invalid ||
                rawPasswordChoice < static_cast<int>(EditPasswordChoice::GoBack) ||
                rawPasswordChoice > static_cast<int>(EditPasswordChoice::Generate))
            {
                m_out << "Invalid option. Please choose a number from the menu.\n";
                continue;
            }

            bool passwordReady = false;
            switch (static_cast<EditPasswordChoice>(rawPasswordChoice))
            {
            case EditPasswordChoice::GoBack:
                return;
            case EditPasswordChoice::Keep:
                appPassword = currentEntry.password;
                passwordReady = true;
                break;
            case EditPasswordChoice::Manual:
                if (!promptNewAppPassword(appName, safeName, true, appPassword))
                {
                    return;
                }
                passwordReady = true;
                break;
            case EditPasswordChoice::Generate:
                passwordReady = promptGeneratedPassword(appName, appPassword);
                if (!passwordReady && m_endOfInput)
                {
                    return;
                }
                break;
            case EditPasswordChoice::Invalid:
                break;
            }

            if (passwordReady)
            {
                break;
            }
        }

        std::string additionalInformation = currentEntry.additionalInformation;
        bool changeAdditionalInformation = true;
        if (!currentEntry.additionalInformation.empty())
        {
            m_out << "\nCurrent additional information: " << currentEntry.additionalInformation << "\n";
            for (;;)
            {
                m_out << "Keep the current additional information? (y/n): ";
                m_out.flush();

                std::string answer;
                if (!std::getline(m_in, answer))
                {
                    m_endOfInput = true;
                    return;
                }

                answer = normalizedAnswer(answer);
                if (answer.empty() || answer == "y" || answer == "yes")
                {
                    changeAdditionalInformation = false;
                    break;
                }
                if (answer == "n" || answer == "no")
                {
                    break;
                }

                m_out << "Please answer yes or no.\n";
            }
        }

        if (changeAdditionalInformation)
        {
            m_out << "Enter additional information for app [" << appName << "]: ";
            m_out.flush();

            std::string line;
            if (!std::getline(m_in, line))
            {
                m_endOfInput = true;
                return;
            }
            additionalInformation = Core::trim(line);
        }

        try
        {
            Safe::SafeContents updated;
            {
                ProgressBar progress(m_out, "Encrypting safe");
                updated = Safe::SafeFile::updateApp(safePath, contents, appName,
                    Safe::AppEntry{username, appPassword, additionalInformation}, safePassword,
                    [&progress](int percent) { progress.update(percent); });
            }
            contents = std::move(updated);
            m_notice = "Updated app [" + appName + "] in safe [" + safeName + "]";
        }
        catch (const std::exception& error)
        {
            m_notice = std::string("Could not update app: ") + error.what();
        }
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
        m_out << "\nGenerated password: " << generated << "\n";
        m_out << formatLengthStrength(strength) << "\n";
        m_out << formatContentStrength(strength) << "\n";
        m_out << formatCaseStrength(strength) << "\n";
        m_out << formatPatternWarning(patterns) << "\n";

        for (;;)
        {
            m_out << "Accept this password? (y/n): ";
            m_out.flush();

            std::string answer;
            if (!std::getline(m_in, answer))
            {
                m_endOfInput = true;
                return GeneratedPasswordDecision::EndOfInput;
            }

            answer = normalizedAnswer(answer);
            if (answer == "y" || answer == "yes")
            {
                password = generated;
                return GeneratedPasswordDecision::Accept;
            }
            if (answer == "n" || answer == "no" || answer.empty())
            {
                return GeneratedPasswordDecision::Reject;
            }

            m_out << "Please answer yes or no.\n";
        }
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

    ////////////////////////////////////////////////////////////////////////////////
    bool Cli::promptPassword(std::string_view prompt, std::string& password, bool showStrength)
    {
        password.clear();

#ifdef _WIN32
        if (isInteractiveConsole())
        {
            if (showStrength)
            {
                // Draw the initial strength rows above the prompt so the prompt line
                // stays last and typing happens directly after the colon.
                const Core::PasswordStrength initial = Core::evaluatePasswordStrength(password);
                const Core::PasswordPatternResult initialPatterns =
                    Core::checkPasswordPatterns(password);
                m_out << '\n'
                      << formatLengthStrength(initial) << '\n'
                      << formatContentStrength(initial) << '\n'
                      << formatCaseStrength(initial) << '\n'
                      << formatPatternWarning(initialPatterns) << '\n'
                      << prompt;
            }
            else
            {
                m_out << '\n' << prompt;
            }
            m_out.flush();
            return readPasswordInteractive(prompt, password, showStrength);
        }
#endif

        std::string line;
        if (!std::getline(m_in, line))
        {
            m_out << prompt << '\n';
            m_out.flush();
            m_endOfInput = true;
            return false;
        }

        password = std::move(line);
        if (showStrength)
        {
            const Core::PasswordStrength strength = Core::evaluatePasswordStrength(password);
            const Core::PasswordPatternResult patterns = Core::checkPasswordPatterns(password);
            // Non-interactive streams cannot redraw in place, so emit the final
            // strength rows above the prompt to match the interactive layout.
            m_out << '\n'
                  << formatLengthStrength(strength) << '\n'
                  << formatContentStrength(strength) << '\n'
                  << formatCaseStrength(strength) << '\n'
                  << formatPatternWarning(patterns) << '\n'
                  << prompt << '\n';
        }
        else
        {
            m_out << '\n' << prompt << '\n';
        }
        m_out.flush();
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////
    bool Cli::isInteractiveConsole() const
    {
#ifdef _WIN32
        return &m_in == &std::cin && &m_out == &std::cout &&
            _isatty(_fileno(stdin)) != 0 && _isatty(_fileno(stdout)) != 0;
#else
        return false;
#endif
    }

#ifdef _WIN32
    ////////////////////////////////////////////////////////////////////////////////
    bool Cli::readPasswordInteractive(std::string_view prompt, std::string& password, bool showStrength)
    {
        const std::size_t lineBreak = prompt.find_last_of('\n');
        const std::size_t promptLength = lineBreak == std::string_view::npos
            ? prompt.size()
            : prompt.size() - lineBreak - 1;
        const std::size_t columns = consoleColumns();
        const std::size_t maskCapacity =
            columns > promptLength + 1 ? columns - promptLength - 1 : 0;

        // Keep the saved cursor at the end of the prompt line (before any mask
        // characters). Every redraw restores it and returns to it, so nothing
        // is duplicated and the prompt line stays put.
        m_out << SAVE_CURSOR;
        m_out.flush();

        auto redraw = [&]()
        {
            const std::size_t shownStars = password.size() < maskCapacity ? password.size() : maskCapacity;

            if (showStrength)
            {
                const Core::PasswordStrength strength = Core::evaluatePasswordStrength(password);
                const Core::PasswordPatternResult patterns = Core::checkPasswordPatterns(password);
                m_out << RESTORE_CURSOR << '\r' << MOVE_UP_FOUR_LINES
                      << ERASE_LINE << formatLengthStrength(strength) << '\n'
                      << ERASE_LINE << formatContentStrength(strength) << '\n'
                      << ERASE_LINE << formatCaseStrength(strength) << '\n'
                      << ERASE_LINE << formatPatternWarning(patterns)
                      << RESTORE_CURSOR;
            }
            else
            {
                m_out << RESTORE_CURSOR;
            }

            m_out << ERASE_TO_LINE_END << std::string(shownStars, '*');
            m_out.flush();
        };

        for (;;)
        {
            const int key = _getch();
            if (key == 0 || key == 0xE0)
            {
                // Extended key (arrows, function keys): consume the scan code and ignore it.
                (void)_getch();
                continue;
            }

            if (key == '\r' || key == '\n')
            {
                m_out << '\n';
                m_out.flush();
                return true;
            }

            if (key == 3 || key == 26)
            {
                // Ctrl+C / Ctrl+Z: clear the mask characters and cancel entry.
                m_out << RESTORE_CURSOR << ERASE_TO_LINE_END << '\n';
                m_out.flush();
                return false;
            }

            if (key == 8 || key == 127)
            {
                if (!password.empty())
                {
                    password.pop_back();
                    redraw();
                }
                continue;
            }

            if (key >= 32)
            {
                password.push_back(static_cast<char>(key));
                redraw();
            }
        }
    }
#endif

    ////////////////////////////////////////////////////////////////////////////////
    Cli::InputStatus Cli::readNumber(int& value)
    {
        m_out.flush();

        std::string line;
        if (!std::getline(m_in, line))
        {
            m_endOfInput = true;
            return InputStatus::EndOfInput;
        }

        line = Core::trim(line);
        if (line.empty())
        {
            return InputStatus::Invalid;
        }

        int parsed = 0;
        const char* begin = line.data();
        const char* end = line.data() + line.size();
        const auto [pointer, errorCode] = std::from_chars(begin, end, parsed);
        if (errorCode != std::errc{} || pointer != end)
        {
            return InputStatus::Invalid;
        }

        value = parsed;
        return InputStatus::Ok;
    }
}
