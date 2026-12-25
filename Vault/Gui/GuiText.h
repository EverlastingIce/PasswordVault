#pragma once

#include <filesystem>
#include <string>
#include <string_view>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace Gui
{
    [[nodiscard]] std::wstring widen(std::string_view text);
    [[nodiscard]] std::string narrow(std::wstring_view text);
    [[nodiscard]] std::string normalizeLineEndings(std::string_view text);
    [[nodiscard]] std::string toControlLineEndings(std::string_view text);
    void setControlText(HWND control, std::string_view text);
    [[nodiscard]] std::wstring controlText(HWND control);
    [[nodiscard]] std::string pathText(const std::filesystem::path& path);
    [[nodiscard]] std::string fileNameText(const std::filesystem::path& path);
}
