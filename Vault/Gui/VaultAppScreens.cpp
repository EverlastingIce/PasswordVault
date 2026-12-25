#include "VaultApp.h"

#include "GuiText.h"
#include "PasswordGenerator.h"
#include "StringUtils.h"
#include "VaultAppConstants.h"

namespace Gui
{
    ////////////////////////////////////////////////////////////////////////////////
    static int centeredX(int width)
    {
        return (CLIENT_WIDTH - width) / 2;
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::buildMainMenu()
    {
        addTitle("Password Vault");
        addNavigation();
        addNoticeLabel();

        const int buttonX = centeredX(380);
        m_initialFocus = addButton("Start a new vault", ID_NEW_VAULT, buttonX, CONTENT_TOP + 28,
            380, BUTTON_HEIGHT, true);
        addButton("Open a folder", ID_OPEN_FOLDER, buttonX, CONTENT_TOP + 28 + BUTTON_SPACING,
            380, BUTTON_HEIGHT);
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::buildNewVault()
    {
        addTitle("Start a new vault");
        addNavigation();
        addNoticeLabel();

        addLabel("Enter a name for the new vault (leave empty for the default \"Vault\"):",
            MARGIN, CONTENT_TOP, CLIENT_WIDTH - 2 * MARGIN, 22);
        m_initialFocus = addEdit(ID_NAME_EDIT, MARGIN, CONTENT_TOP + 26, 420, FIELD_HEIGHT);
        addButton("Create vault", ID_CONFIRM, centeredX(150), CONTENT_TOP + 70, 150,
            BUTTON_HEIGHT, true);
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::buildFolderList()
    {
        addTitle("Open a folder");
        addNavigation();
        addNoticeLabel();

        addLabel("Existing folders:", MARGIN, CONTENT_TOP, CLIENT_WIDTH - 2 * MARGIN, 22);
        int y = CONTENT_TOP + 28;

        for (std::size_t index = 0; index < m_folders.size(); ++index)
        {
            const HWND button = addButton(fileNameText(m_folders[index]),
                ID_ITEM_BASE + static_cast<int>(index), centeredX(440), y, 440, ITEM_HEIGHT);
            if (m_initialFocus == nullptr)
            {
                m_initialFocus = button;
            }
            y += ITEM_SPACING;
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::buildOpenedFolder()
    {
        addTitle("Folder: " + fileNameText(m_currentFolder));
        addNavigation();
        addNoticeLabel();

        const int buttonX = centeredX(380);
        m_initialFocus = addButton("Create a new safe", ID_CREATE_SAFE, buttonX, CONTENT_TOP + 28,
            380, BUTTON_HEIGHT);
        addButton("Open a safe", ID_OPEN_SAFE, buttonX, CONTENT_TOP + 28 + BUTTON_SPACING,
            380, BUTTON_HEIGHT);
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::buildNewSafe()
    {
        addTitle("Folder: " + fileNameText(m_currentFolder) + " > Create a new safe");
        addNavigation();
        addNoticeLabel();

        int y = CONTENT_TOP;
        addLabel("Enter a name for the new safe (must end in .vt):", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 22);
        m_initialFocus = addEdit(ID_NAME_EDIT, MARGIN, y + 24, 420, FIELD_HEIGHT);
        y += 60;

        addLabel("Enter a password for the new safe:", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 22);
        addEdit(ID_PASSWORD_EDIT, MARGIN, y + 24, 420, FIELD_HEIGHT, true);
        y += 56;

        m_lengthStrengthCtrl = addLabel("", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 20);
        y += 20;
        m_contentStrengthCtrl = addLabel("", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 20);
        y += 30;

        addLabel("Confirm the password for the new safe:", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 22);
        addEdit(ID_CONFIRM_EDIT, MARGIN, y + 24, 420, FIELD_HEIGHT, true);
        y += 68;

        addButton("Create safe", ID_CONFIRM, centeredX(150), y, 150, BUTTON_HEIGHT, true);
        updateStrengthDisplay();
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::buildSafeList()
    {
        addTitle("Folder: " + fileNameText(m_currentFolder) + " > Open a safe");
        addNavigation();
        addNoticeLabel();

        addLabel("Existing safes:", MARGIN, CONTENT_TOP, CLIENT_WIDTH - 2 * MARGIN, 22);
        int y = CONTENT_TOP + 28;

        for (std::size_t index = 0; index < m_safes.size(); ++index)
        {
            const HWND button = addButton(fileNameText(m_safes[index]),
                ID_ITEM_BASE + static_cast<int>(index), centeredX(440), y, 440, ITEM_HEIGHT);
            if (m_initialFocus == nullptr)
            {
                m_initialFocus = button;
            }
            y += ITEM_SPACING;
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::buildOpenSafe()
    {
        const std::string safeName = fileNameText(m_selectedSafePath);
        addTitle("Folder: " + fileNameText(m_currentFolder) + " > Open a safe");
        addNavigation();
        addNoticeLabel();

        addLabel("Safe: " + safeName, MARGIN, CONTENT_TOP, CLIENT_WIDTH - 2 * MARGIN, 22);
        addLabel("Enter the password for safe [" + safeName + "]:", MARGIN, CONTENT_TOP + 36,
            CLIENT_WIDTH - 2 * MARGIN, 22);
        m_initialFocus = addEdit(ID_PASSWORD_EDIT, MARGIN, CONTENT_TOP + 60, 420, FIELD_HEIGHT, true);
        addButton("Open safe", ID_CONFIRM, centeredX(150), CONTENT_TOP + 104, 150,
            BUTTON_HEIGHT, true);
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::buildOpenedSafe()
    {
        addTitle("Folder: " + fileNameText(m_currentFolder) + " > Safe: " + fileNameText(m_currentSafePath));
        addNavigation();
        addNoticeLabel();

        const int buttonX = centeredX(420);
        m_initialFocus = addButton("Check the safe app list", ID_VIEW_APPS, buttonX, CONTENT_TOP + 28,
            420, BUTTON_HEIGHT);
        addButton("Add a new app", ID_ADD_APP, buttonX, CONTENT_TOP + 28 + BUTTON_SPACING, 420,
            BUTTON_HEIGHT);
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::buildAppList()
    {
        const std::string safeName = fileNameText(m_currentSafePath);
        addTitle("Folder: " + fileNameText(m_currentFolder) + " > Safe: " + safeName + " > App list");
        addNavigation();
        addNoticeLabel();

        addLabel("Apps in safe [" + safeName + "]:", MARGIN, CONTENT_TOP, CLIENT_WIDTH - 2 * MARGIN, 22);
        int y = CONTENT_TOP + 28;

        for (std::size_t index = 0; index < m_appNames.size(); ++index)
        {
            const HWND button = addButton(m_appNames[index], ID_ITEM_BASE + static_cast<int>(index),
                centeredX(440), y, 440, ITEM_HEIGHT);
            if (m_initialFocus == nullptr)
            {
                m_initialFocus = button;
            }
            y += ITEM_SPACING;
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::buildAppEntry()
    {
        const auto iterator = m_contents.apps.find(m_currentAppName);
        const Safe::AppEntry* entry = iterator == m_contents.apps.end() ? nullptr : &iterator->second;
        const std::string username = entry == nullptr ? std::string{} : entry->username;
        const std::string password = entry == nullptr ? std::string{} : entry->password;
        const std::string additionalInformation =
            entry == nullptr ? std::string{} : entry->additionalInformation;

        addTitle("Folder: " + fileNameText(m_currentFolder) + " > Safe: " +
            fileNameText(m_currentSafePath) + " > App: " + m_currentAppName);
        addNavigation();
        addNoticeLabel();

        constexpr int COPY_BUTTON_WIDTH{170};
        const int copyButtonX = CLIENT_WIDTH - MARGIN - COPY_BUTTON_WIDTH;
        const int labelWidth = copyButtonX - MARGIN - 12;

        addLabel("App: " + m_currentAppName, MARGIN, CONTENT_TOP, CLIENT_WIDTH - 2 * MARGIN, 22);
        addLabel("Username: " + username, MARGIN, CONTENT_TOP + 36, labelWidth, 22);
        addButton("Copy username", ID_COPY_USERNAME, copyButtonX, CONTENT_TOP + 28,
            COPY_BUTTON_WIDTH, BUTTON_HEIGHT);
        addLabel("Password: " + password, MARGIN, CONTENT_TOP + 84, labelWidth, 22);
        m_initialFocus = addButton("Copy password", ID_COPY_PASSWORD, copyButtonX,
            CONTENT_TOP + 76, COPY_BUTTON_WIDTH, BUTTON_HEIGHT);
        addLabel("Additional information:", MARGIN, CONTENT_TOP + 140,
            CLIENT_WIDTH - 2 * MARGIN, 22);
        addMultilineEdit(ID_ADDITIONAL_INFO_EDIT, MARGIN, CONTENT_TOP + 164,
            CLIENT_WIDTH - 2 * MARGIN, 150, true);
        setEditText(ID_ADDITIONAL_INFO_EDIT, additionalInformation);
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::buildAddApp()
    {
        addTitle("Folder: " + fileNameText(m_currentFolder) + " > Safe: " +
            fileNameText(m_currentSafePath) + " > Add a new app");
        addNavigation();
        addNoticeLabel();

        const bool restoreDraft = m_restoreAddAppDraft;
        m_restoreAddAppDraft = false;

        int y = CONTENT_TOP;
        addLabel("Enter a name for the new app:", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 20);
        m_initialFocus = addEdit(ID_NAME_EDIT, MARGIN, y + 20, 420, 24);
        y += 50;

        addLabel("Enter the username for the new app:", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 20);
        addEdit(ID_USERNAME_EDIT, MARGIN, y + 20, 420, 24);
        y += 50;

        addLabel("Enter a password for the new app:", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 20);
        addEdit(ID_PASSWORD_EDIT, MARGIN, y + 20, 420, 24, true);
        constexpr int GENERATE_BUTTON_WIDTH{200};
        addButton("Generate new password", ID_GENERATE_PASSWORD, MARGIN + 420 + 12, y + 16,
            GENERATE_BUTTON_WIDTH, BUTTON_HEIGHT);
        y += 50;

        m_lengthStrengthCtrl = addLabel("", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 16);
        y += 16;
        m_contentStrengthCtrl = addLabel("", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 16);
        y += 20;

        addLabel("Confirm the password for the new app:", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 20);
        addEdit(ID_CONFIRM_EDIT, MARGIN, y + 20, 420, 24, true);
        y += 50;

        addLabel("Additional information:", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 20);
        addMultilineEdit(ID_ADDITIONAL_INFO_EDIT, MARGIN, y + 20, CLIENT_WIDTH - 2 * MARGIN, 52);
        y += 74;

        const HWND confirmButton = addButton("Add app", ID_CONFIRM, centeredX(150), y, 150,
            BUTTON_HEIGHT, true);
        if (restoreDraft)
        {
            setEditText(ID_NAME_EDIT, m_addAppDraftName);
            setEditText(ID_USERNAME_EDIT, m_addAppDraftUsername);
            setEditText(ID_PASSWORD_EDIT, m_addAppDraftPassword);
            setEditText(ID_CONFIRM_EDIT, m_addAppDraftConfirmation);
            setEditText(ID_ADDITIONAL_INFO_EDIT, m_addAppDraftAdditionalInformation);
            if (confirmButton != nullptr)
            {
                m_initialFocus = confirmButton;
            }
        }
        updateStrengthDisplay();
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::buildGeneratePassword()
    {
        addTitle("Generate a new password");
        addNavigation();
        addNoticeLabel();

        int y = CONTENT_TOP;
        const std::string appName = Core::trim(m_addAppDraftName);
        const std::string instruction = appName.empty()
            ? "Choose a difficulty for the new app password:"
            : "Choose a difficulty for app [" + appName + "]:";
        addLabel(instruction, MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 22);
        y += 28;

        const int buttonX = centeredX(420);
        m_initialFocus = addButton(Core::passwordDifficultyLabel(Core::StrengthLevel::Weak),
            ID_DIFFICULTY_WEAK, buttonX, y, 420, BUTTON_HEIGHT);
        y += BUTTON_SPACING;
        addButton(Core::passwordDifficultyLabel(Core::StrengthLevel::Medium),
            ID_DIFFICULTY_MEDIUM, buttonX, y, 420, BUTTON_HEIGHT);
        y += BUTTON_SPACING;
        addButton(Core::passwordDifficultyLabel(Core::StrengthLevel::Strong),
            ID_DIFFICULTY_STRONG, buttonX, y, 420, BUTTON_HEIGHT);
        y += BUTTON_SPACING;

        addLabel("Generated password (you can edit it):", MARGIN, y,
            CLIENT_WIDTH - 2 * MARGIN, 22);
        y += 24;
        addEdit(ID_GENERATED_PASSWORD_EDIT, MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, FIELD_HEIGHT);
        y += 32;

        m_lengthStrengthCtrl = addLabel("", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 20);
        y += 20;
        m_contentStrengthCtrl = addLabel("", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 20);
        y += 30;

        const HWND acceptButton = addButton("Accept password", ID_ACCEPT_GENERATED,
            centeredX(220), y, 220, BUTTON_HEIGHT, true);
        if (acceptButton != nullptr)
        {
            EnableWindow(acceptButton, FALSE);
        }
        addLabel("Select a difficulty to generate; edit the password above if needed.",
            MARGIN, y + 44, CLIENT_WIDTH - 2 * MARGIN, 22);
        updateGeneratedPasswordDisplay();
    }
}
