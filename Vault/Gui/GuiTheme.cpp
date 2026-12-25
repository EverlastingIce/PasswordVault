#include "GuiTheme.h"

#include <commctrl.h>
#include <dwmapi.h>
#include <uxtheme.h>

namespace Gui
{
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
    const ThemeColors& themeColors(bool dark)
    {
        return dark ? DARK_THEME : LIGHT_THEME;
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::string_view themeToggleLabel(bool dark)
    {
        return dark ? "Light mode" : "Dark mode";
    }

    ////////////////////////////////////////////////////////////////////////////////
    COLORREF strengthColor(Core::StrengthLevel level, bool dark)
    {
        const ThemeColors& colors = themeColors(dark);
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
    void applyTitleBarTheme(HWND window, bool dark)
    {
        if (window == nullptr)
        {
            return;
        }

        const BOOL darkMode = dark ? TRUE : FALSE;
        if (FAILED(DwmSetWindowAttribute(window, DWMWA_USE_IMMERSIVE_DARK_MODE_VALUE,
            &darkMode, sizeof(darkMode))))
        {
            DwmSetWindowAttribute(window, DWMWA_USE_IMMERSIVE_DARK_MODE_OLD, &darkMode,
                sizeof(darkMode));
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void styleProgressBar(HWND progress, const ThemeColors& colors)
    {
        if (progress == nullptr)
        {
            return;
        }

        SetWindowTheme(progress, L"", L"");
        SendMessageW(progress, PBM_SETBKCOLOR, 0, static_cast<LPARAM>(colors.progressTrack));
        SendMessageW(progress, PBM_SETBARCOLOR, 0, static_cast<LPARAM>(colors.accent));
    }
}
