#pragma once

#include <vector>

#include "engine/Rule.hpp"

namespace jarvis {

// Pure blocker (PRD §19): the only scoring rule that can set blocking=true.
// Needs the full task list to check whether prerequisite ids are complete,
// so evaluate() takes it via a constructor-injected reference rather than
// widening the Rule interface for every rule.
class DependencyRule : public Rule {
public:
    explicit DependencyRule(const std::vector<Task>& allTasks) : allTasks_(allTasks) {}

    RuleResult evaluate(const Task& task, const UserState& state) const override;
    double weight() const override { return 0.0; } // blocking-only, not part of §17 weighted sum
    std::string name() const override { return "DependencyRule"; }

private:
    const std::vector<Task>& allTasks_;
};

} // namespace jarvis
