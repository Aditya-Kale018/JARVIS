#include "TestFramework.hpp"

#include "core/TaskManager.hpp"

using namespace jarvis;

namespace {
Task makeTask(int id, std::string title = "T") {
    return Task(id, std::move(title), "", TaskCategory::ACADEMIC, Priority::MEDIUM, 50, std::nullopt,
                30, 10, EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING,
                std::chrono::system_clock::now(), std::nullopt);
}
} // namespace

JARVIS_TEST(TaskManager_AddFindDelete_RoundTrips) {
    TaskManager manager;
    manager.addTask(makeTask(manager.nextId(), "Alpha"));
    manager.addTask(makeTask(manager.nextId(), "Beta"));
    ASSERT_EQ(manager.size(), 2u);

    Task* found = manager.findById(2);
    ASSERT_TRUE(found != nullptr);
    ASSERT_EQ(found->title(), "Beta");

    ASSERT_TRUE(manager.deleteTask(1));
    ASSERT_EQ(manager.size(), 1u);
    ASSERT_TRUE(manager.findById(1) == nullptr);
}

JARVIS_TEST(TaskManager_DuplicateIdsImpossible_AutoIncrementCounter) {
    TaskManager manager;
    int id1 = manager.nextId();
    manager.addTask(makeTask(id1));
    int id2 = manager.nextId();
    ASSERT_TRUE(id2 != id1);
}

JARVIS_TEST(TaskManager_FindByTitle_SubstringMatch) {
    TaskManager manager;
    manager.addTask(makeTask(manager.nextId(), "Complete OOP Project"));
    manager.addTask(makeTask(manager.nextId(), "Buy groceries"));
    auto matches = manager.findByTitle("OOP");
    ASSERT_EQ(matches.size(), 1u);
}

JARVIS_TEST(TaskManager_MarkCompleteAndReopen) {
    TaskManager manager;
    manager.addTask(makeTask(manager.nextId()));
    ASSERT_TRUE(manager.markComplete(1, std::chrono::system_clock::now()));
    ASSERT_TRUE(manager.findById(1)->status() == TaskStatus::COMPLETED);
    ASSERT_TRUE(manager.reopen(1));
    ASSERT_TRUE(manager.findById(1)->status() == TaskStatus::PENDING);
}
