#include "TestFramework.hpp"

#include "core/Exceptions.hpp"
#include "core/Task.hpp"

using namespace jarvis;

namespace {
Task makeValidTask(int id = 1) {
    return Task(id, "Sample", "", TaskCategory::ACADEMIC, Priority::MEDIUM, 50, std::nullopt,
                30, 20, EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING,
                std::chrono::system_clock::now(), std::nullopt);
}
} // namespace

// T01
JARVIS_TEST(TaskCtor_NegativeDuration_Throws) {
    ASSERT_THROWS(
        Task(1, "Title", "", TaskCategory::ACADEMIC, Priority::LOW, 0, std::nullopt, -5, 0,
             EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING, std::chrono::system_clock::now(), std::nullopt),
        InvalidTaskException);
}

// T02
JARVIS_TEST(TaskCtor_EmptyTitle_Throws) {
    ASSERT_THROWS(
        Task(1, "", "", TaskCategory::ACADEMIC, Priority::LOW, 0, std::nullopt, 10, 0,
             EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING, std::chrono::system_clock::now(), std::nullopt),
        InvalidTaskException);
}

JARVIS_TEST(Task_MarkCompleted_SetsStatusAndTimestamp) {
    Task t = makeValidTask();
    auto now = std::chrono::system_clock::now();
    t.markCompleted(now);
    ASSERT_TRUE(t.status() == TaskStatus::COMPLETED);
    ASSERT_TRUE(t.completedAt().has_value());
}

JARVIS_TEST(Task_Reopen_ClearsCompletedAt) {
    Task t = makeValidTask();
    t.markCompleted(std::chrono::system_clock::now());
    t.reopen();
    ASSERT_TRUE(t.status() == TaskStatus::PENDING);
    ASSERT_TRUE(!t.completedAt().has_value());
}

JARVIS_TEST(Task_EqualityIsByIdOnly) {
    Task a = makeValidTask(5);
    Task b(5, "Different Title", "", TaskCategory::WORK, Priority::HIGH, 10, std::nullopt, 15, 5,
           EnergyLevel::HIGH, true, {}, {}, TaskStatus::PENDING, std::chrono::system_clock::now(), std::nullopt);
    ASSERT_TRUE(a == b);
}
