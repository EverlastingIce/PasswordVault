#include "VaultApp.h"

#include <charconv>
#include <cstring>
#include <exception>
#include <string>
#include <string_view>

#include "GuiText.h"
#include "PasswordGenerator.h"
#include "Safe.h"
#include "StringUtils.h"
#include "VaultAppConstants.h"

namespace Gui
{
    ////////////////////////////////////////////////////////////////////////////////
    static bool copyTextToClipboard(HWND owner, std::string_view text)
    {
        const std::wstring wideText = widen(text);
        const SIZE_T bytes = (wideText.size() + 1) * sizeof(wchar_t);

        if (OpenClipboard(owner) == FALSE)
        {
            return false;
        }

        bool copied = false;
        if (EmptyClipboard() != FALSE)
        {
            HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
            if (memory != nullptr)
            {
                void* target = GlobalLock(memory);
                if (target != nullptr)
                {
                    std::memcpy(target, wideText.c_str(), bytes);
                    GlobalUnlock(memory);
                    if (SetClipboardData(CF_UNICODETEXT, memory) != nullptr)
                    {
                        copied = true;
                    }
                    else
                    {
                        GlobalFree(memory);
                    }
                }
                else
                {
                    GlobalFree(memory);
                }
            }
        }
        CloseClipboard();
        return copied;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static bool promptPasswordRetry(HWND owner)
    {
        return MessageBoxW(owner,
            L"Passwords do not match.\nDo you want to retry entering the password?",
            L"Password Vault", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON1) == IDYES;
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::openFolderList()
    {
        try
        {
            m_folders = Safe::Safe::listVaultFolders(m_appDir);
        }
        catch (const std::exception& error)
        {
            setNotice(std::string("Could not list vault folders: ") + error.what());
            return;
        }

        if (m_folders.empty())
        {
            setNotice("No vault folders exist yet. Start a new vault first.");
            return;
        }
        showScreen(Screen::FolderList);
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::createVault()
    {
        std::string name = Core::trim(editText(ID_NAME_EDIT));
        if (name.empty())
        {
            name = std::string(Safe::Safe::VAULT_DIR_NAME);
        }

        try
        {
            if (!Safe::Safe::isValidVaultFolderName(name))
            {
                setNotice("Invalid vault name [" + name +
                    "]. Use a single folder name without reserved characters.");
                return;
            }

            const std::filesystem::path folderPath = m_appDir / name;
            std::error_code ec;
            if (std::filesystem::exists(folderPath, ec) && !ec)
            {
                setNotice("A vault folder named [" + name + "] already exists at " + pathText(folderPath));
                return;
            }

            Safe::Safe safe(m_appDir, name);
            m_notice = "Created vault folder [" + name + "] at " + pathText(safe.vaultDir()) +
                "\nOpen the folder to create a new safe.";
            showScreen(Screen::MainMenu);
        }
        catch (const std::exception& error)
        {
            setNotice(std::string("Could not create vault: ") + error.what());
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::openSafeList()
    {
        const std::string vaultName = fileNameText(m_currentFolder);
        try
        {
            m_safes = Safe::Safe::listSafeFiles(m_currentFolder);
        }
        catch (const std::exception& error)
        {
            setNotice(std::string("Could not list safes: ") + error.what());
            return;
        }

        if (m_safes.empty())
        {
            setNotice("No safes exist yet in vault [" + vaultName + "]. Create a new safe first.");
            return;
        }
        showScreen(Screen::SafeList);
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::createSafe()
    {
        const std::string vaultName = fileNameText(m_currentFolder);
        const std::string name = Core::trim(editText(ID_NAME_EDIT));

        try
        {
            if (!Safe::Safe::isValidVaultFileName(name))
            {
                setNotice("Invalid safe name [" + name + "]. Expected a plain file name ending in .vt.");
                return;
            }

            const std::filesystem::path safePath = m_currentFolder / name;
            std::error_code ec;
            if (std::filesystem::exists(safePath, ec) && !ec)
            {
                setNotice("A safe named [" + name + "] already exists in vault [" + vaultName + "]");
                return;
            }

            const std::string password = editText(ID_PASSWORD_EDIT);
            if (password.empty())
            {
                setNotice("Password cannot be empty.");
                return;
            }

            const std::string confirmation = editText(ID_CONFIRM_EDIT);
            if (password != confirmation)
            {
                if (promptPasswordRetry(m_hwnd))
                {
                    setEditText(ID_PASSWORD_EDIT, {});
                    setEditText(ID_CONFIRM_EDIT, {});
                    updateStrengthDisplay();
                    if (HWND passwordEdit = GetDlgItem(m_hwnd, ID_PASSWORD_EDIT))
                    {
                        SetFocus(passwordEdit);
                    }
                    return;
                }

                m_notice = "Passwords do not match. Safe [" + name + "] was not created.";
                showScreen(Screen::OpenedFolder);
                return;
            }

            startWorker(WorkerResult::Kind::CreateSafe, "Encrypting safe",
                [appDir = m_appDir, vaultName, name, password](WorkerResult& result,
                    const Safe::ProgressCallback& progress)
                {
                    result.vaultName = vaultName;
                    result.safeName = name;
                    Safe::Safe safe(appDir, vaultName);
                    safe.createNewSafeFile(name, password, progress);
                });
        }
        catch (const std::exception& error)
        {
            setNotice(std::string("Could not create safe: ") + error.what());
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::openSafe()
    {
        const std::string safeName = fileNameText(m_selectedSafePath);
        const std::string password = editText(ID_PASSWORD_EDIT);

        try
        {
            startWorker(WorkerResult::Kind::OpenSafe, "Decrypting safe",
                [safePath = m_selectedSafePath, safeName, password](WorkerResult& result,
                    const Safe::ProgressCallback& progress)
                {
                    result.safePath = safePath;
                    result.safeName = safeName;
                    result.safePassword = password;
                    result.contents = Safe::SafeFile::load(safePath, password, progress);
                });
        }
        catch (const std::exception& error)
        {
            m_notice = "Could not open safe [" + safeName + "]: " + error.what();
            showScreen(Screen::SafeList);
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::openAppList()
    {
        const std::string safeName = fileNameText(m_currentSafePath);
        if (m_contents.apps.empty())
        {
            setNotice("Safe [" + safeName + "] has no apps yet.");
            return;
        }

        m_appNames = Safe::appNames(m_contents);
        showScreen(Screen::AppList);
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::addApp()
    {
        const std::string safeName = fileNameText(m_currentSafePath);
        const std::string appName = Core::trim(editText(ID_NAME_EDIT));
        if (appName.empty())
        {
            setNotice("App name cannot be empty.");
            return;
        }
        if (m_contents.apps.contains(appName))
        {
            setNotice("An app named [" + appName + "] already exists in safe [" + safeName + "]");
            return;
        }

        const std::string username = Core::trim(editText(ID_USERNAME_EDIT));
        if (username.empty())
        {
            setNotice("Username cannot be empty.");
            return;
        }

        const std::string password = editText(ID_PASSWORD_EDIT);
        if (password.empty())
        {
            setNotice("Password cannot be empty.");
            return;
        }

        const std::string confirmation = editText(ID_CONFIRM_EDIT);
        if (password != confirmation)
        {
            if (promptPasswordRetry(m_hwnd))
            {
                setEditText(ID_PASSWORD_EDIT, {});
                setEditText(ID_CONFIRM_EDIT, {});
                updateStrengthDisplay();
                if (HWND passwordEdit = GetDlgItem(m_hwnd, ID_PASSWORD_EDIT))
                {
                    SetFocus(passwordEdit);
                }
                return;
            }

            m_notice = "Passwords do not match. App [" + appName +
                "] was not added to safe [" + safeName + "].";
            showScreen(Screen::OpenedSafe);
            return;
        }

        const std::string additionalInformation = Core::trim(editText(ID_ADDITIONAL_INFO_EDIT));
        const Safe::AppEntry entry{username, password, additionalInformation};

        try
        {
            startWorker(WorkerResult::Kind::AddApp, "Encrypting safe",
                [safePath = m_currentSafePath, safeName, appName, entry,
                    contents = m_contents, safePassword = m_safePassword](
                    WorkerResult& result, const Safe::ProgressCallback& progress)
                {
                    result.safeName = safeName;
                    result.appName = appName;
                    result.contents = Safe::SafeFile::addApp(safePath, contents, appName, entry,
                        safePassword, progress);
                });
        }
        catch (const std::exception& error)
        {
            setNotice(std::string("Could not add app: ") + error.what());
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::openEditApp()
    {
        m_appFormMode = AppFormMode::Edit;
        clearAppDraft();
        m_notice.clear();
        showScreen(Screen::EditApp);
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::updateApp()
    {
        const std::string safeName = fileNameText(m_currentSafePath);
        const std::string appName = m_currentAppName;
        const auto iterator = m_contents.apps.find(appName);
        if (iterator == m_contents.apps.end())
        {
            setNotice("App [" + appName + "] does not exist in safe [" + safeName + "]");
            return;
        }

        const std::string username = Core::trim(editText(ID_USERNAME_EDIT));
        if (username.empty())
        {
            setNotice("Username cannot be empty.");
            return;
        }

        const std::string password = editText(ID_PASSWORD_EDIT);
        if (password.empty())
        {
            setNotice("Password cannot be empty.");
            return;
        }

        const std::string confirmation = editText(ID_CONFIRM_EDIT);
        if (password != confirmation)
        {
            if (promptPasswordRetry(m_hwnd))
            {
                setEditText(ID_PASSWORD_EDIT, {});
                setEditText(ID_CONFIRM_EDIT, {});
                updateStrengthDisplay();
                if (HWND passwordEdit = GetDlgItem(m_hwnd, ID_PASSWORD_EDIT))
                {
                    SetFocus(passwordEdit);
                }
                return;
            }

            m_notice = "Passwords do not match. App [" + appName +
                "] was not updated in safe [" + safeName + "].";
            showScreen(Screen::AppEntry);
            return;
        }

        const std::string additionalInformation = Core::trim(editText(ID_ADDITIONAL_INFO_EDIT));
        const Safe::AppEntry entry{username, password, additionalInformation};

        try
        {
            startWorker(WorkerResult::Kind::UpdateApp, "Encrypting safe",
                [safePath = m_currentSafePath, safeName, appName, entry,
                    contents = m_contents, safePassword = m_safePassword](
                    WorkerResult& result, const Safe::ProgressCallback& progress)
                {
                    result.safeName = safeName;
                    result.appName = appName;
                    result.contents = Safe::SafeFile::updateApp(safePath, contents, appName, entry,
                        safePassword, progress);
                });
        }
        catch (const std::exception& error)
        {
            setNotice(std::string("Could not update app: ") + error.what());
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::openPasswordGenerator()
    {
        m_appDraftName = editText(ID_NAME_EDIT);
        m_appDraftUsername = editText(ID_USERNAME_EDIT);
        m_appDraftPassword = editText(ID_PASSWORD_EDIT);
        m_appDraftConfirmation = editText(ID_CONFIRM_EDIT);
        m_appDraftAdditionalInformation = editText(ID_ADDITIONAL_INFO_EDIT);
        m_restoreAppDraft = false;
        m_generatorTab = GeneratorTab::Simple;
        m_generatorOptions = {};
        m_generatorLengthInput = std::to_string(Core::DEFAULT_GENERATED_PASSWORD_LENGTH);
        m_generatorPreview.clear();
        m_notice.clear();
        showScreen(Screen::GeneratePassword);
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::switchGeneratorTab(GeneratorTab tab)
    {
        if (m_generatorTab == tab || m_screen != Screen::GeneratePassword)
        {
            return;
        }

        m_generatorPreview = editText(ID_GENERATED_PASSWORD_EDIT);
        if (m_generatorTab == GeneratorTab::Complex)
        {
            m_generatorLengthInput = editText(ID_GENERATOR_LENGTH_EDIT);
        }
        m_generatorTab = tab;
        m_notice.clear();
        showScreen(Screen::GeneratePassword);
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::generateNewPassword(Core::StrengthLevel difficulty)
    {
        std::string generated;
        try
        {
            generated = Core::generatePassword(difficulty);
        }
        catch (const std::exception& error)
        {
            setNotice(std::string("Could not generate password: ") + error.what());
            return;
        }
        setNotice({});
        setEditText(ID_GENERATED_PASSWORD_EDIT, generated);
        if (HWND edit = GetDlgItem(m_hwnd, ID_GENERATED_PASSWORD_EDIT))
        {
            SendMessageW(edit, EM_SETSEL, static_cast<WPARAM>(generated.size()),
                static_cast<LPARAM>(generated.size()));
            SetFocus(edit);
        }
        updateGeneratedPasswordDisplay();
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::generateComplexPassword()
    {
        const std::string lengthText = Core::trim(editText(ID_GENERATOR_LENGTH_EDIT));
        const char* begin = lengthText.data();
        const char* end = lengthText.data() + lengthText.size();
        int parsedLength = 0;
        const auto [pointer, errorCode] = std::from_chars(begin, end, parsedLength);
        if (lengthText.empty() || errorCode != std::errc{} || pointer != end ||
            parsedLength < static_cast<int>(Core::MIN_GENERATED_PASSWORD_LENGTH) ||
            parsedLength > static_cast<int>(Core::MAX_GENERATED_PASSWORD_LENGTH))
        {
            setNotice("Enter a password length between " +
                std::to_string(Core::MIN_GENERATED_PASSWORD_LENGTH) + " and " +
                std::to_string(Core::MAX_GENERATED_PASSWORD_LENGTH) + ".");
            return;
        }

        Core::PasswordGenerationOptions options = m_generatorOptions;
        options.length = static_cast<std::size_t>(parsedLength);
        std::string generated;
        try
        {
            generated = Core::generatePassword(options);
        }
        catch (const std::exception& error)
        {
            setNotice(std::string("Could not generate password: ") + error.what());
            return;
        }
        m_generatorOptions = options;
        setNotice({});
        setEditText(ID_GENERATED_PASSWORD_EDIT, generated);
        if (HWND edit = GetDlgItem(m_hwnd, ID_GENERATED_PASSWORD_EDIT))
        {
            SendMessageW(edit, EM_SETSEL, static_cast<WPARAM>(generated.size()),
                static_cast<LPARAM>(generated.size()));
            SetFocus(edit);
        }
        updateGeneratedPasswordDisplay();
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::acceptGeneratedPassword()
    {
        const std::string password = editText(ID_GENERATED_PASSWORD_EDIT);
        if (password.empty())
        {
            return;
        }
        m_appDraftPassword = password;
        m_appDraftConfirmation = password;
        m_restoreAppDraft = true;
        m_notice.clear();
        showScreen(m_appFormMode == AppFormMode::Edit ? Screen::EditApp : Screen::AddApp);
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::copyAppField(bool password)
    {
        const auto iterator = m_contents.apps.find(m_currentAppName);
        if (iterator == m_contents.apps.end())
        {
            return;
        }

        const std::string& value = password ? iterator->second.password : iterator->second.username;
        const char* fieldName = password ? "password" : "username";
        if (value.empty())
        {
            setNotice(std::string("The ") + fieldName + " is empty.");
            return;
        }

        if (!copyTextToClipboard(m_hwnd, value))
        {
            setNotice(std::string("Could not copy the ") + fieldName + " to the clipboard.");
            return;
        }

        setNotice(std::string("Copied the ") + fieldName + " to the clipboard.");
    }
}
