#include "TestFramework.hpp"

#include "core/Task.hpp"
#include "core/UserState.hpp"
#include "engine/WorkloadStatus.hpp"

using namespace jarvis;

// T16 (per PRD §14's threshold table: 151-250% of available time -> OVERLOADED;
// 620/300 = ~207%, safely inside that band without also crossing the >250%
// CRITICAL boundary the table separately defines).
JARVIS_TEST(WorkloadAnalyzer_Pending620Available300_Overloaded) {
    UserState state(50, 50, 300, 100, std::chrono::system_clock::now());
    Task a(1, "A", "", TaskCategory::ACADEMIC, Priority::HIGH, 50, std::nullopt, 620, 10,
           EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING, std::chrono::system_clock::now(), std::nullopt);
    std::vector<const Task*> pending{&a};

    WorkloadReport report = analyzeWorkload(pending, state);
    ASSERT_TRUE(report.status == WorkloadStatus::OVERLOADED);
}

JARVIS_TEST(WorkloadAnalyzer_NoPendingWork_Light) {
    UserState state(50, 50, 240, 100, std::chrono::system_clock::now());
    std::vector<const Task*> pending;
    WorkloadReport report = analyzeWorkload(pending, state);
    ASSERT_TRUE(report.status == WorkloadStatus::LIGHT);
}
