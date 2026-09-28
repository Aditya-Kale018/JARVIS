#pragma once

#include <chrono>
#include <string>

namespace jarvis {

using TimePoint = std::chrono::system_clock::time_point;

// Decision log entry (PRD §26).
struct HistoryEntry {
    TimePoint timestamp;
    int taskId = -1;
    std::string taskTitle;
    double score = 0.0;
    std::string risk;
    std::string strategyUsed;
};

} // namespace jarvis
