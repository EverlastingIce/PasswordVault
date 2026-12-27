#include "Cli.h"

#include <cstddef>
#include <exception>
#include <istream>
#include <ostream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "ProgressBar.h"
#include "Safe.h"
#include "SafeFile.h"
#include "StringUtils.h"
#include "TerminalAnsi.h"
#include "Validation.h"

namespace Cli
{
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

            std::string password;
            if (!promptConfirmedPassword("Enter a password for the new safe: ",
                "Confirm the password for the new safe: ", password,
                "Passwords do not match. Safe [" + name + "] was not created."))
            {
                return;
            }

            ProgressBar progress(m_out, "Encrypting safe");
            Safe::Safe safe(m_appDir, vaultName);
            safe.createNewSafeFile(name, password,
                [&progress](int percent) { progress.update(percent); });
            m_notice = "Created safe [" + name + "] in vault [" + vaultName + "]";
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
        if (const auto error = Safe::appNameError(contents, appName, safeName))
        {
            m_notice = *error;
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
        if (const auto error = Safe::usernameError(username))
        {
            m_notice = *error;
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
    void Cli::editAppInSafe(const std::filesystem::path& safePath, const std::string& safePassword,
        Safe::SafeContents& contents, const std::string& appName)
    {
        const std::string safeName = safePath.filename().string();
        if (const auto error = Safe::missingAppError(contents, appName, safeName))
        {
            m_notice = *error;
            return;
        }
        const Safe::AppEntry currentEntry = contents.apps.at(appName);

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
        if (const auto error = Safe::usernameError(username))
        {
            m_notice = *error;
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
            const YesNoAnswer keepAnswer = promptYesNo(
                "Keep the current additional information? (y/n): ", true);
            if (keepAnswer == YesNoAnswer::EndOfInput)
            {
                return;
            }
            changeAdditionalInformation = keepAnswer == YesNoAnswer::No;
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
}
