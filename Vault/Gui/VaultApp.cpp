#include "VaultApp.h"

#include <algorithm>
#include <commctrl.h>
#include <cstring>
#include <dwmapi.h>
#include <exception>
#include <string_view>
#include <uxtheme.h>
#include <utility>

#include "PasswordGenerator.h"
#include "Safe.h"
#include "StringUtils.h"

namespace Gui
{
    constexpr wchar_t WINDOW_CLASS_NAME[] = L"PasswordVaultGuiWindow";
    constexpr int CLIENT_WIDTH{680};
    constexpr int CLIENT_HEIGHT{560};
    constexpr int MARGIN{24};
    constexpr int TITLE_WIDTH{380};
    constexpr int TITLE_X{(CLIENT_WIDTH - TITLE_WIDTH) / 2};
    constexpr int TITLE_Y{16};
    constexpr int TITLE_HEIGHT{34};
    constexpr int NOTICE_Y{92};
    constexpr int NOTICE_HEIGHT{38};
    constexpr int CONTENT_TOP{144};
    constexpr int BUTTON_HEIGHT{32};
    constexpr int BUTTON_SPACING{40};
    constexpr int ITEM_HEIGHT{30};
    constexpr int ITEM_SPACING{36};
    constexpr int FIELD_HEIGHT{26};
    constexpr int NAV_BUTTON_WIDTH{84};
    constexpr int NAV_BUTTON_HEIGHT{28};
    constexpr int THEME_BUTTON_WIDTH{110};
    constexpr int QUIT_Y{16};
    constexpr int BACK_Y{54};
    constexpr int BUSY_LABEL_Y{CLIENT_HEIGHT - 64};
    constexpr int BUSY_PROGRESS_Y{CLIENT_HEIGHT - 42};
    constexpr int BUSY_PROGRESS_HEIGHT{16};

    constexpr UINT WM_APP_WORK_PROGRESS{WM_APP + 1};
    constexpr UINT WM_APP_WORK_DONE{WM_APP + 2};

    enum ControlId : int
    {
        ID_BACK = 1,
        ID_QUIT = 2,
        ID_NEW_VAULT = 3,
        ID_OPEN_FOLDER = 4,
        ID_CREATE_SAFE = 5,
        ID_OPEN_SAFE = 6,
        ID_VIEW_APPS = 7,
        ID_ADD_APP = 8,
        ID_CONFIRM = 9,
        ID_COPY_USERNAME = 10,
        ID_COPY_PASSWORD = 11,
        ID_THEME = 12,
        ID_GENERATE_PASSWORD = 13,
        ID_DIFFICULTY_WEAK = 14,
        ID_DIFFICULTY_MEDIUM = 15,
        ID_DIFFICULTY_STRONG = 16,
        ID_ACCEPT_GENERATED = 17,
        ID_NAME_EDIT = 200,
        ID_USERNAME_EDIT = 201,
        ID_PASSWORD_EDIT = 202,
        ID_CONFIRM_EDIT = 203,
        ID_GENERATED_PASSWORD_EDIT = 204,
        ID_ADDITIONAL_INFO_EDIT = 205,
        ID_ITEM_BASE = 1000
    };

    constexpr DWORD DWMWA_USE_IMMERSIVE_DARK_MODE_VALUE{20};
    constexpr DWORD DWMWA_USE_IMMERSIVE_DARK_MODE_OLD{19};

    enum class DarkColor : COLORREF
    {
        WindowBackground = RGB(24, 27, 33),
        EditBackground = RGB(18, 21, 26),
        ButtonBackground = RGB(45, 52, 62),
        ButtonPressed = RGB(34, 40, 49),
        ButtonDisabled = RGB(35, 39, 46),
        ButtonBorder = RGB(55, 64, 77),
        Accent = RGB(64, 132, 220),
        AccentPressed = RGB(48, 105, 180),
        OnAccent = RGB(245, 248, 252),
        Text = RGB(230, 235, 242),
        MutedText = RGB(138, 150, 166),
        ProgressTrack = RGB(37, 43, 52),
        Weak = RGB(242, 115, 115),
        Medium = RGB(235, 183, 85),
        Strong = RGB(110, 200, 145)
    };

