#include "TestFramework.hpp"

#include "core/Task.hpp"
#include "core/UserState.hpp"
#include "engine/DeadlineRule.hpp"

using namespace jarvis;

namespace {
UserState nowState() {
    return UserState(50, 50, 100, 100, std::chrono::system_clock::now());
}

Task withDeadline(std::optional<TimePoint> deadline) {
    return Task(1, "T", "", TaskCategory::ACADEMIC, Priority::MEDIUM, 50, deadline, 30, 10,
                EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING, std::chrono::system_clock::now(), std::nullopt);
}
} // namespace

// T03
JARVIS_TEST(DeadlineRule_DueToday_Urgency95) {
    UserState state = nowState();
    Task t = withDeadline(state.currentTime() + std::chrono::hours(2));
    DeadlineRule rule;
    RuleResult r = rule.evaluate(t, state);
    ASSERT_EQ(r.scoreContribution, 95.0);
}

// T04
JARVIS_TEST(DeadlineRule_Due10Days_Urgency30) {
    UserState state = nowState();
    Task t = withDeadline(state.currentTime() + std::chrono::hours(24 * 10));
    DeadlineRule rule;
    RuleResult r = rule.evaluate(t, state);
    ASSERT_EQ(r.scoreContribution, 30.0);
}

// T05
JARVIS_TEST(DeadlineRule_NoDeadline_Urgency10) {
    UserState state = nowState();
    Task t = withDeadline(std::nullopt);
    DeadlineRule rule;
    RuleResult r = rule.evaluate(t, state);
    ASSERT_EQ(r.scoreContribution, 10.0);
}

// T06
JARVIS_TEST(DeadlineRule_Overdue_Urgency100AndBlockingFalseButFailed) {
    UserState state = nowState();
    Task t = withDeadline(state.currentTime() - std::chrono::hours(24));
    DeadlineRule rule;
    RuleResult r = rule.evaluate(t, state);
    ASSERT_EQ(r.scoreContribution, 100.0);
    ASSERT_TRUE(!r.passed);
}

JARVIS_TEST(DeadlineRule_Due1to3Days_Urgency80) {
    UserState state = nowState();
    Task t = withDeadline(state.currentTime() + std::chrono::hours(24 * 2));
    DeadlineRule rule;
    RuleResult r = rule.evaluate(t, state);
    ASSERT_EQ(r.scoreContribution, 80.0);
}

JARVIS_TEST(DeadlineRule_Due3to7Days_Urgency55) {
    UserState state = nowState();
    Task t = withDeadline(state.currentTime() + std::chrono::hours(24 * 5));
    DeadlineRule rule;
    RuleResult r = rule.evaluate(t, state);
    ASSERT_EQ(r.scoreContribution, 55.0);
}
