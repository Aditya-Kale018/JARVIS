#pragma once

#include "engine/Rule.hpp"

namespace jarvis {

class ImportanceRule : public Rule {
public:
    RuleResult evaluate(const Task& task, const UserState& state) const override;
    double weight() const override { return 0.10; }
    std::string name() const override { return "ImportanceRule"; }
};

} // namespace jarvis
