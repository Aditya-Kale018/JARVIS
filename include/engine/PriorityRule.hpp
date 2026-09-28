#pragma once

#include "engine/Rule.hpp"

namespace jarvis {

class PriorityRule : public Rule {
public:
    RuleResult evaluate(const Task& task, const UserState& state) const override;
    double weight() const override { return 0.15; }
    std::string name() const override { return "PriorityRule"; }
};

} // namespace jarvis
