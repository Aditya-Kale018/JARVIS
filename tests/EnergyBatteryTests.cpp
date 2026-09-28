#include "TestFramework.hpp"

#include "core/Task.hpp"
#include "core/UserState.hpp"
#include "engine/BatteryRule.hpp"
#include "engine/EnergyRule.hpp"

using namespace jarvis;

namespace {
Task makeTask(EnergyLevel required, bool requiresLaptop) {
    return Task(1, "T", "", TaskCategory::ACADEMIC, Priority::MEDIUM, 50, std::nullopt, 30, 10,
                required, requiresLaptop, {}, {}, TaskStatus::PENDING,
                std::chrono::system_clock::now(), std::nullopt);
}
} // namespace

// T07
JARVIS_TEST(EnergyRule_RequiredHigh_CurrentLow_LargePenalty) {
    UserState state(10, 0, 100, 100, std::chrono::system_clock::now()); // energy=10 -> LOW tier
    Task t = makeTask(EnergyLevel::HIGH, false);
    EnergyRule rule;
    RuleResult r = rule.evaluate(t, state);
    ASSERT_TRUE(r.scoreContribution <= 40.0); // gap of 2 tiers => 100 - 66 = 34
    ASSERT_TRUE(!r.passed);
}

// T08
JARVIS_TEST(BatteryRule_RequiresLaptop_BatteryZero_ScoreZeroAndConflict) {
    UserState state(50, 50, 100, 0, std::chrono::system_clock::now());
    Task t = makeTask(EnergyLevel::LOW, true);
    BatteryRule rule;
    RuleResult r = rule.evaluate(t, state);
    ASSERT_EQ(r.scoreContribution, 0.0);
    ASSERT_TRUE(!r.passed);
    ASSERT_TRUE(r.severity == ConflictSeverity::CRITICAL);
}

// T09
JARVIS_TEST(BatteryRule_NoLaptopNeeded_BatteryZero_Unaffected) {
    UserState state(50, 50, 100, 0, std::chrono::system_clock::now());
    Task t = makeTask(EnergyLevel::LOW, false);
    BatteryRule rule;
    RuleResult r = rule.evaluate(t, state);
    ASSERT_EQ(r.scoreContribution, 100.0);
    ASSERT_TRUE(r.passed);
}
