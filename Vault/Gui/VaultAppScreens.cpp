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
        m_contentStrengthCtrl = addContentStrengthLabel(MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 20);
        y += 20;
        m_caseStrengthCtrl = addLabel("", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 20);
        y += 20;
        m_patternWarningCtrl = addLabel("", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 20);
        y += 28;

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
            CLIENT_WIDTH - 2 * MARGIN, 130, true);
        setEditText(ID_ADDITIONAL_INFO_EDIT, additionalInformation);
        addButton("Edit app", ID_EDIT_APP, centeredX(150), CONTENT_TOP + 304, 150,
            BUTTON_HEIGHT);
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::buildAddApp()
    {
        buildAppForm(false);
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::buildEditApp()
    {
        buildAppForm(true);
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::buildAppForm(bool editing)
    {
        const std::string formTitle = editing ? " > Edit app: " + m_currentAppName : " > Add a new app";
        addTitle("Folder: " + fileNameText(m_currentFolder) + " > Safe: " +
            fileNameText(m_currentSafePath) + formTitle);
        addNavigation();
        addNoticeLabel();

        const bool restoreDraft = m_restoreAppDraft;
        m_restoreAppDraft = false;

        const Safe::AppEntry* currentEntry = nullptr;
        if (editing)
        {
            const auto iterator = m_contents.apps.find(m_currentAppName);
            if (iterator != m_contents.apps.end())
            {
                currentEntry = &iterator->second;
            }
        }
        const std::string currentUsername = currentEntry == nullptr ? std::string{} : currentEntry->username;
        const std::string currentPassword = currentEntry == nullptr ? std::string{} : currentEntry->password;
        const std::string currentAdditionalInformation =
            currentEntry == nullptr ? std::string{} : currentEntry->additionalInformation;

        int y = CONTENT_TOP;
        if (editing)
        {
            addLabel("App name (cannot be changed):", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 20);
            const HWND nameEdit = addEdit(ID_NAME_EDIT, MARGIN, y + 20, 420, 24);
            if (nameEdit != nullptr)
            {
                SendMessageW(nameEdit, EM_SETREADONLY, TRUE, 0);
            }
            setEditText(ID_NAME_EDIT, m_currentAppName);
            y += 46;
        }
        else
        {
            addLabel("Enter a name for the new app:", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 20);
            m_initialFocus = addEdit(ID_NAME_EDIT, MARGIN, y + 20, 420, 24);
            y += 46;
        }

        const std::string appDescription = editing
            ? "app [" + m_currentAppName + "]"
            : "the new app";
        addLabel("Enter the username for " + appDescription + ":", MARGIN, y,
            CLIENT_WIDTH - 2 * MARGIN, 20);
        const HWND usernameEdit = addEdit(ID_USERNAME_EDIT, MARGIN, y + 20, 420, 24);
        if (editing)
        {
            m_initialFocus = usernameEdit;
        }
        y += 46;

        addLabel("Enter a password for " + appDescription + ":", MARGIN, y,
            CLIENT_WIDTH - 2 * MARGIN, 20);
        addEdit(ID_PASSWORD_EDIT, MARGIN, y + 20, 420, 24, true);
        constexpr int GENERATE_BUTTON_WIDTH{200};
        addButton("Generate new password", ID_GENERATE_PASSWORD, MARGIN + 420 + 12, y + 16,
            GENERATE_BUTTON_WIDTH, BUTTON_HEIGHT);
        y += 48;

        m_lengthStrengthCtrl = addLabel("", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 16);
        y += 16;
        m_contentStrengthCtrl = addContentStrengthLabel(MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 16);
        y += 16;
        m_caseStrengthCtrl = addLabel("", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 16);
        y += 16;
        m_patternWarningCtrl = addLabel("", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 16);
        y += 16;

        addLabel("Confirm the password for " + appDescription + ":", MARGIN, y,
            CLIENT_WIDTH - 2 * MARGIN, 20);
        addEdit(ID_CONFIRM_EDIT, MARGIN, y + 20, 420, 24, true);
        y += 46;

        addLabel("Additional information:", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 20);
        addMultilineEdit(ID_ADDITIONAL_INFO_EDIT, MARGIN, y + 20, CLIENT_WIDTH - 2 * MARGIN, 36);
        y += 58;

        const HWND confirmButton = addButton(editing ? "Save changes" : "Add app", ID_CONFIRM,
            centeredX(150), y, 150, BUTTON_HEIGHT, true);
        if (restoreDraft)
        {
            if (!editing)
            {
                setEditText(ID_NAME_EDIT, m_appDraftName);
            }
            setEditText(ID_USERNAME_EDIT, m_appDraftUsername);
            setEditText(ID_PASSWORD_EDIT, m_appDraftPassword);
            setEditText(ID_CONFIRM_EDIT, m_appDraftConfirmation);
            setEditText(ID_ADDITIONAL_INFO_EDIT, m_appDraftAdditionalInformation);
            if (confirmButton != nullptr)
            {
                m_initialFocus = confirmButton;
            }
        }
        else if (editing)
        {
            setEditText(ID_USERNAME_EDIT, currentUsername);
            setEditText(ID_PASSWORD_EDIT, currentPassword);
            setEditText(ID_CONFIRM_EDIT, currentPassword);
            setEditText(ID_ADDITIONAL_INFO_EDIT, currentAdditionalInformation);
        }
        updateStrengthDisplay();
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::buildGeneratePassword()
    {
        addTitle("Generate a new password");
        addNavigation();
        addNoticeLabel();

        constexpr int TAB_WIDTH{180};
        constexpr int TAB_GAP{8};
        constexpr int TAB_HEIGHT{32};
        const int tabsX = centeredX(TAB_WIDTH * 2 + TAB_GAP);
        addButton("Simple", ID_GENERATOR_TAB_SIMPLE, tabsX, CONTENT_TOP, TAB_WIDTH, TAB_HEIGHT);
        addButton("Complex", ID_GENERATOR_TAB_COMPLEX, tabsX + TAB_WIDTH + TAB_GAP,
            CONTENT_TOP, TAB_WIDTH, TAB_HEIGHT);

        int y = CONTENT_TOP + 36;
        const std::string appName = Core::trim(m_appDraftName);
        if (m_generatorTab == GeneratorTab::Simple)
        {
            const std::string instruction = appName.empty()
                ? "Choose a difficulty for the new app password:"
                : "Choose a difficulty for app [" + appName + "]:";
            addLabel(instruction, MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 20);
            y += 24;

            const int buttonX = centeredX(420);
            m_initialFocus = addButton(Core::passwordDifficultyLabel(Core::StrengthLevel::Weak),
                ID_DIFFICULTY_WEAK, buttonX, y, 420, BUTTON_HEIGHT);
            y += 36;
            addButton(Core::passwordDifficultyLabel(Core::StrengthLevel::Medium),
                ID_DIFFICULTY_MEDIUM, buttonX, y, 420, BUTTON_HEIGHT);
            y += 36;
            addButton(Core::passwordDifficultyLabel(Core::StrengthLevel::Strong),
                ID_DIFFICULTY_STRONG, buttonX, y, 420, BUTTON_HEIGHT);
        }
        else
        {
            addLabel("Password length (1-128):", MARGIN, y + 2, 180, 22);
            m_initialFocus = addEdit(ID_GENERATOR_LENGTH_EDIT, MARGIN + 180, y, 80,
                FIELD_HEIGHT);
            if (HWND lengthEdit = GetDlgItem(m_hwnd, ID_GENERATOR_LENGTH_EDIT))
            {
                SendMessageW(lengthEdit, EM_SETLIMITTEXT, 4, 0);
            }
            setEditText(ID_GENERATOR_LENGTH_EDIT, m_generatorLengthInput);
            addLabel("At least one per selected type.", MARGIN + 272, y + 2,
                CLIENT_WIDTH - MARGIN - (MARGIN + 272), 22);
            y += 34;

            addLabel("Characters to include:", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 20);
            y += 24;

            constexpr int CHECKBOX_WIDTH{152};
            constexpr int CHECKBOX_GAP{8};
            constexpr int CHECKBOX_HEIGHT{28};
            addButton("Lowercase letters", ID_GENERATOR_LOWERCASE,
                MARGIN, y, CHECKBOX_WIDTH, CHECKBOX_HEIGHT);
            addButton("Uppercase letters", ID_GENERATOR_UPPERCASE,
                MARGIN + (CHECKBOX_WIDTH + CHECKBOX_GAP), y, CHECKBOX_WIDTH, CHECKBOX_HEIGHT);
            addButton("Numbers", ID_GENERATOR_NUMBERS,
                MARGIN + 2 * (CHECKBOX_WIDTH + CHECKBOX_GAP), y, CHECKBOX_WIDTH, CHECKBOX_HEIGHT);
            addButton("Symbols", ID_GENERATOR_SYMBOLS,
                MARGIN + 3 * (CHECKBOX_WIDTH + CHECKBOX_GAP), y, CHECKBOX_WIDTH, CHECKBOX_HEIGHT);
            y += 40;

            addButton("Generate password", ID_GENERATOR_GENERATE, centeredX(220), y, 220,
                BUTTON_HEIGHT);
        }

        y = CONTENT_TOP + 170;
        addLabel("Generated password (you can edit it):", MARGIN, y,
            CLIENT_WIDTH - 2 * MARGIN, 20);
        y += 20;
        addEdit(ID_GENERATED_PASSWORD_EDIT, MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, FIELD_HEIGHT);
        y += 28;

        m_lengthStrengthCtrl = addLabel("", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 18);
        y += 18;
        m_contentStrengthCtrl = addContentStrengthLabel(MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 18);
        y += 18;
        m_caseStrengthCtrl = addLabel("", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 18);
        y += 18;
        m_patternWarningCtrl = addLabel("", MARGIN, y, CLIENT_WIDTH - 2 * MARGIN, 18);
        y += 20;

        const HWND acceptButton = addButton("Accept password", ID_ACCEPT_GENERATED,
            centeredX(220), y, 220, BUTTON_HEIGHT, true);
        if (acceptButton != nullptr)
        {
            EnableWindow(acceptButton, FALSE);
        }
        const std::string hint = m_generatorTab == GeneratorTab::Simple
            ? "Select a difficulty to generate; edit the password above if needed."
            : "Choose character types and length, then generate; edit the password above if needed.";
        addLabel(hint, MARGIN, y + 36, CLIENT_WIDTH - 2 * MARGIN, 20);
        if (!m_generatorPreview.empty())
        {
            setEditText(ID_GENERATED_PASSWORD_EDIT, m_generatorPreview);
        }
        updateGeneratedPasswordDisplay();
    }
}
