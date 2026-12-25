#pragma once

#include <string_view>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "PasswordStrength.h"

namespace Gui
{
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

    [[nodiscard]] const ThemeColors& themeColors(bool dark);
    [[nodiscard]] std::string_view themeToggleLabel(bool dark);
    [[nodiscard]] COLORREF strengthColor(Core::StrengthLevel level, bool dark);
    void applyTitleBarTheme(HWND window, bool dark);
    void styleProgressBar(HWND progress, const ThemeColors& colors);
}
