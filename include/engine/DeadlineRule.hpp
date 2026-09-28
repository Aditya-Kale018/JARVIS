#pragma once

#include "engine/Rule.hpp"

namespace jarvis {

// Piecewise deadline-urgency scoring, per PRD §18. Piecewise rules were
// chosen over a continuous formula for viva-explainability and exact-value
// unit testing.
class DeadlineRule : public Rule {
public:
    RuleResult evaluate(const Task& task, const UserState& state) const override;
    double weight() const override { return 0.25; }
    std::string name() const override { return "DeadlineRule"; }

    // Exposed so RiskAnalysis (PRD §22) can reuse the same sub-score without
    // duplicating the piecewise table.
    static double urgencySubScore(const Task& task, const UserState& state, bool* isOverdue = nullptr);
};

} // namespace jarvis
