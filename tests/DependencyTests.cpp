#include "TestFramework.hpp"

#include "core/Task.hpp"
#include "core/UserState.hpp"
#include "engine/DependencyRule.hpp"

using namespace jarvis;

namespace {
Task makeTask(int id, TaskStatus status, std::vector<int> deps = {}) {
    return Task(id, "T" + std::to_string(id), "", TaskCategory::ACADEMIC, Priority::MEDIUM, 50,
                std::nullopt, 30, 10, EnergyLevel::LOW, false, {}, std::move(deps), status,
                std::chrono::system_clock::now(), std::nullopt);
}
} // namespace

// T10
JARVIS_TEST(DependencyRule_IncompleteDependency_Blocking) {
    std::vector<Task> all;
    all.push_back(makeTask(1, TaskStatus::PENDING));
    all.push_back(makeTask(2, TaskStatus::PENDING, {1}));
    UserState state(50, 50, 100, 100, std::chrono::system_clock::now());
    DependencyRule rule(all);
    RuleResult r = rule.evaluate(all[1], state);
    ASSERT_TRUE(r.blocking);
}

// T11
JARVIS_TEST(DependencyRule_CircularDependency_Blocking) {
    std::vector<Task> all;
    all.push_back(makeTask(1, TaskStatus::PENDING, {2}));
    all.push_back(makeTask(2, TaskStatus::PENDING, {1}));
    UserState state(50, 50, 100, 100, std::chrono::system_clock::now());
    DependencyRule rule(all);
    RuleResult r = rule.evaluate(all[0], state);
    ASSERT_TRUE(r.blocking);
}

JARVIS_TEST(DependencyRule_CompletedDependency_NotBlocking) {
    std::vector<Task> all;
    all.push_back(makeTask(1, TaskStatus::COMPLETED));
    all.push_back(makeTask(2, TaskStatus::PENDING, {1}));
    UserState state(50, 50, 100, 100, std::chrono::system_clock::now());
    DependencyRule rule(all);
    RuleResult r = rule.evaluate(all[1], state);
    ASSERT_TRUE(!r.blocking);
}
