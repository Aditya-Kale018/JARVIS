#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Task.hpp"
#include "UserState.hpp"

namespace jarvis {

struct RuleResult {
    double scoreContribution = 0.0; // 0 - 100
    bool passed = true;
    bool blocking = false;          // If true, task is ineligible right now
    std::string explanation;
};

// Abstract Base Class (Abstraction)
class Rule {
public:
    virtual ~Rule() = default;
    virtual RuleResult evaluate(const Task& task, const UserState& state) const = 0;
    virtual std::string name() const = 0;
    virtual double defaultWeight() const = 0;
};

class DeadlineRule : public Rule {
public:
    RuleResult evaluate(const Task& task, const UserState& state) const override;
    std::string name() const override { return "Deadline Urgency"; }
    double defaultWeight() const override { return 0.25; }
    static double computeUrgency(const Task& task, const UserState& state, bool* overdue = nullptr);
};

class PriorityRule : public Rule {
public:
    RuleResult evaluate(const Task& task, const UserState& state) const override;
    std::string name() const override { return "Priority Level"; }
    double defaultWeight() const override { return 0.15; }
};

class EnergyRule : public Rule {
public:
    RuleResult evaluate(const Task& task, const UserState& state) const override;
    std::string name() const override { return "Energy Match"; }
    double defaultWeight() const override { return 0.20; }
};

class TimeRule : public Rule {
public:
    RuleResult evaluate(const Task& task, const UserState& state) const override;
    std::string name() const override { return "Time Feasibility"; }
    double defaultWeight() const override { return 0.15; }
};

class BatteryRule : public Rule {
public:
    RuleResult evaluate(const Task& task, const UserState& state) const override;
    std::string name() const override { return "Device Battery"; }
    double defaultWeight() const override { return 0.10; }
};

class EmergencyRule : public Rule {
public:
    RuleResult evaluate(const Task& task, const UserState& state) const override;
    std::string name() const override { return "Emergency Factor"; }
    double defaultWeight() const override { return 0.15; }
};

class DependencyRule : public Rule {
public:
    explicit DependencyRule(const std::vector<Task>& allTasks);
    RuleResult evaluate(const Task& task, const UserState& state) const override;
    std::string name() const override { return "Prerequisites"; }
    double defaultWeight() const override { return 0.0; } // Gating rule (blocking)

private:
    const std::vector<Task>& allTasks_;
    static bool hasCycle(const std::vector<Task>& tasks, int startId);
};

} // namespace jarvis
