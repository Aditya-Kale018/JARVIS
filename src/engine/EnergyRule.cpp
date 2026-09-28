#include "engine/EnergyRule.hpp"

#include <algorithm>

namespace jarvis {

namespace {
int tierIndex(EnergyLevel level) {
    switch (level) {
        case EnergyLevel::LOW: return 0;
        case EnergyLevel::MEDIUM: return 1;
        case EnergyLevel::HIGH: return 2;
    }
    return 0;
}
} // namespace

RuleResult EnergyRule::evaluate(const Task& task, const UserState& state) const {
    RuleResult result;
    EnergyLevel currentTier = energyTierFromValue(state.energy());
    int gap = tierIndex(task.energyRequired()) - tierIndex(currentTier);
    double score = 100.0;
    if (gap > 0) {
        score -= 33.0 * gap;
    }

    // Stress-vs-difficulty penalty, folded in per PRD §19 to avoid a
    // separate StressRule class.
    double stressPenalty = (state.stress() / 100.0) * (task.difficulty() / 100.0) * 30.0;
    score -= stressPenalty;
    score = std::max(0.0, std::min(100.0, score));

    result.scoreContribution = score;
    if (gap > 0) {
        result.passed = false;
        result.severity = gap >= 2 ? ConflictSeverity::HIGH : ConflictSeverity::MEDIUM;
        result.explanation = "Requires " + toString(task.energyRequired()) +
            " energy but current energy is only " + toString(currentTier) + ".";
    } else if (stressPenalty > 10.0) {
        result.passed = false;
        result.severity = ConflictSeverity::LOW;
        result.explanation = "High stress makes this difficult task riskier right now.";
    } else {
        result.explanation = "Energy requirement (" + toString(task.energyRequired()) +
            ") is comfortably met.";
    }
    return result;
}

} // namespace jarvis
