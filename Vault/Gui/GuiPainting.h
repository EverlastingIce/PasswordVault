#pragma once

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
    struct StaticControlPaintState
    {
        bool darkMode{};
        HBRUSH windowBrush{nullptr};
        HBRUSH editBrush{nullptr};
        HWND lengthStrengthCtrl{nullptr};
        Core::StrengthLevel lengthLevel{Core::StrengthLevel::Weak};
        HWND contentStrengthCtrl{nullptr};
        Core::StrengthLevel contentLevel{Core::StrengthLevel::Weak};
        HWND caseStrengthCtrl{nullptr};
        Core::StrengthLevel caseLevel{Core::StrengthLevel::Weak};
        HWND patternWarningCtrl{nullptr};
        bool hasPatternWarning{};
    };

    [[nodiscard]] LRESULT colorStaticControl(HDC deviceContext, HWND control,
        const StaticControlPaintState& state);

    [[nodiscard]] LRESULT drawOwnerDrawnButton(const DRAWITEMSTRUCT& item, bool darkMode,
        bool keyboardNavigation, bool primary, HBRUSH windowBrush, bool tabSelected = false);

    [[nodiscard]] LRESULT drawCheckboxButton(const DRAWITEMSTRUCT& item, bool checked,
        bool darkMode, bool keyboardNavigation, HBRUSH windowBrush);

    [[nodiscard]] LRESULT drawContentStrength(const DRAWITEMSTRUCT& item,
        const Core::PasswordStrength& strength, bool darkMode, HBRUSH windowBrush);
}
