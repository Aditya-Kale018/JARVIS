#include "engine/TimeCompatibilityRule.hpp"

#include <algorithm>

namespace jarvis {

RuleResult TimeCompatibilityRule::evaluate(const Task& task, const UserState& state) const {
    RuleResult result;
    int duration = task.estimatedDurationMinutes();
    int available = state.availableTimeMinutes();
    if (duration <= available) {
        result.scoreContribution = 100.0;
        result.explanation = "Fits comfortably within the " + std::to_string(available) +
            " minutes available.";
    } else {
        double penalty = 2.0 * static_cast<double>(duration - available);
        result.scoreContribution = std::max(0.0, 100.0 - penalty);
        result.passed = false;
        result.severity = result.scoreContribution <= 0.0 ? ConflictSeverity::HIGH : ConflictSeverity::MEDIUM;
        result.explanation = "Requires " + std::to_string(duration) + " min but only " +
            std::to_string(available) + " min available.";
    }
    return result;
}

} // namespace jarvis
