#pragma once

#include "engine/Rule.hpp"

namespace jarvis {

// Soft feasibility signal (PRD §17): 100 if duration <= available, else a
// linear penalty. The hard "truly impossible" cutoff (duration > 3x
// available) is handled separately as an eligibility check (PRD §21), not
// here.
class TimeCompatibilityRule : public Rule {
public:
    RuleResult evaluate(const Task& task, const UserState& state) const override;
    double weight() const override { return 0.15; }
    std::string name() const override { return "TimeCompatibilityRule"; }
};

} // namespace jarvis
