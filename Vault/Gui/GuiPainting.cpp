#include "GuiPainting.h"

#include <iterator>
#include <string>
#include <string_view>

#include "GuiText.h"
#include "GuiTheme.h"
#include "PasswordStrengthText.h"
#include "VaultAppConstants.h"

namespace Gui
{
    ////////////////////////////////////////////////////////////////////////////////
    static bool isEditControlId(int controlId)
    {
        return controlId == ID_NAME_EDIT || controlId == ID_USERNAME_EDIT ||
               controlId == ID_PASSWORD_EDIT || controlId == ID_CONFIRM_EDIT ||
               controlId == ID_GENERATED_PASSWORD_EDIT || controlId == ID_ADDITIONAL_INFO_EDIT;
    }

    ////////////////////////////////////////////////////////////////////////////////
    LRESULT colorStaticControl(HDC deviceContext, HWND control,
                               const StaticControlPaintState &state)
    {
        const ThemeColors &colors = themeColors(state.darkMode);
        SetBkMode(deviceContext, TRANSPARENT);

        if (isEditControlId(GetDlgCtrlID(control)))
        {
            SetTextColor(deviceContext,
                         IsWindowEnabled(control) ? colors.text : colors.mutedText);
            SetBkColor(deviceContext, colors.editBackground);
            return reinterpret_cast<LRESULT>(state.editBrush);
        }

        if (control == state.lengthStrengthCtrl)
        {
            SetTextColor(deviceContext, strengthColor(state.lengthLevel, state.darkMode));
        }
        else if (control == state.contentStrengthCtrl)
        {
            SetTextColor(deviceContext, strengthColor(state.contentLevel, state.darkMode));
        }
        else if (control == state.caseStrengthCtrl)
        {
            SetTextColor(deviceContext, strengthColor(state.caseLevel, state.darkMode));
        }
        else if (control == state.patternWarningCtrl)
        {
            SetTextColor(deviceContext, state.hasPatternWarning ? colors.medium : colors.text);
        }
        else
        {
            SetTextColor(deviceContext, colors.text);
        }
        return reinterpret_cast<LRESULT>(state.windowBrush);
    }

    ////////////////////////////////////////////////////////////////////////////////
    static void drawOpenDoorIcon(HDC deviceContext, const RECT &buttonRect, COLORREF color,
                                 bool pressed)
    {
        const int centerX = (buttonRect.left + buttonRect.right) / 2;
        const int centerY = (buttonRect.top + buttonRect.bottom) / 2 + (pressed ? 1 : 0);

        const int frameLeft = centerX - 14;
        const int frameRight = frameLeft + 8;
        const int frameTop = centerY - 8;
        const int frameBottom = centerY + 8;
        const int doorEdge = frameLeft + 15;
        const int arrowStart = frameLeft + 18;
        const int arrowEnd = centerX + 14;

        HPEN pen = CreatePen(PS_SOLID, 2, color);
        HGDIOBJ oldPen = SelectObject(deviceContext, pen);

        MoveToEx(deviceContext, frameRight, frameTop, nullptr);
        LineTo(deviceContext, frameLeft, frameTop);
        LineTo(deviceContext, frameLeft, frameBottom);
        LineTo(deviceContext, frameRight, frameBottom);

        const POINT doorLeaf[]{
            {frameLeft + 2, frameTop + 2},
            {doorEdge, frameTop + 4},
            {doorEdge, frameBottom - 4},
            {frameLeft + 2, frameBottom - 2},
            {frameLeft + 2, frameTop + 2}};
        Polyline(deviceContext, doorLeaf, static_cast<int>(std::size(doorLeaf)));

        MoveToEx(deviceContext, doorEdge - 2, centerY - 1, nullptr);
        LineTo(deviceContext, doorEdge - 2, centerY + 1);

        MoveToEx(deviceContext, arrowStart, centerY, nullptr);
        LineTo(deviceContext, arrowEnd, centerY);
        MoveToEx(deviceContext, arrowEnd - 4, centerY - 4, nullptr);
        LineTo(deviceContext, arrowEnd, centerY);
        LineTo(deviceContext, arrowEnd - 4, centerY + 4);

        SelectObject(deviceContext, oldPen);
        DeleteObject(pen);
    }

