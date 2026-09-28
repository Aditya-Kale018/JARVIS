#include "engine/EmergencyRule.hpp"

namespace jarvis {

RuleResult EmergencyRule::evaluate(const Task& task, const UserState& /*state*/) const {
    RuleResult result;
    if (task.category() == TaskCategory::EMERGENCY) {
        result.scoreContribution = 100.0;
        result.explanation = "This is an EMERGENCY task and should dominate ranking.";
    } else {
        result.scoreContribution = 0.0;
        result.explanation = "Not an emergency task.";
    }
    return result;
}

} // namespace jarvis
