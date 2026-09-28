#pragma once

#include <string>

namespace jarvis {

// User preferences (PRD §26). Owned by User.
struct Settings {
    std::string strategyName = "Balanced";
    bool colorEnabled = false;
};

} // namespace jarvis
