#pragma once

#include <iosfwd>
#include <string>
#include <string_view>

namespace Cli
{
    class ProgressBar
    {
    public:
        explicit ProgressBar(std::ostream& output, std::string_view label);
        ~ProgressBar();

        ProgressBar(const ProgressBar&) = delete;
        ProgressBar& operator=(const ProgressBar&) = delete;

        void update(int percent);

    private:
        std::ostream& m_output;
        std::string m_label;
        int m_lastPercent{-1};
        bool m_visible{false};
    };
}
