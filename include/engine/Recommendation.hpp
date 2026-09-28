#pragma once

#include <string>
#include <vector>

#include "engine/RiskLevel.hpp"

namespace jarvis {

struct AlternativeTask {
    int taskId;
    std::string title;
    double score;
};

// Result of one decision (PRD §13/§26). Holds the chosen task's id rather
// than a raw Task* to avoid dangling references once the underlying
// TaskManager mutates.
struct Recommendation {
    bool hasRecommendation = false;
    int taskId = -1;
    std::string taskTitle;
    double decisionScore = 0.0;
    std::vector<std::string> topReasons;
    RiskLevel riskIfDelayed = RiskLevel::LOW;
    std::vector<AlternativeTask> alternatives;
    std::vector<std::string> warnings;
    std::string explanationSentence;
};

} // namespace jarvis
