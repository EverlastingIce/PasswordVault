#pragma once

#include <functional>

namespace Safe
{
    // Percentages are monotonically non-decreasing. 100 is reported only after
    // the entire operation has completed successfully.
    using ProgressCallback = std::function<void(int percent)>;
}
