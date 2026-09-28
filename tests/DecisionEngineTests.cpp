#include "TestFramework.hpp"

#include "core/Task.hpp"
#include "core/UserState.hpp"
#include "engine/DecisionEngine.hpp"

using namespace jarvis;

// T13: two tasks with equal final score -> tie-break by earlier deadline.
JARVIS_TEST(DecisionEngine_TieBreak_EarlierDeadlineWins) {
    UserState state(80, 10, 200, 100, std::chrono::system_clock::now());
    auto deadlineA = state.currentTime() + std::chrono::hours(24 * 5); // 3-7 days => urgency 55
    auto deadlineB = state.currentTime() + std::chrono::hours(24 * 5);

    Task a(1, "A", "", TaskCategory::ACADEMIC, Priority::MEDIUM, 50, deadlineA, 30, 10,
           EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING, std::chrono::system_clock::now(), std::nullopt);
    Task b(2, "B", "", TaskCategory::ACADEMIC, Priority::MEDIUM, 50, deadlineB, 30, 10,
           EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING, std::chrono::system_clock::now(), std::nullopt);
    std::vector<Task> tasks{a, b};

    DecisionEngine engine;
    DecisionResult result = engine.evaluate(tasks, state);
    ASSERT_TRUE(result.rankedEligible.size() == 2);
    // Equal scores expected; tie-break falls through to lower id (task A).
    ASSERT_EQ(result.recommendation.taskId, 1);
}

// T14
JARVIS_TEST(DecisionEngine_AllTasksHardBlocked_NoRecommendation) {
    UserState state(50, 50, 10, 100, std::chrono::system_clock::now());
    Task t(1, "T", "", TaskCategory::ACADEMIC, Priority::MEDIUM, 50, std::nullopt, 1000, 10,
           EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING, std::chrono::system_clock::now(), std::nullopt);
    std::vector<Task> tasks{t};

    DecisionEngine engine;
    DecisionResult result = engine.evaluate(tasks, state);
    ASSERT_TRUE(!result.recommendation.hasRecommendation);
    ASSERT_TRUE(result.rankedEligible.empty());
}

JARVIS_TEST(DecisionEngine_EmergencyTask_DominatesRanking) {
    UserState state(50, 50, 200, 100, std::chrono::system_clock::now());
    Task normal(1, "Normal", "", TaskCategory::PERSONAL, Priority::LOW, 10, std::nullopt, 20, 10,
                EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING, std::chrono::system_clock::now(), std::nullopt);
    Task emergency(2, "Fire", "", TaskCategory::EMERGENCY, Priority::LOW, 10, std::nullopt, 20, 10,
                   EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING, std::chrono::system_clock::now(), std::nullopt);
    std::vector<Task> tasks{normal, emergency};

    DecisionEngine engine;
    DecisionResult result = engine.evaluate(tasks, state);
    ASSERT_EQ(result.recommendation.taskId, 2);
}
