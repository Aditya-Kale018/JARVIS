#include "engine/BatteryRule.hpp"

#include <algorithm>

namespace jarvis {

RuleResult BatteryRule::evaluate(const Task& task, const UserState& state) const {
    RuleResult result;
    if (!task.requiresLaptop()) {
        result.scoreContribution = 100.0;
        result.explanation = "Does not require a laptop; battery is not a constraint.";
        return result;
    }
    int battery = state.batteryPercent();
    if (battery >= 30) {
        result.scoreContribution = 100.0;
        result.explanation = "Laptop required; battery at " + std::to_string(battery) + "% is sufficient.";
        return result;
    }
    // Linear scale down to 0 at 0% battery, per PRD §17.
    result.scoreContribution = std::max(0.0, (battery / 30.0) * 100.0);
    result.passed = false;
    if (battery < 10) {
        result.severity = ConflictSeverity::CRITICAL;
        result.explanation = "Laptop required and battery is critically low (" +
            std::to_string(battery) + "%).";
    } else {
        result.severity = ConflictSeverity::MEDIUM;
        result.explanation = "Laptop required and battery is low (" + std::to_string(battery) + "%).";
    }
    return result;
}

} // namespace jarvis
