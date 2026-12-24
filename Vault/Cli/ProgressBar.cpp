#include "ProgressBar.h"

#include <ostream>
#include <string_view>

namespace Cli
{
    constexpr int BAR_WIDTH{24};
    constexpr std::string_view ERASE_LINE{"\x1b[2K"};
    constexpr std::string_view ERASE_TO_LINE_END{"\x1b[K"};

    ////////////////////////////////////////////////////////////////////////////////
    static std::string formatProgressLine(std::string_view label, int percent)
    {
        const int filled = (percent * BAR_WIDTH) / 100;

        std::string line(label);
        if (!line.empty())
        {
            line.push_back(' ');
        }
        line.push_back('[');
        line.append(static_cast<std::size_t>(filled), '#');
        line.append(static_cast<std::size_t>(BAR_WIDTH - filled), '-');
        line.append("] ");

        const std::string percentText = std::to_string(percent);
        if (percentText.size() < 3)
        {
            line.append(3 - percentText.size(), ' ');
        }
        line += percentText;
        line.push_back('%');
        return line;
    }

    ////////////////////////////////////////////////////////////////////////////////
    ProgressBar::ProgressBar(std::ostream& output, std::string_view label)
        : m_output(output), m_label(label)
    {
    }

    ////////////////////////////////////////////////////////////////////////////////
    ProgressBar::~ProgressBar()
    {
        if (m_visible)
        {
            m_output << '\r' << ERASE_LINE;
            m_output.flush();
        }
    }

    ////////////////////////////////////////////////////////////////////////////////
    void ProgressBar::update(int percent)
    {
        if (percent < 0)
        {
            percent = 0;
        }
        else if (percent > 100)
        {
            percent = 100;
        }

        if (percent >= 100)
        {
            if (m_visible)
            {
                m_output << '\r' << ERASE_LINE;
                m_visible = false;
                m_lastPercent = -1;
                m_output.flush();
            }
            return;
        }

        if (m_visible && percent == m_lastPercent)
        {
            return;
        }

        m_output << '\r' << formatProgressLine(m_label, percent) << ERASE_TO_LINE_END;
        m_lastPercent = percent;
        m_visible = true;
        m_output.flush();
    }
}
