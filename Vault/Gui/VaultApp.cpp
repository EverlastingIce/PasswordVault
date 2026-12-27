#include "VaultApp.h"

#include <algorithm>
#include <commctrl.h>
#include <utility>

#include "GuiPainting.h"
#include "GuiText.h"
#include "GuiTheme.h"
#include "VaultAppConstants.h"

namespace Gui
{
    ////////////////////////////////////////////////////////////////////////////////
    VaultApp::VaultApp(HINSTANCE instance, std::filesystem::path appDir)
        : m_instance(instance), m_appDir(std::move(appDir))
    {
        m_titleFont = CreateFontW(-22, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
            L"Segoe UI");
        updateThemeBrushes();
    }

    ////////////////////////////////////////////////////////////////////////////////
    VaultApp::~VaultApp()
    {
        if (m_worker.joinable())
        {
            m_worker.join();
        }
        if (m_titleFont != nullptr)
        {
            DeleteObject(m_titleFont);
        }
        if (m_windowBrush != nullptr)
        {
            DeleteObject(m_windowBrush);
        }
        if (m_editBrush != nullptr)
        {
            DeleteObject(m_editBrush);
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    bool VaultApp::create(int showCommand)
    {
        INITCOMMONCONTROLSEX commonControls{};
        commonControls.dwSize = sizeof(commonControls);
        commonControls.dwICC = ICC_PROGRESS_CLASS;
        InitCommonControlsEx(&commonControls);

        WNDCLASSEXW windowClass{};
        windowClass.cbSize = sizeof(windowClass);
        windowClass.lpfnWndProc = windowProc;
        windowClass.hInstance = m_instance;
        windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        windowClass.hbrBackground = nullptr;
        windowClass.lpszClassName = WINDOW_CLASS_NAME;

        if (RegisterClassExW(&windowClass) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        {
            return false;
        }

        RECT windowRect{0, 0, CLIENT_WIDTH, CLIENT_HEIGHT};
        const DWORD style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
        AdjustWindowRectEx(&windowRect, style, FALSE, 0);

        m_hwnd = CreateWindowExW(WS_EX_CONTROLPARENT, WINDOW_CLASS_NAME, L"Password Vault", style,
            CW_USEDEFAULT, CW_USEDEFAULT, windowRect.right - windowRect.left,
            windowRect.bottom - windowRect.top, nullptr, nullptr, m_instance, this);
        if (m_hwnd == nullptr)
        {
            return false;
        }

        applyTitleBarTheme(m_hwnd, m_darkMode);
        ShowWindow(m_hwnd, showCommand);
        showScreen(Screen::MainMenu);
        UpdateWindow(m_hwnd);
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////
    int VaultApp::run()
    {
        MSG message{};
        while (GetMessageW(&message, nullptr, 0, 0) > 0)
        {
            const bool keyboardTab = message.message == WM_KEYDOWN && message.wParam == VK_TAB;
            const HWND previousFocus = keyboardTab ? GetFocus() : nullptr;
            if (keyboardTab)
            {
                m_keyboardNavigation = true;
            }

            // Owner-drawn buttons cannot use BS_DEFPUSHBUTTON, so Enter is routed
            // to the screen's default action unless a multiline editor needs the key.
            if (message.message == WM_KEYDOWN && message.wParam == VK_RETURN &&
                m_defaultButton != nullptr && IsWindowEnabled(m_defaultButton) != FALSE)
            {
                const HWND focused = GetFocus();
                const LONG_PTR focusedStyle = focused == nullptr
                    ? 0
                    : GetWindowLongPtrW(focused, GWL_STYLE);
                if ((focusedStyle & ES_MULTILINE) == 0)
                {
                    SendMessageW(m_defaultButton, BM_CLICK, 0, 0);
                    continue;
                }
            }
            if (IsDialogMessageW(m_hwnd, &message) == 0)
            {
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }

            if (keyboardTab)
            {
                if (previousFocus != nullptr && IsWindow(previousFocus) != FALSE)
                {
                    InvalidateRect(previousFocus, nullptr, TRUE);
                }
                if (HWND focused = GetFocus())
                {
                    InvalidateRect(focused, nullptr, TRUE);
                }
            }
        }
        return static_cast<int>(message.wParam);
    }

    ////////////////////////////////////////////////////////////////////////////////
    LRESULT CALLBACK VaultApp::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
    {
        if (message == WM_NCCREATE)
        {
            const auto* createStruct = reinterpret_cast<const CREATESTRUCTW*>(lParam);
            auto* app = static_cast<VaultApp*>(createStruct->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
            app->m_hwnd = hwnd;
        }

        auto* app = reinterpret_cast<VaultApp*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (app != nullptr)
        {
            return app->handleMessage(message, wParam, lParam);
        }
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }

    ////////////////////////////////////////////////////////////////////////////////
    LRESULT VaultApp::handleMessage(UINT message, WPARAM wParam, LPARAM lParam)
    {
        switch (message)
        {
        case WM_COMMAND:
        {
            const int commandId = LOWORD(wParam);
            const int notificationCode = HIWORD(wParam);
            if (notificationCode == EN_CHANGE && commandId == ID_PASSWORD_EDIT)
            {
                updateStrengthDisplay();
                return 0;
            }
            if (notificationCode == EN_CHANGE && commandId == ID_GENERATED_PASSWORD_EDIT)
            {
                updateGeneratedPasswordDisplay();
                return 0;
            }
            if (notificationCode == BN_CLICKED)
            {
                handleCommand(commandId);
                return 0;
            }
            return 0;
        }
        case WM_APP_WORK_PROGRESS:
            handleWorkerProgress(static_cast<int>(wParam));
            return 0;
        case WM_APP_WORK_DONE:
            handleWorkerDone();
            return 0;
        case WM_ERASEBKGND:
        {
            if (m_windowBrush == nullptr)
            {
                return 0;
            }
            HDC deviceContext = reinterpret_cast<HDC>(wParam);
            RECT clientRect{};
            GetClientRect(m_hwnd, &clientRect);
            FillRect(deviceContext, &clientRect, m_windowBrush);
            return 1;
        }
        case WM_CTLCOLORSTATIC:
            return handleStaticColor(reinterpret_cast<HDC>(wParam), reinterpret_cast<HWND>(lParam));
        case WM_CTLCOLOREDIT:
        {
            const ThemeColors& colors = themeColors(m_darkMode);
            HDC deviceContext = reinterpret_cast<HDC>(wParam);
            SetTextColor(deviceContext, colors.text);
            SetBkColor(deviceContext, colors.editBackground);
            return reinterpret_cast<LRESULT>(m_editBrush);
        }
        case WM_DRAWITEM:
            return handleDrawItem(*reinterpret_cast<const DRAWITEMSTRUCT*>(lParam));
        case WM_PARENTNOTIFY:
            if (LOWORD(wParam) == WM_LBUTTONDOWN || LOWORD(wParam) == WM_RBUTTONDOWN)
            {
                m_keyboardNavigation = false;
                if (HWND focused = GetFocus())
                {
                    InvalidateRect(focused, nullptr, TRUE);
                }
            }
            return DefWindowProcW(m_hwnd, message, wParam, lParam);
        case WM_CLOSE:
            if (m_busy)
            {
                requestQuit();
                return 0;
            }
            DestroyWindow(m_hwnd);
            return 0;
        case WM_DESTROY:
            if (m_worker.joinable())
            {
                m_worker.join();
            }
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(m_hwnd, message, wParam, lParam);
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    LRESULT VaultApp::handleStaticColor(HDC deviceContext, HWND control) const
    {
        const StaticControlPaintState state{
            .darkMode = m_darkMode,
            .windowBrush = m_windowBrush,
            .editBrush = m_editBrush,
            .lengthStrengthCtrl = m_lengthStrengthCtrl,
            .lengthLevel = m_strength.lengthLevel,
            .contentStrengthCtrl = m_contentStrengthCtrl,
            .contentLevel = m_strength.contentLevel,
            .caseStrengthCtrl = m_caseStrengthCtrl,
            .caseLevel = m_strength.caseLevel,
            .patternWarningCtrl = m_patternWarningCtrl,
            .hasPatternWarning = m_patterns.hasWarnings()
        };
        return colorStaticControl(deviceContext, control, state);
    }

    ////////////////////////////////////////////////////////////////////////////////
    LRESULT VaultApp::handleDrawItem(const DRAWITEMSTRUCT& item) const
    {
        if (item.CtlType == ODT_STATIC && item.hwndItem == m_contentStrengthCtrl)
        {
            return drawContentStrength(item, m_strength, m_darkMode, m_windowBrush);
        }
        if (item.CtlType == ODT_BUTTON && item.hwndItem != nullptr)
        {
            const int commandId = GetDlgCtrlID(item.hwndItem);
            if (commandId == ID_GENERATOR_TAB_SIMPLE || commandId == ID_GENERATOR_TAB_COMPLEX)
            {
                const bool selected = (commandId == ID_GENERATOR_TAB_SIMPLE) ==
                    (m_generatorTab == GeneratorTab::Simple);
                return drawOwnerDrawnButton(item, m_darkMode, m_keyboardNavigation, false,
                    m_windowBrush, selected);
            }
            if (commandId == ID_GENERATOR_LOWERCASE || commandId == ID_GENERATOR_UPPERCASE ||
                commandId == ID_GENERATOR_NUMBERS || commandId == ID_GENERATOR_SYMBOLS)
            {
                return drawCheckboxButton(item, isGeneratorOptionSelected(commandId),
                    m_darkMode, m_keyboardNavigation, m_windowBrush);
            }
        }
        const bool primary = std::find(m_primaryButtons.begin(), m_primaryButtons.end(),
            item.hwndItem) != m_primaryButtons.end();
        return drawOwnerDrawnButton(item, m_darkMode, m_keyboardNavigation, primary,
            m_windowBrush);
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::handleCommand(int commandId)
    {
        if (commandId == ID_QUIT)
        {
            requestQuit();
            return;
        }
        if (m_busy)
        {
            return;
        }
        if (commandId == ID_THEME)
        {
            toggleTheme();
            return;
        }
        if (commandId >= ID_ITEM_BASE)
        {
            handleItem(static_cast<std::size_t>(commandId - ID_ITEM_BASE));
            return;
        }
        if (commandId == ID_BACK)
        {
            handleBack();
            return;
        }

        switch (m_screen)
        {
        case Screen::MainMenu:
            if (commandId == ID_NEW_VAULT)
            {
                m_notice.clear();
                showScreen(Screen::NewVault);
            }
            else if (commandId == ID_OPEN_FOLDER)
            {
                openFolderList();
            }
            break;
        case Screen::NewVault:
            if (commandId == ID_CONFIRM)
            {
                createVault();
            }
            break;
        case Screen::OpenedFolder:
            if (commandId == ID_CREATE_SAFE)
            {
                m_notice.clear();
                showScreen(Screen::NewSafe);
            }
            else if (commandId == ID_OPEN_SAFE)
            {
                openSafeList();
            }
            break;
        case Screen::NewSafe:
            if (commandId == ID_CONFIRM)
            {
                createSafe();
            }
            break;
        case Screen::OpenSafe:
            if (commandId == ID_CONFIRM)
            {
                openSafe();
            }
            break;
        case Screen::OpenedSafe:
            if (commandId == ID_VIEW_APPS)
            {
                openAppList();
            }
            else if (commandId == ID_ADD_APP)
            {
                m_appFormMode = AppFormMode::Add;
                clearAppDraft();
                m_notice.clear();
                showScreen(Screen::AddApp);
            }
            break;
        case Screen::AddApp:
            if (commandId == ID_CONFIRM)
            {
                addApp();
            }
            else if (commandId == ID_GENERATE_PASSWORD)
            {
                openPasswordGenerator();
            }
            break;
        case Screen::EditApp:
            if (commandId == ID_CONFIRM)
            {
                updateApp();
            }
            else if (commandId == ID_GENERATE_PASSWORD)
            {
                openPasswordGenerator();
            }
            break;
        case Screen::GeneratePassword:
            handleGeneratorCommand(commandId);
            break;
        case Screen::AppEntry:
            if (commandId == ID_COPY_USERNAME)
            {
                copyAppField(false);
            }
            else if (commandId == ID_COPY_PASSWORD)
            {
                copyAppField(true);
            }
            else if (commandId == ID_EDIT_APP)
            {
                openEditApp();
            }
            break;
        default:
            break;
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::handleGeneratorCommand(int commandId)
    {
        switch (commandId)
        {
        case ID_GENERATOR_TAB_SIMPLE:
            switchGeneratorTab(GeneratorTab::Simple);
            break;
        case ID_GENERATOR_TAB_COMPLEX:
            switchGeneratorTab(GeneratorTab::Complex);
            break;
        case ID_GENERATOR_LOWERCASE:
        case ID_GENERATOR_UPPERCASE:
        case ID_GENERATOR_NUMBERS:
        case ID_GENERATOR_SYMBOLS:
            toggleGeneratorOption(commandId);
            break;
        case ID_GENERATOR_GENERATE:
            generateComplexPassword();
            break;
        case ID_DIFFICULTY_WEAK:
            generateNewPassword(Core::StrengthLevel::Weak);
            break;
        case ID_DIFFICULTY_MEDIUM:
            generateNewPassword(Core::StrengthLevel::Medium);
            break;
        case ID_DIFFICULTY_STRONG:
            generateNewPassword(Core::StrengthLevel::Strong);
            break;
        case ID_ACCEPT_GENERATED:
            acceptGeneratedPassword();
            break;
        default:
            break;
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::toggleGeneratorOption(int commandId)
    {
        switch (commandId)
        {
        case ID_GENERATOR_LOWERCASE:
            m_generatorOptions.includeLowercase = !m_generatorOptions.includeLowercase;
            break;
        case ID_GENERATOR_UPPERCASE:
            m_generatorOptions.includeUppercase = !m_generatorOptions.includeUppercase;
            break;
        case ID_GENERATOR_NUMBERS:
            m_generatorOptions.includeNumbers = !m_generatorOptions.includeNumbers;
            break;
        case ID_GENERATOR_SYMBOLS:
            m_generatorOptions.includeSymbols = !m_generatorOptions.includeSymbols;
            break;
        default:
            return;
        }
        if (HWND checkbox = GetDlgItem(m_hwnd, commandId))
        {
            InvalidateRect(checkbox, nullptr, TRUE);
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    bool VaultApp::isGeneratorOptionSelected(int commandId) const
    {
        switch (commandId)
        {
        case ID_GENERATOR_LOWERCASE:
            return m_generatorOptions.includeLowercase;
        case ID_GENERATOR_UPPERCASE:
            return m_generatorOptions.includeUppercase;
        case ID_GENERATOR_NUMBERS:
            return m_generatorOptions.includeNumbers;
        case ID_GENERATOR_SYMBOLS:
            return m_generatorOptions.includeSymbols;
        default:
            return false;
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::handleBack()
    {
        switch (m_screen)
        {
        case Screen::NewVault:
        case Screen::FolderList:
            showScreen(Screen::MainMenu);
            break;
        case Screen::OpenedFolder:
            m_currentFolder.clear();
            showScreen(Screen::MainMenu);
            break;
        case Screen::NewSafe:
        case Screen::SafeList:
            showScreen(Screen::OpenedFolder);
            break;
        case Screen::OpenSafe:
            showScreen(Screen::SafeList);
            break;
        case Screen::OpenedSafe:
            m_safePassword.clear();
            m_contents = {};
            m_currentSafePath.clear();
            m_selectedSafePath.clear();
            showScreen(Screen::OpenedFolder);
            break;
        case Screen::AppList:
            showScreen(Screen::OpenedSafe);
            break;
        case Screen::AppEntry:
            m_currentAppName.clear();
            showScreen(Screen::AppList);
            break;
        case Screen::AddApp:
            clearAppDraft();
            showScreen(Screen::OpenedSafe);
            break;
        case Screen::EditApp:
            clearAppDraft();
            m_notice.clear();
            showScreen(Screen::AppEntry);
            break;
        case Screen::GeneratePassword:
            m_restoreAppDraft = true;
            m_notice.clear();
            showScreen(m_appFormMode == AppFormMode::Edit ? Screen::EditApp : Screen::AddApp);
            break;
        case Screen::MainMenu:
            break;
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::handleItem(std::size_t index)
    {
        switch (m_screen)
        {
        case Screen::FolderList:
            if (index < m_folders.size())
            {
                m_currentFolder = m_folders[index];
                showScreen(Screen::OpenedFolder);
            }
            break;
        case Screen::SafeList:
            if (index < m_safes.size())
            {
                m_selectedSafePath = m_safes[index];
                showScreen(Screen::OpenSafe);
            }
            break;
        case Screen::AppList:
            if (index < m_appNames.size())
            {
                m_currentAppName = m_appNames[index];
                showScreen(Screen::AppEntry);
            }
            break;
        default:
            break;
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::requestQuit()
    {
        if (m_busy)
        {
            m_quitWhenDone = true;
            if (HWND quitButton = GetDlgItem(m_hwnd, ID_QUIT))
            {
                EnableWindow(quitButton, FALSE);
            }
            if (m_busyLabelCtrl != nullptr)
            {
                setControlText(m_busyLabelCtrl, m_busyPrefix + " (quitting after completion)");
            }
            return;
        }

        PostMessageW(m_hwnd, WM_CLOSE, 0, 0);
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::updateThemeBrushes()
    {
        const ThemeColors& colors = themeColors(m_darkMode);
        HBRUSH windowBrush = CreateSolidBrush(colors.windowBackground);
        HBRUSH editBrush = CreateSolidBrush(colors.editBackground);

        if (m_windowBrush != nullptr)
        {
            DeleteObject(m_windowBrush);
        }
        if (m_editBrush != nullptr)
        {
            DeleteObject(m_editBrush);
        }
        m_windowBrush = windowBrush;
        m_editBrush = editBrush;
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::toggleTheme()
    {
        m_darkMode = !m_darkMode;
        updateThemeBrushes();
        applyTitleBarTheme(m_hwnd, m_darkMode);
        if (HWND toggleButton = GetDlgItem(m_hwnd, ID_THEME))
        {
            setControlText(toggleButton, themeToggleLabel(m_darkMode));
        }
        styleProgressBar(m_busyProgressCtrl, themeColors(m_darkMode));
        RedrawWindow(m_hwnd, nullptr, nullptr,
            RDW_ERASE | RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }
}
