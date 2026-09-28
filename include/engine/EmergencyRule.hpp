#pragma once

#include "engine/Rule.hpp"

namespace jarvis {

// +100 flat sub-score if category == EMERGENCY, else 0 (PRD §17's worked
// example computes the final score without weight-redistribution for
// non-emergency tasks, so that reproducible arithmetic is authoritative).
class EmergencyRule : public Rule {
public:
    RuleResult evaluate(const Task& task, const UserState& state) const override;
    double weight() const override { return 0.10; }
    std::string name() const override { return "EmergencyRule"; }
};

} // namespace jarvis
