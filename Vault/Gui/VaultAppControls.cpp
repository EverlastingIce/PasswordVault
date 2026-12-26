#include "VaultApp.h"

#include "GuiText.h"
#include "GuiTheme.h"
#include "PasswordPatternText.h"
#include "PasswordStrengthText.h"
#include "VaultAppConstants.h"

namespace Gui
{
    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::updateStrengthDisplay()
    {
        if (m_lengthStrengthCtrl == nullptr || m_contentStrengthCtrl == nullptr ||
            m_caseStrengthCtrl == nullptr || m_patternWarningCtrl == nullptr)
        {
            return;
        }

        const std::string password = m_screen == Screen::GeneratePassword
            ? editText(ID_GENERATED_PASSWORD_EDIT)
            : editText(ID_PASSWORD_EDIT);
        m_strength = Core::evaluatePasswordStrength(password);
        m_patterns = Core::checkPasswordPatterns(password);

        setControlText(m_lengthStrengthCtrl, Core::formatLengthStrength(m_strength));
        setControlText(m_contentStrengthCtrl, Core::formatContentStrength(m_strength));
        setControlText(m_caseStrengthCtrl, Core::formatCaseStrength(m_strength));
        setControlText(m_patternWarningCtrl, Core::formatPatternWarning(m_patterns));
        InvalidateRect(m_lengthStrengthCtrl, nullptr, TRUE);
        InvalidateRect(m_contentStrengthCtrl, nullptr, TRUE);
        InvalidateRect(m_caseStrengthCtrl, nullptr, TRUE);
        InvalidateRect(m_patternWarningCtrl, nullptr, TRUE);
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::updateGeneratedPasswordDisplay()
    {
        const bool hasPassword = !editText(ID_GENERATED_PASSWORD_EDIT).empty();
        if (HWND acceptButton = GetDlgItem(m_hwnd, ID_ACCEPT_GENERATED))
        {
            EnableWindow(acceptButton, hasPassword ? TRUE : FALSE);
        }
        updateStrengthDisplay();
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::clearAppDraft()
    {
        m_appDraftName.clear();
        m_appDraftUsername.clear();
        m_appDraftPassword.clear();
        m_appDraftConfirmation.clear();
        m_appDraftAdditionalInformation.clear();
        m_restoreAppDraft = false;
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::clearControls()
    {
        for (const HWND control : m_controls)
        {
            if (control != nullptr)
            {
                DestroyWindow(control);
            }
        }
        m_controls.clear();
        m_primaryButtons.clear();
        m_defaultButton = nullptr;
        m_noticeCtrl = nullptr;
        m_lengthStrengthCtrl = nullptr;
        m_contentStrengthCtrl = nullptr;
        m_caseStrengthCtrl = nullptr;
        m_patternWarningCtrl = nullptr;
        m_busyLabelCtrl = nullptr;
        m_busyProgressCtrl = nullptr;
        m_initialFocus = nullptr;
    }

    ////////////////////////////////////////////////////////////////////////////////
    bool VaultApp::hasBackNavigation() const
    {
        return m_screen != Screen::MainMenu;
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::addNavigation()
    {
        addButton("QUIT", ID_QUIT, MARGIN, QUIT_Y, NAV_BUTTON_WIDTH, NAV_BUTTON_HEIGHT);
        addButton(std::string(themeToggleLabel(m_darkMode)), ID_THEME,
            CLIENT_WIDTH - MARGIN - THEME_BUTTON_WIDTH, QUIT_Y, THEME_BUTTON_WIDTH,
            NAV_BUTTON_HEIGHT);
        if (hasBackNavigation())
        {
            addButton("Go back", ID_BACK, MARGIN, BACK_Y, NAV_BUTTON_WIDTH, NAV_BUTTON_HEIGHT);
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    HWND VaultApp::addControl(DWORD exStyle, LPCWSTR className, std::string_view text, DWORD style,
        int x, int y, int width, int height, int id)
    {
        const std::wstring wideText = widen(text);
        HWND control = CreateWindowExW(exStyle, className, wideText.c_str(), WS_CHILD | WS_VISIBLE | style,
            x, y, width, height, m_hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), m_instance, nullptr);
        if (control != nullptr)
        {
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
            m_controls.push_back(control);
        }
        return control;
    }

    ////////////////////////////////////////////////////////////////////////////////
    HWND VaultApp::addTitle(std::string_view text)
    {
        HWND title = addControl(0, L"STATIC", text,
            SS_CENTER | SS_CENTERIMAGE | SS_NOPREFIX | SS_ENDELLIPSIS,
            TITLE_X, TITLE_Y, TITLE_WIDTH, TITLE_HEIGHT);
        if (title != nullptr && m_titleFont != nullptr)
        {
            SendMessageW(title, WM_SETFONT, reinterpret_cast<WPARAM>(m_titleFont), TRUE);
        }
        return title;
    }

    ////////////////////////////////////////////////////////////////////////////////
    HWND VaultApp::addLabel(std::string_view text, int x, int y, int width, int height)
    {
        return addControl(0, L"STATIC", text, SS_LEFT | SS_NOPREFIX, x, y, width, height);
    }

    ////////////////////////////////////////////////////////////////////////////////
    HWND VaultApp::addContentStrengthLabel(int x, int y, int width, int height)
    {
        return addControl(0, L"STATIC", {}, SS_OWNERDRAW, x, y, width, height);
    }

    ////////////////////////////////////////////////////////////////////////////////
    HWND VaultApp::addButton(std::string_view text, int id, int x, int y, int width, int height,
        bool defaultButton)
    {
        const HWND button = addControl(0, L"BUTTON", text, BS_OWNERDRAW | WS_TABSTOP,
            x, y, width, height, id);
        if (button != nullptr && defaultButton)
        {
            m_primaryButtons.push_back(button);
            m_defaultButton = button;
        }
        return button;
    }

    ////////////////////////////////////////////////////////////////////////////////
    HWND VaultApp::addEdit(int id, int x, int y, int width, int height, bool password)
    {
        DWORD style = WS_BORDER | ES_LEFT | ES_AUTOHSCROLL | WS_TABSTOP;
        if (password)
        {
            style |= ES_PASSWORD;
        }
        return addControl(0, L"EDIT", {}, style, x, y, width, height, id);
    }

    ////////////////////////////////////////////////////////////////////////////////
    HWND VaultApp::addMultilineEdit(int id, int x, int y, int width, int height, bool readOnly)
    {
        DWORD style = WS_BORDER | ES_LEFT | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL | WS_TABSTOP;
        style |= readOnly ? ES_READONLY : ES_WANTRETURN;
        return addControl(0, L"EDIT", {}, style, x, y, width, height, id);
    }

    ////////////////////////////////////////////////////////////////////////////////
    HWND VaultApp::addNoticeLabel()
    {
        const std::string notice = m_notice;
        m_notice.clear();
        m_noticeCtrl = addLabel(notice, MARGIN, NOTICE_Y, CLIENT_WIDTH - 2 * MARGIN,
            NOTICE_HEIGHT);
        return m_noticeCtrl;
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::string VaultApp::editText(int id) const
    {
        const HWND control = GetDlgItem(m_hwnd, id);
        if (control == nullptr)
        {
            return {};
        }
        return normalizeLineEndings(narrow(controlText(control)));
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::setNotice(std::string_view text)
    {
        if (m_noticeCtrl == nullptr)
        {
            m_notice = std::string(text);
            return;
        }
        setControlText(m_noticeCtrl, text);
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::setEditText(int id, std::string_view text)
    {
        const HWND control = GetDlgItem(m_hwnd, id);
        if (control == nullptr)
        {
            return;
        }
        setControlText(control, toControlLineEndings(text));
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::showScreen(Screen screen)
    {
        m_screen = screen;
        m_keyboardNavigation = false;
        clearControls();
        switch (m_screen)
        {
        case Screen::MainMenu:
            buildMainMenu();
            break;
        case Screen::NewVault:
            buildNewVault();
            break;
        case Screen::FolderList:
            buildFolderList();
            break;
        case Screen::OpenedFolder:
            buildOpenedFolder();
            break;
        case Screen::NewSafe:
            buildNewSafe();
            break;
        case Screen::SafeList:
            buildSafeList();
            break;
        case Screen::OpenSafe:
            buildOpenSafe();
            break;
        case Screen::OpenedSafe:
            buildOpenedSafe();
            break;
        case Screen::AppList:
            buildAppList();
            break;
        case Screen::AppEntry:
            buildAppEntry();
            break;
        case Screen::AddApp:
            buildAddApp();
            break;
        case Screen::EditApp:
            buildEditApp();
            break;
        case Screen::GeneratePassword:
            buildGeneratePassword();
            break;
        }

        if (m_initialFocus != nullptr)
        {
            SetFocus(m_initialFocus);
        }
    }
}
