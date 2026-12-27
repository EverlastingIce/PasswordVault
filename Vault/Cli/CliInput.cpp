#include "Cli.h"

#include <array>
#include <cstddef>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <conio.h>
#include <io.h>
#include <windows.h>
#endif

#include "PasswordPattern.h"
#include "PasswordStrength.h"
#include "PasswordStrengthDisplay.h"
#include "StringUtils.h"
#include "TerminalAnsi.h"

namespace Cli
{
#ifdef _WIN32
    ////////////////////////////////////////////////////////////////////////////////
    static std::size_t consoleColumns()
    {
        CONSOLE_SCREEN_BUFFER_INFO info{};
        const HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
        if (handle != nullptr && handle != INVALID_HANDLE_VALUE &&
            GetConsoleScreenBufferInfo(handle, &info))
        {
            const int width = info.srWindow.Right - info.srWindow.Left + 1;
            if (width > 0)
            {
                return static_cast<std::size_t>(width);
            }
        }
        return 80;
    }
#endif

    ////////////////////////////////////////////////////////////////////////////////
    static std::string normalizedAnswer(std::string_view answer)
    {
        return Core::toLowerAscii(Core::trim(answer));
    }

    ////////////////////////////////////////////////////////////////////////////////
    Cli::YesNoAnswer Cli::promptYesNo(std::string_view prompt, bool emptyMeansYes)
    {
        for (;;)
        {
            m_out << prompt;
            m_out.flush();

            std::string answer;
            if (!std::getline(m_in, answer))
            {
                m_endOfInput = true;
                return YesNoAnswer::EndOfInput;
            }

            answer = normalizedAnswer(answer);
            if (answer.empty())
            {
                return emptyMeansYes ? YesNoAnswer::Yes : YesNoAnswer::No;
            }
            if (answer == "y" || answer == "yes")
            {
                return YesNoAnswer::Yes;
            }
            if (answer == "n" || answer == "no")
            {
                return YesNoAnswer::No;
            }

            m_out << "Please answer yes or no.\n";
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    bool Cli::promptPassword(std::string_view prompt, std::string& password, bool showStrength)
    {
        password.clear();

#ifdef _WIN32
        if (isInteractiveConsole())
        {
            if (showStrength)
            {
                // Draw the initial strength rows above the prompt so the prompt line
                // stays last and typing happens directly after the colon.
                const Core::PasswordStrength initial = Core::evaluatePasswordStrength(password);
                const Core::PasswordPatternResult initialPatterns =
                    Core::checkPasswordPatterns(password);
                const std::array<std::string, 4> rows =
                    formatPasswordStrengthRows(initial, initialPatterns);
                m_out << '\n';
                for (const std::string& row : rows)
                {
                    m_out << row << '\n';
                }
                m_out << prompt;
            }
            else
            {
                m_out << '\n' << prompt;
            }
            m_out.flush();
            return readPasswordInteractive(prompt, password, showStrength);
        }
#endif

        std::string line;
        if (!std::getline(m_in, line))
        {
            m_out << prompt << '\n';
            m_out.flush();
            m_endOfInput = true;
            return false;
        }

        password = std::move(line);
        if (showStrength)
        {
            const Core::PasswordStrength strength = Core::evaluatePasswordStrength(password);
            const Core::PasswordPatternResult patterns = Core::checkPasswordPatterns(password);
            const std::array<std::string, 4> rows =
                formatPasswordStrengthRows(strength, patterns);
            // Non-interactive streams cannot redraw in place, so emit the final
            // strength rows above the prompt to match the interactive layout.
            m_out << '\n';
            for (const std::string& row : rows)
            {
                m_out << row << '\n';
            }
            m_out << prompt << '\n';
        }
        else
        {
            m_out << '\n' << prompt << '\n';
        }
        m_out.flush();
        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////
    bool Cli::isInteractiveConsole() const
    {
#ifdef _WIN32
        return &m_in == &std::cin && &m_out == &std::cout &&
            _isatty(_fileno(stdin)) != 0 && _isatty(_fileno(stdout)) != 0;
#else
        return false;
#endif
    }

#ifdef _WIN32
    ////////////////////////////////////////////////////////////////////////////////
    bool Cli::readPasswordInteractive(std::string_view prompt, std::string& password, bool showStrength)
    {
        const std::size_t lineBreak = prompt.find_last_of('\n');
        const std::size_t promptLength = lineBreak == std::string_view::npos
            ? prompt.size()
            : prompt.size() - lineBreak - 1;
        const std::size_t columns = consoleColumns();
        const std::size_t maskCapacity =
            columns > promptLength + 1 ? columns - promptLength - 1 : 0;

        // Keep the saved cursor at the end of the prompt line (before any mask
        // characters). Every redraw restores it and returns to it, so nothing
        // is duplicated and the prompt line stays put.
        m_out << SAVE_CURSOR;
        m_out.flush();

        auto redraw = [&]()
        {
            const std::size_t shownStars = password.size() < maskCapacity ? password.size() : maskCapacity;

            if (showStrength)
            {
                const Core::PasswordStrength strength = Core::evaluatePasswordStrength(password);
                const Core::PasswordPatternResult patterns = Core::checkPasswordPatterns(password);
                const std::array<std::string, 4> rows =
                    formatPasswordStrengthRows(strength, patterns);
                m_out << RESTORE_CURSOR << '\r' << MOVE_UP_FOUR_LINES;
                for (std::size_t index = 0; index < rows.size(); ++index)
                {
                    m_out << ERASE_LINE << rows[index];
                    if (index + 1 < rows.size())
                    {
                        m_out << '\n';
                    }
                }
                m_out << RESTORE_CURSOR;
            }
            else
            {
                m_out << RESTORE_CURSOR;
            }

            m_out << ERASE_TO_LINE_END << std::string(shownStars, '*');
            m_out.flush();
        };

        for (;;)
        {
            const int key = _getch();
            if (key == 0 || key == 0xE0)
            {
                // Extended key (arrows, function keys): consume the scan code and ignore it.
                (void)_getch();
                continue;
            }

            if (key == '\r' || key == '\n')
            {
                m_out << '\n';
                m_out.flush();
                return true;
            }

            if (key == 3 || key == 26)
            {
                // Ctrl+C / Ctrl+Z: clear the mask characters and cancel entry.
                m_out << RESTORE_CURSOR << ERASE_TO_LINE_END << '\n';
                m_out.flush();
                return false;
            }

            if (key == 8 || key == 127)
            {
                if (!password.empty())
                {
                    password.pop_back();
                    redraw();
                }
                continue;
            }

            if (key >= 32)
            {
                password.push_back(static_cast<char>(key));
                redraw();
            }
        }
    }
#endif

    ////////////////////////////////////////////////////////////////////////////////
    Cli::InputStatus Cli::readNumber(int& value)
    {
        m_out.flush();

        std::string line;
        if (!std::getline(m_in, line))
        {
            m_endOfInput = true;
            return InputStatus::EndOfInput;
        }

        const auto parsed = Core::parseInteger(line);
        if (!parsed)
        {
            return InputStatus::Invalid;
        }

        value = *parsed;
        return InputStatus::Ok;
    }
}