    enum class LightColor : COLORREF
    {
        WindowBackground = RGB(242, 244, 248),
        EditBackground = RGB(255, 255, 255),
        ButtonBackground = RGB(225, 230, 238),
        ButtonPressed = RGB(204, 212, 224),
        ButtonDisabled = RGB(232, 235, 240),
        ButtonBorder = RGB(170, 180, 194),
        Accent = RGB(40, 108, 200),
        AccentPressed = RGB(32, 88, 166),
        OnAccent = RGB(255, 255, 255),
        Text = RGB(28, 34, 42),
        MutedText = RGB(120, 130, 144),
        ProgressTrack = RGB(215, 221, 230),
        Weak = RGB(185, 50, 50),
        Medium = RGB(160, 110, 0),
        Strong = RGB(30, 130, 70)
    };

    struct ThemeColors
    {
        COLORREF windowBackground;
        COLORREF editBackground;
        COLORREF buttonBackground;
        COLORREF buttonPressed;
        COLORREF buttonDisabled;
        COLORREF buttonBorder;
        COLORREF accent;
        COLORREF accentPressed;
        COLORREF onAccent;
        COLORREF text;
        COLORREF mutedText;
        COLORREF progressTrack;
        COLORREF weak;
        COLORREF medium;
        COLORREF strong;
    };

    constexpr ThemeColors DARK_THEME{
        .windowBackground = static_cast<COLORREF>(DarkColor::WindowBackground),
        .editBackground = static_cast<COLORREF>(DarkColor::EditBackground),
        .buttonBackground = static_cast<COLORREF>(DarkColor::ButtonBackground),
        .buttonPressed = static_cast<COLORREF>(DarkColor::ButtonPressed),
        .buttonDisabled = static_cast<COLORREF>(DarkColor::ButtonDisabled),
        .buttonBorder = static_cast<COLORREF>(DarkColor::ButtonBorder),
        .accent = static_cast<COLORREF>(DarkColor::Accent),
        .accentPressed = static_cast<COLORREF>(DarkColor::AccentPressed),
        .onAccent = static_cast<COLORREF>(DarkColor::OnAccent),
        .text = static_cast<COLORREF>(DarkColor::Text),
        .mutedText = static_cast<COLORREF>(DarkColor::MutedText),
        .progressTrack = static_cast<COLORREF>(DarkColor::ProgressTrack),
        .weak = static_cast<COLORREF>(DarkColor::Weak),
        .medium = static_cast<COLORREF>(DarkColor::Medium),
        .strong = static_cast<COLORREF>(DarkColor::Strong)
    };

    constexpr ThemeColors LIGHT_THEME{
        .windowBackground = static_cast<COLORREF>(LightColor::WindowBackground),
        .editBackground = static_cast<COLORREF>(LightColor::EditBackground),
        .buttonBackground = static_cast<COLORREF>(LightColor::ButtonBackground),
        .buttonPressed = static_cast<COLORREF>(LightColor::ButtonPressed),
        .buttonDisabled = static_cast<COLORREF>(LightColor::ButtonDisabled),
        .buttonBorder = static_cast<COLORREF>(LightColor::ButtonBorder),
        .accent = static_cast<COLORREF>(LightColor::Accent),
        .accentPressed = static_cast<COLORREF>(LightColor::AccentPressed),
        .onAccent = static_cast<COLORREF>(LightColor::OnAccent),
        .text = static_cast<COLORREF>(LightColor::Text),
        .mutedText = static_cast<COLORREF>(LightColor::MutedText),
        .progressTrack = static_cast<COLORREF>(LightColor::ProgressTrack),
        .weak = static_cast<COLORREF>(LightColor::Weak),
        .medium = static_cast<COLORREF>(LightColor::Medium),
        .strong = static_cast<COLORREF>(LightColor::Strong)
    };

