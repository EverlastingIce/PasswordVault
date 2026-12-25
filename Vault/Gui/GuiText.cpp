#include "GuiText.h"

namespace Gui
{
    ////////////////////////////////////////////////////////////////////////////////
    std::wstring widen(std::string_view text)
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
    std::string narrow(std::wstring_view text)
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
    std::string normalizeLineEndings(std::string_view text)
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
    std::string toControlLineEndings(std::string_view text)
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
    void setControlText(HWND control, std::string_view text)
    {
        const std::wstring wideText = widen(text);
        SendMessageW(control, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(wideText.c_str()));
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::wstring controlText(HWND control)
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
    std::string pathText(const std::filesystem::path& path)
    {
        return narrow(path.wstring());
    }

    ////////////////////////////////////////////////////////////////////////////////
    std::string fileNameText(const std::filesystem::path& path)
    {
        return pathText(path.filename());
    }
}
