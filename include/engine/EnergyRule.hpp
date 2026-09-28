#pragma once

#include "engine/Rule.hpp"

namespace jarvis {

// Energy-compatibility scoring, folding in the stress-vs-difficulty penalty
// that the PRD explicitly asks to fold into this rule rather than a separate
// StressRule class, to avoid rule sprawl (PRD §19).
class EnergyRule : public Rule {
public:
    RuleResult evaluate(const Task& task, const UserState& state) const override;
    double weight() const override { return 0.15; }
    std::string name() const override { return "EnergyRule"; }
};

} // namespace jarvis