    ////////////////////////////////////////////////////////////////////////////////
    static std::string_view themeToggleLabel(bool dark)
    {
        return dark ? "Light mode" : "Dark mode";
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::wstring widen(std::string_view text)
    {
        if (text.empty())
        {
            return {};
        }

        const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
            nullptr, 0);
        if (size <= 0)
        {
            return {};
        }

        std::wstring result(static_cast<std::size_t>(size), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
            result.data(), size);
        return result;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::string narrow(std::wstring_view text)
    {
        if (text.empty())
        {
            return {};
        }

        const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
            nullptr, 0, nullptr, nullptr);
        if (size <= 0)
        {
            return {};
        }

        std::string result(static_cast<std::size_t>(size), '\0');
        WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
            result.data(), size, nullptr, nullptr);
        return result;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::string normalizeLineEndings(std::string_view text)
    {
        std::string result;
        result.reserve(text.size());
        for (std::size_t index = 0; index < text.size(); ++index)
        {
            if (text[index] == '\r')
            {
                if (index + 1 < text.size() && text[index + 1] == '\n')
                {
                    ++index;
                }
                result.push_back('\n');
            }
            else
            {
                result.push_back(text[index]);
            }
        }
        return result;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::string toControlLineEndings(std::string_view text)
    {
        std::string result;
        result.reserve(text.size());
        for (const char character : text)
        {
            if (character == '\n')
            {
                result += "\r\n";
            }
            else if (character != '\r')
            {
                result.push_back(character);
            }
        }
        return result;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static void setControlText(HWND control, std::string_view text)
    {
        const std::wstring wideText = widen(text);
        SendMessageW(control, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(wideText.c_str()));
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::wstring controlText(HWND control)
    {
        const int length = static_cast<int>(SendMessageW(control, WM_GETTEXTLENGTH, 0, 0));
        if (length <= 0)
        {
            return {};
        }

        std::wstring text(static_cast<std::size_t>(length) + 1, L'\0');
        const int copied = static_cast<int>(SendMessageW(control, WM_GETTEXT,
            static_cast<WPARAM>(length + 1), reinterpret_cast<LPARAM>(text.data())));
        if (copied <= 0)
        {
            return {};
        }
        text.resize(static_cast<std::size_t>(copied));
        return text;
    }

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
    static std::string pathText(const std::filesystem::path& path)
    {
        return narrow(path.wstring());
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::string fileNameText(const std::filesystem::path& path)
    {
        return pathText(path.filename());
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::string_view levelLabel(Core::StrengthLevel level)
    {
        switch (level)
        {
        case Core::StrengthLevel::Weak:
            return "Weak";
        case Core::StrengthLevel::Medium:
            return "Medium";
        case Core::StrengthLevel::Strong:
            return "Strong";
        }
        return {};
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::string formatLengthStrength(const Core::PasswordStrength& strength)
    {
        std::string label(levelLabel(strength.lengthLevel));
        if (strength.lengthLevel == Core::StrengthLevel::Strong)
        {
            label = "Good";
        }

        return "Length: " + label + " (" + std::to_string(strength.length) +
            (strength.length == 1 ? " character)" : " characters)");
    }

    ////////////////////////////////////////////////////////////////////////////////
    static std::string formatContentStrength(const Core::PasswordStrength& strength)
    {
        std::vector<std::string_view> categories;
        if (strength.hasLetters)
        {
            categories.push_back("letters");
        }
        if (strength.hasNumbers)
        {
            categories.push_back("numbers");
        }
        if (strength.hasSymbols)
        {
            categories.push_back("symbols");
        }

        std::string list;
        for (std::size_t index = 0; index < categories.size(); ++index)
        {
            if (index != 0)
            {
                list += ", ";
            }
            list += categories[index];
        }
        if (list.empty())
        {
            list = "none";
        }

        return "Content: " + std::string(levelLabel(strength.contentLevel)) + " (" +
            std::to_string(categories.size()) + "/3 types: " + list + ")";
    }

    ////////////////////////////////////////////////////////////////////////////////
    static COLORREF strengthColor(Core::StrengthLevel level, bool dark)
    {
        const ThemeColors& colors = dark ? DARK_THEME : LIGHT_THEME;
        switch (level)
        {
        case Core::StrengthLevel::Weak:
            return colors.weak;
        case Core::StrengthLevel::Medium:
            return colors.medium;
        case Core::StrengthLevel::Strong:
            return colors.strong;
        }
        return colors.text;
    }

    ////////////////////////////////////////////////////////////////////////////////
    static void styleProgressBar(HWND progress, const ThemeColors& colors)
    {
        if (progress == nullptr)
        {
            return;
        }

        SetWindowTheme(progress, L"", L"");
        SendMessageW(progress, PBM_SETBKCOLOR, 0, static_cast<LPARAM>(colors.progressTrack));
        SendMessageW(progress, PBM_SETBARCOLOR, 0, static_cast<LPARAM>(colors.accent));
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

        applyTitleBarTheme();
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
            const ThemeColors& colors = m_darkMode ? DARK_THEME : LIGHT_THEME;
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
        const ThemeColors& colors = m_darkMode ? DARK_THEME : LIGHT_THEME;
        SetBkMode(deviceContext, TRANSPARENT);

        const int controlId = GetDlgCtrlID(control);
        if (controlId == ID_NAME_EDIT || controlId == ID_USERNAME_EDIT ||
            controlId == ID_PASSWORD_EDIT || controlId == ID_CONFIRM_EDIT ||
            controlId == ID_GENERATED_PASSWORD_EDIT || controlId == ID_ADDITIONAL_INFO_EDIT)
        {
            SetTextColor(deviceContext,
                IsWindowEnabled(control) ? colors.text : colors.mutedText);
            SetBkColor(deviceContext, colors.editBackground);
            return reinterpret_cast<LRESULT>(m_editBrush);
        }

        if (control == m_lengthStrengthCtrl)
        {
            SetTextColor(deviceContext, strengthColor(m_lengthLevel, m_darkMode));
        }
        else if (control == m_contentStrengthCtrl)
        {
            SetTextColor(deviceContext, strengthColor(m_contentLevel, m_darkMode));
        }
        else
        {
            SetTextColor(deviceContext, colors.text);
        }
        return reinterpret_cast<LRESULT>(m_windowBrush);
    }

    ////////////////////////////////////////////////////////////////////////////////
    LRESULT VaultApp::handleDrawItem(const DRAWITEMSTRUCT& item) const
    {
        if (item.CtlType != ODT_BUTTON || item.hDC == nullptr)
        {
            return 0;
        }

        const ThemeColors& colors = m_darkMode ? DARK_THEME : LIGHT_THEME;
        const bool primary = std::find(m_primaryButtons.begin(), m_primaryButtons.end(),
            item.hwndItem) != m_primaryButtons.end();
        const bool disabled = (item.itemState & ODS_DISABLED) != 0;
        const bool pressed = (item.itemState & ODS_SELECTED) != 0;
        const bool focused = (item.itemState & ODS_FOCUS) != 0 && m_keyboardNavigation;

        COLORREF fill = colors.buttonBackground;
        COLORREF border = colors.buttonBorder;
        COLORREF text = colors.text;
        if (primary && !disabled)
        {
            fill = pressed ? colors.accentPressed : colors.accent;
            if (focused)
            {
                border = m_darkMode ? colors.accentPressed : colors.onAccent;
            }
            else
            {
                border = fill;
            }
            text = colors.onAccent;
        }
        else if (disabled)
        {
            fill = colors.buttonDisabled;
            text = colors.mutedText;
        }
        else
        {
            fill = pressed ? colors.buttonPressed : colors.buttonBackground;
            border = focused ? colors.accent : colors.buttonBorder;
        }

        HDC deviceContext = item.hDC;
        const RECT buttonRect = item.rcItem;
        // Clear the native button backing before drawing the rounded shape so
        // its light system background does not show at the corners.
        if (m_windowBrush != nullptr)
        {
            FillRect(deviceContext, &buttonRect, m_windowBrush);
        }
        HBRUSH fillBrush = CreateSolidBrush(fill);
        HPEN borderPen = CreatePen(PS_SOLID, focused ? 2 : 1, border);
        HGDIOBJ oldBrush = SelectObject(deviceContext, fillBrush);
        HGDIOBJ oldPen = SelectObject(deviceContext, borderPen);
        RoundRect(deviceContext, buttonRect.left, buttonRect.top, buttonRect.right,
            buttonRect.bottom, 10, 10);
        SelectObject(deviceContext, oldBrush);
        SelectObject(deviceContext, oldPen);
        DeleteObject(fillBrush);
        DeleteObject(borderPen);

        const std::wstring label = controlText(item.hwndItem);
        RECT textRect = buttonRect;
        if (pressed)
        {
            OffsetRect(&textRect, 0, 1);
        }
        SetBkMode(deviceContext, TRANSPARENT);
        SetTextColor(deviceContext, text);
        HFONT font = reinterpret_cast<HFONT>(SendMessageW(item.hwndItem, WM_GETFONT, 0, 0));
        HGDIOBJ oldFont = font == nullptr ? nullptr : SelectObject(deviceContext, font);
        DrawTextW(deviceContext, label.c_str(), static_cast<int>(label.size()), &textRect,
            DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        if (oldFont != nullptr)
        {
            SelectObject(deviceContext, oldFont);
        }
        return 1;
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
        const ThemeColors& colors = m_darkMode ? DARK_THEME : LIGHT_THEME;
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
    void VaultApp::applyTitleBarTheme()
    {
        if (m_hwnd == nullptr)
        {
            return;
        }

        const BOOL dark = m_darkMode ? TRUE : FALSE;
        if (FAILED(DwmSetWindowAttribute(m_hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE_VALUE,
            &dark, sizeof(dark))))
        {
            DwmSetWindowAttribute(m_hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE_OLD, &dark,
                sizeof(dark));
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void VaultApp::toggleTheme()
    {
        m_darkMode = !m_darkMode;
        updateThemeBrushes();
        applyTitleBarTheme();
        if (HWND toggleButton = GetDlgItem(m_hwnd, ID_THEME))
        {
            setControlText(toggleButton, themeToggleLabel(m_darkMode));
        }
        styleProgressBar(m_busyProgressCtrl, m_darkMode ? DARK_THEME : LIGHT_THEME);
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
            styleProgressBar(m_busyProgressCtrl, m_darkMode ? DARK_THEME : LIGHT_THEME);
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

        setControlText(m_lengthStrengthCtrl, formatLengthStrength(strength));
        setControlText(m_contentStrengthCtrl, formatContentStrength(strength));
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

        const int length = static_cast<int>(SendMessageW(control, WM_GETTEXTLENGTH, 0, 0));
        if (length <= 0)
        {
            return {};
        }

        std::wstring buffer(static_cast<std::size_t>(length) + 1, L'\0');
        const int copied = static_cast<int>(
            SendMessageW(control, WM_GETTEXT, static_cast<WPARAM>(length + 1),
                reinterpret_cast<LPARAM>(buffer.data())));
        if (copied <= 0)
        {
            return {};
        }
        buffer.resize(static_cast<std::size_t>(copied));
        return normalizeLineEndings(narrow(buffer));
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
        m_initialFocus = addButton("Weak (7 letters)", ID_DIFFICULTY_WEAK, buttonX, y, 420,
            BUTTON_HEIGHT);
        y += BUTTON_SPACING;
        addButton("Medium (10 letters and numbers)", ID_DIFFICULTY_MEDIUM, buttonX, y, 420,
            BUTTON_HEIGHT);
        y += BUTTON_SPACING;
        addButton("Strong (16 letters, numbers, and symbols)", ID_DIFFICULTY_STRONG, buttonX, y,
            420, BUTTON_HEIGHT);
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

        m_appNames.clear();
        for (const auto& [appName, entry] : m_contents.apps)
        {
            (void)entry;
            m_appNames.push_back(appName);
        }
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

        try
        {
            Safe::SafeContents updated = m_contents;
            updated.apps[appName] = Safe::AppEntry{username, password, additionalInformation};
            startWorker(WorkerResult::Kind::AddApp, "Encrypting safe",
                [safePath = m_currentSafePath, safeName, appName, safePassword = m_safePassword,
                    updated = std::move(updated)](WorkerResult& result,
                    const Safe::ProgressCallback& progress)
                {
                    result.safeName = safeName;
                    result.appName = appName;
                    Safe::SafeFile::save(safePath, updated, safePassword, progress);
                    result.contents = updated;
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
