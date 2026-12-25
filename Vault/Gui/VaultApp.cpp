#include "VaultApp.h"

#include <algorithm>
#include <commctrl.h>
#include <cstring>
#include <exception>
#include <string_view>
#include <utility>

#include "GuiPainting.h"
#include "GuiText.h"
#include "GuiTheme.h"
#include "PasswordGenerator.h"
#include "PasswordStrengthText.h"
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
            .lengthLevel = m_lengthLevel,
            .contentStrengthCtrl = m_contentStrengthCtrl,
            .contentLevel = m_contentLevel
        };
        return colorStaticControl(deviceContext, control, state);
    }

    ////////////////////////////////////////////////////////////////////////////////
    LRESULT VaultApp::handleDrawItem(const DRAWITEMSTRUCT& item) const
    {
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
                clearAddAppDraft();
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
        case Screen::GeneratePassword:
            if (commandId == ID_DIFFICULTY_WEAK)
            {
                generateNewPassword(Core::StrengthLevel::Weak);
            }
            else if (commandId == ID_DIFFICULTY_MEDIUM)
            {
                generateNewPassword(Core::StrengthLevel::Medium);
            }
            else if (commandId == ID_DIFFICULTY_STRONG)
            {
                generateNewPassword(Core::StrengthLevel::Strong);
            }
            else if (commandId == ID_ACCEPT_GENERATED)
            {
                acceptGeneratedPassword();
            }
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
            break;
        default:
            break;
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
            clearAddAppDraft();
            showScreen(Screen::OpenedSafe);
            break;
        case Screen::GeneratePassword:
            m_restoreAddAppDraft = true;
            m_notice.clear();
            showScreen(Screen::AddApp);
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

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::startWorker(WorkerResult::Kind kind, std::string_view busyLabel,
        std::function<void(WorkerResult&, const Safe::ProgressCallback&)> task)
    {
        if (m_busy)
        {
            return;
        }

        m_busy = true;
        m_notice.clear();
        setNotice({});
        addBusyControls(busyLabel);
        setInteractiveControlsEnabled(false);

        if (m_worker.joinable())
        {
            m_worker.join();
        }

        const HWND hwnd = m_hwnd;
        try
        {
            m_worker = std::thread([this, hwnd, kind, task = std::move(task)]()
            {
                WorkerResult result;
                result.kind = kind;
                const Safe::ProgressCallback progress = [hwnd](int percent)
                {
                    if (hwnd != nullptr)
                    {
                        PostMessageW(hwnd, WM_APP_WORK_PROGRESS, static_cast<WPARAM>(percent), 0);
                    }
                };

                try
                {
                    task(result, progress);
                    result.succeeded = true;
                }
                catch (const Safe::AuthenticationError&)
                {
                    result.authenticationFailed = true;
                    result.errorMessage = "Incorrect password or corrupted safe file.";
                }
                catch (const std::exception& error)
                {
                    result.errorMessage = error.what();
                }
                catch (...)
                {
                    result.errorMessage = "Unexpected error.";
                }

                m_workerResult = std::move(result);
                if (hwnd != nullptr)
                {
                    PostMessageW(hwnd, WM_APP_WORK_DONE, 0, 0);
                }
            });
        }
        catch (...)
        {
            m_busy = false;
            removeBusyControls();
            setInteractiveControlsEnabled(true);
            throw;
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::handleWorkerProgress(int percent)
    {
        if (!m_busy)
        {
            return;
        }

        const int clamped = std::clamp(percent, 0, 100);
        if (m_busyProgressCtrl != nullptr)
        {
            SendMessageW(m_busyProgressCtrl, PBM_SETPOS, static_cast<WPARAM>(clamped), 0);
        }
        if (m_busyLabelCtrl != nullptr)
        {
            std::string label = m_busyPrefix + " " + std::to_string(clamped) + "%";
            if (m_quitWhenDone)
            {
                label += " (quitting after completion)";
            }
            setControlText(m_busyLabelCtrl, label);
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::handleWorkerDone()
    {
        if (m_worker.joinable())
        {
            m_worker.join();
        }
        m_busy = false;
        removeBusyControls();
        setInteractiveControlsEnabled(true);

        WorkerResult result = std::move(m_workerResult);
        m_workerResult = WorkerResult{};

        if (m_quitWhenDone)
        {
            m_quitWhenDone = false;
            PostMessageW(m_hwnd, WM_CLOSE, 0, 0);
            return;
        }

        switch (result.kind)
        {
        case WorkerResult::Kind::CreateSafe:
            if (result.succeeded)
            {
                m_notice = "Created safe [" + result.safeName + "] in vault [" +
                    result.vaultName + "]";
                showScreen(Screen::OpenedFolder);
            }
            else
            {
                setNotice("Could not create safe: " + result.errorMessage);
            }
            break;
        case WorkerResult::Kind::OpenSafe:
            if (result.succeeded)
            {
                m_currentSafePath = result.safePath;
                m_safePassword = std::move(result.safePassword);
                m_contents = std::move(result.contents);
                showScreen(Screen::OpenedSafe);
            }
            else if (result.authenticationFailed)
            {
                m_notice = "Incorrect password for safe [" + result.safeName + "]";
                showScreen(Screen::SafeList);
            }
            else
            {
                m_notice = "Could not open safe [" + result.safeName + "]: " + result.errorMessage;
                showScreen(Screen::SafeList);
            }
            break;
        case WorkerResult::Kind::AddApp:
            if (result.succeeded)
            {
                m_contents = std::move(result.contents);
                m_notice = "Added app [" + result.appName + "] to safe [" + result.safeName + "]";
                clearAddAppDraft();
                showScreen(Screen::OpenedSafe);
            }
            else
            {
                setNotice("Could not add app: " + result.errorMessage);
            }
            break;
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::addBusyControls(std::string_view label)
    {
        m_busyPrefix = std::string(label);
        m_busyLabelCtrl = addLabel(m_busyPrefix + " 0%", MARGIN, BUSY_LABEL_Y,
            CLIENT_WIDTH - 2 * MARGIN, 18);
        m_busyProgressCtrl = addControl(0, PROGRESS_CLASSW, {}, PBS_SMOOTH, MARGIN,
            BUSY_PROGRESS_Y, CLIENT_WIDTH - 2 * MARGIN, BUSY_PROGRESS_HEIGHT);
        if (m_busyProgressCtrl != nullptr)
        {
            SendMessageW(m_busyProgressCtrl, PBM_SETRANGE32, 0, 100);
            SendMessageW(m_busyProgressCtrl, PBM_SETPOS, 0, 0);
            styleProgressBar(m_busyProgressCtrl, themeColors(m_darkMode));
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::removeBusyControls()
    {
        const HWND controls[] = {m_busyLabelCtrl, m_busyProgressCtrl};
        for (const HWND control : controls)
        {
            if (control == nullptr)
            {
                continue;
            }
            DestroyWindow(control);
            m_controls.erase(std::remove(m_controls.begin(), m_controls.end(), control),
                m_controls.end());
        }
        m_busyLabelCtrl = nullptr;
        m_busyProgressCtrl = nullptr;
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::setInteractiveControlsEnabled(bool enabled)
    {
        for (const HWND control : m_controls)
        {
            if (control == nullptr)
            {
                continue;
            }

            const int controlId = GetDlgCtrlID(control);
            if (controlId != 0 && controlId != ID_QUIT)
            {
                EnableWindow(control, enabled ? TRUE : FALSE);
            }
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::updateStrengthDisplay()
    {
        if (m_lengthStrengthCtrl == nullptr || m_contentStrengthCtrl == nullptr)
        {
            return;
        }

        const std::string password = m_screen == Screen::GeneratePassword
            ? editText(ID_GENERATED_PASSWORD_EDIT)
            : editText(ID_PASSWORD_EDIT);
        const Core::PasswordStrength strength = Core::evaluatePasswordStrength(password);
        m_lengthLevel = strength.lengthLevel;
        m_contentLevel = strength.contentLevel;

        setControlText(m_lengthStrengthCtrl, Core::formatLengthStrength(strength));
        setControlText(m_contentStrengthCtrl, Core::formatContentStrength(strength));
        InvalidateRect(m_lengthStrengthCtrl, nullptr, TRUE);
        InvalidateRect(m_contentStrengthCtrl, nullptr, TRUE);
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
    void VaultApp::clearAddAppDraft()
    {
        m_addAppDraftName.clear();
        m_addAppDraftUsername.clear();
        m_addAppDraftPassword.clear();
        m_addAppDraftConfirmation.clear();
        m_addAppDraftAdditionalInformation.clear();
        m_restoreAddAppDraft = false;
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
        m_busyLabelCtrl = nullptr;
        m_busyProgressCtrl = nullptr;
        m_initialFocus = nullptr;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static int centeredX(int width)
    {
        return (CLIENT_WIDTH - width) / 2;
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
        case Screen::GeneratePassword:
            buildGeneratePassword();
            break;
        }

        if (m_initialFocus != nullptr)
        {
            SetFocus(m_initialFocus);
        }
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
    void VaultApp::openPasswordGenerator()
    {
        m_addAppDraftName = editText(ID_NAME_EDIT);
        m_addAppDraftUsername = editText(ID_USERNAME_EDIT);
        m_addAppDraftPassword = editText(ID_PASSWORD_EDIT);
        m_addAppDraftConfirmation = editText(ID_CONFIRM_EDIT);
        m_addAppDraftAdditionalInformation = editText(ID_ADDITIONAL_INFO_EDIT);
        m_restoreAddAppDraft = false;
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
    void VaultApp::acceptGeneratedPassword()
    {
        const std::string password = editText(ID_GENERATED_PASSWORD_EDIT);
        if (password.empty())
        {
            return;
        }
        m_addAppDraftPassword = password;
        m_addAppDraftConfirmation = password;
        m_restoreAddAppDraft = true;
        m_notice.clear();
        showScreen(Screen::AddApp);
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
