#include "TestFramework.hpp"

#include "core/Task.hpp"
#include "core/UserState.hpp"
#include "engine/ConflictDetector.hpp"

using namespace jarvis;

// T12
JARVIS_TEST(ConflictDetector_DurationExceedsAvailable_HighSeverityTimeConflict) {
    Task t(1, "T", "", TaskCategory::ACADEMIC, Priority::MEDIUM, 50, std::nullopt, 90, 10,
           EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING, std::chrono::system_clock::now(), std::nullopt);
    UserState state(50, 50, 45, 100, std::chrono::system_clock::now());

    ConflictDetector detector;
    auto conflicts = detector.detectTaskConflicts(t, state);
    bool found = false;
    for (auto& c : conflicts) {
        if (c.type == ConflictType::INSUFFICIENT_TIME) found = true;
    }
    ASSERT_TRUE(found);
}

JARVIS_TEST(ConflictDetector_HardBlock_DurationOver3x_IsBlocked) {
    Task t(1, "T", "", TaskCategory::ACADEMIC, Priority::MEDIUM, 50, std::nullopt, 200, 10,
           EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING, std::chrono::system_clock::now(), std::nullopt);
    std::vector<Task> all{t};
    UserState state(50, 50, 45, 100, std::chrono::system_clock::now()); // 200 > 3*45=135

    ConflictDetector detector;
    ASSERT_TRUE(detector.isHardBlocked(t, all, state));
}

JARVIS_TEST(ConflictDetector_ZeroAvailableTime_BlocksPositiveDurationTask) {
    Task t(1, "T", "", TaskCategory::ACADEMIC, Priority::MEDIUM, 50, std::nullopt, 10, 10,
           EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING, std::chrono::system_clock::now(), std::nullopt);
    std::vector<Task> all{t};
    UserState state(50, 50, 0, 100, std::chrono::system_clock::now());

    ConflictDetector detector;
    ASSERT_TRUE(detector.isHardBlocked(t, all, state));
}
