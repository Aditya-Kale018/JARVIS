#pragma once

#include "core/Task.hpp"
#include "core/UserState.hpp"
#include "engine/RuleResult.hpp"

namespace jarvis {

// Abstract scoring contract (PRD §19). Each concrete rule overrides
// evaluate() with genuinely distinct algorithmic behaviour — a textbook case
// for runtime polymorphism (the "Inheritance is justified here" example from
// PRD §12).
class Rule {
public:
    virtual RuleResult evaluate(const Task& task, const UserState& state) const = 0;
    // The rule's own default (BalancedStrategy) weight from PRD §17. The
    // DecisionEngine's aggregation actually uses the active DecisionStrategy's
    // weight profile, matched to rules by their fixed construction order.
    virtual double weight() const = 0;
    virtual std::string name() const = 0;
    virtual ~Rule() = default;
};

} // namespace jarvis
