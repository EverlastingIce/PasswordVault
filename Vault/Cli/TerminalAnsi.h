#pragma once

#include <string_view>

namespace Cli
{
    // Clears the visible screen and scrollback, then moves the cursor home.
    constexpr std::string_view CLEAR_SCREEN_SEQUENCE{"\x1b[2J\x1b[3J\x1b[H"};
    // DECSC/DECRC save and restore the cursor without clearing or scrolling.
    constexpr std::string_view SAVE_CURSOR{"\x1b" "7"};
    constexpr std::string_view RESTORE_CURSOR{"\x1b" "8"};
    constexpr std::string_view ERASE_LINE{"\x1b[2K"};
    constexpr std::string_view ERASE_TO_LINE_END{"\x1b[K"};
    // The strength meter always occupies exactly four rows above the prompt.
    constexpr std::string_view MOVE_UP_FOUR_LINES{"\x1b[4A"};
}