    ////////////////////////////////////////////////////////////////////////////////
    static void drawButtonBackground(HDC deviceContext, const RECT& buttonRect,
        HBRUSH windowBrush, COLORREF fill, COLORREF border, bool focused)
    {
        // Clear the native button backing before drawing the rounded shape so
        // its light system background does not show at the corners.
        if (windowBrush != nullptr)
        {
            FillRect(deviceContext, &buttonRect, windowBrush);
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
    }

    ////////////////////////////////////////////////////////////////////////////////
    LRESULT drawOwnerDrawnButton(const DRAWITEMSTRUCT& item, bool darkMode,
        bool keyboardNavigation, bool primary, HBRUSH windowBrush, bool tabSelected)
    {
        if (item.CtlType != ODT_BUTTON || item.hDC == nullptr)
        {
            return 0;
        }

        const ThemeColors& colors = themeColors(darkMode);
        const bool disabled = (item.itemState & ODS_DISABLED) != 0;
        const bool pressed = (item.itemState & ODS_SELECTED) != 0;
        const bool focused = (item.itemState & ODS_FOCUS) != 0 && keyboardNavigation;

        COLORREF fill = colors.buttonBackground;
        COLORREF border = colors.buttonBorder;
        COLORREF text = colors.text;
        if ((primary || tabSelected) && !disabled)
        {
            fill = pressed ? colors.accentPressed : colors.accent;
            if (focused)
            {
                border = darkMode ? colors.accentPressed : colors.onAccent;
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
        drawButtonBackground(deviceContext, buttonRect, windowBrush, fill, border, focused);

        // The QUIT button keeps its text for accessibility but paints an open-door sign instead.
        if (GetDlgCtrlID(item.hwndItem) == ID_QUIT)
        {
            drawOpenDoorIcon(deviceContext, buttonRect, text, pressed);
            return 1;
        }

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
    LRESULT drawCheckboxButton(const DRAWITEMSTRUCT& item, bool checked, bool darkMode,
        bool keyboardNavigation, HBRUSH windowBrush)
    {
        if (item.CtlType != ODT_BUTTON || item.hDC == nullptr)
        {
            return 0;
        }

        const ThemeColors& colors = themeColors(darkMode);
        const bool disabled = (item.itemState & ODS_DISABLED) != 0;
        const bool pressed = (item.itemState & ODS_SELECTED) != 0;
        const bool focused = (item.itemState & ODS_FOCUS) != 0 && keyboardNavigation;

        COLORREF fill = colors.buttonBackground;
        COLORREF border = colors.buttonBorder;
        COLORREF text = colors.text;
        if (disabled)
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
        drawButtonBackground(deviceContext, buttonRect, windowBrush, fill, border, focused);

        constexpr int BOX_SIZE{16};
        const int boxLeft = buttonRect.left + 10;
        const int boxTop = buttonRect.top + (buttonRect.bottom - buttonRect.top - BOX_SIZE) / 2;
        const RECT boxRect{boxLeft, boxTop, boxLeft + BOX_SIZE, boxTop + BOX_SIZE};

        HBRUSH boxBrush = CreateSolidBrush(checked ? colors.accent : colors.editBackground);
        HPEN boxPen = CreatePen(PS_SOLID, 1, checked ? colors.accent : colors.mutedText);
        HGDIOBJ oldBrush = SelectObject(deviceContext, boxBrush);
        HGDIOBJ oldPen = SelectObject(deviceContext, boxPen);
        RoundRect(deviceContext, boxRect.left, boxRect.top, boxRect.right, boxRect.bottom, 6, 6);
        if (checked)
        {
            const int markCenterY = boxRect.top + BOX_SIZE / 2;
            HPEN checkPen = CreatePen(PS_SOLID, 2, colors.onAccent);
            HGDIOBJ oldCheckPen = SelectObject(deviceContext, checkPen);
            MoveToEx(deviceContext, boxRect.left + 4, markCenterY, nullptr);
            LineTo(deviceContext, boxRect.left + 7, markCenterY + 3);
            LineTo(deviceContext, boxRect.left + 12, markCenterY - 4);
            SelectObject(deviceContext, oldCheckPen);
            DeleteObject(checkPen);
        }
        SelectObject(deviceContext, oldBrush);
        SelectObject(deviceContext, oldPen);
        DeleteObject(boxBrush);
        DeleteObject(boxPen);

        const std::wstring label = controlText(item.hwndItem);
        RECT textRect{boxRect.right + 8, buttonRect.top, buttonRect.right - 8, buttonRect.bottom};
        if (pressed)
        {
            OffsetRect(&textRect, 0, 1);
        }
        SetBkMode(deviceContext, TRANSPARENT);
        SetTextColor(deviceContext, text);
        HFONT font = reinterpret_cast<HFONT>(SendMessageW(item.hwndItem, WM_GETFONT, 0, 0));
        HGDIOBJ oldFont = font == nullptr ? nullptr : SelectObject(deviceContext, font);
        DrawTextW(deviceContext, label.c_str(), static_cast<int>(label.size()), &textRect,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        if (oldFont != nullptr)
        {
            SelectObject(deviceContext, oldFont);
        }
        return 1;
    }

    ////////////////////////////////////////////////////////////////////////////////
    LRESULT drawContentStrength(const DRAWITEMSTRUCT &item,
                                const Core::PasswordStrength &strength, bool darkMode, HBRUSH windowBrush)
    {
        if (item.hDC == nullptr)
        {
            return 0;
        }

        const ThemeColors &colors = themeColors(darkMode);
        const RECT contentRect = item.rcItem;
        if (windowBrush != nullptr)
        {
            FillRect(item.hDC, &contentRect, windowBrush);
        }
        SetBkMode(item.hDC, TRANSPARENT);

        HFONT font = reinterpret_cast<HFONT>(SendMessageW(item.hwndItem, WM_GETFONT, 0, 0));
        HGDIOBJ oldFont = font == nullptr ? nullptr : SelectObject(item.hDC, font);

        int x = contentRect.left;
        for (const Core::StrengthTextSegment &segment : Core::contentStrengthSegments(strength))
        {
            COLORREF color = colors.text;
            switch (segment.style)
            {
            case Core::StrengthTextStyle::Normal:
                color = colors.text;
                break;
            case Core::StrengthTextStyle::Level:
                color = strengthColor(strength.contentLevel, darkMode);
                break;
            case Core::StrengthTextStyle::Present:
                color = colors.strong;
                break;
            case Core::StrengthTextStyle::Absent:
                color = colors.weak;
                break;
            }

            const std::wstring wideText = widen(segment.text);
            SetTextColor(item.hDC, color);
            SIZE textSize{};
            GetTextExtentPoint32W(item.hDC, wideText.c_str(),
                                  static_cast<int>(wideText.size()), &textSize);
            RECT textRect{x, contentRect.top, contentRect.right, contentRect.bottom};
            DrawTextW(item.hDC, wideText.c_str(), static_cast<int>(wideText.size()), &textRect,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            x += textSize.cx;
        }

        if (oldFont != nullptr)
        {
            SelectObject(item.hDC, oldFont);
        }
        return 1;
    }
}
