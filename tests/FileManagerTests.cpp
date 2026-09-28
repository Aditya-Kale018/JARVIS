#include "TestFramework.hpp"

#include <cstdio>
#include <fstream>

#include "core/Task.hpp"
#include "persistence/FileManager.hpp"

using namespace jarvis;

namespace {
const char* kTasksPath = "test_tasks.csv";
} // namespace

// T17
JARVIS_TEST(FileManager_RoundTrip_SaveLoadTasks) {
    std::vector<Task> tasks;
    tasks.push_back(Task(1, "Task One", "desc, with, commas", TaskCategory::ACADEMIC, Priority::HIGH,
                          80, std::chrono::system_clock::now() + std::chrono::hours(24), 90, 40,
                          EnergyLevel::MEDIUM, true, {"laptop", "quiet"}, {}, TaskStatus::PENDING,
                          std::chrono::system_clock::now(), std::nullopt));
    tasks.push_back(Task(2, "Task Two", "", TaskCategory::PERSONAL, Priority::LOW, 20, std::nullopt,
                          15, 5, EnergyLevel::LOW, false, {}, {1}, TaskStatus::PENDING,
                          std::chrono::system_clock::now(), std::nullopt));

    FileManager fm;
    fm.saveTasks(kTasksPath, tasks);
    std::vector<Task> loaded = fm.loadTasks(kTasksPath, 1);

    ASSERT_EQ(loaded.size(), tasks.size());
    ASSERT_EQ(loaded[0].title(), tasks[0].title());
    ASSERT_EQ(loaded[0].description(), tasks[0].description());
    ASSERT_EQ(loaded[1].dependsOn().size(), 1u);
    ASSERT_EQ(loaded[1].dependsOn()[0], 1);

    std::remove(kTasksPath);
}

// T18
JARVIS_TEST(FileManager_CorruptedRows_AreSkippedAndCounted) {
    {
        std::ofstream out(kTasksPath, std::ios::trunc);
        out << "id,title,description,category,priority,importance,deadline,durationMin,difficulty,"
               "energyReq,requiresLaptop,resources,dependsOn,status,createdAt,completedAt\n";
        out << "1,Good Task,,ACADEMIC,HIGH,80,,30,10,LOW,0,,,PENDING,1700000000,\n";
        out << "not,enough,fields\n"; // corrupted: wrong field count
        out << "2,Bad Duration,,ACADEMIC,HIGH,80,,-5,10,LOW,0,,,PENDING,1700000000,\n"; // invalid duration
    }

    FileManager fm;
    int skipped = 0;
    std::vector<Task> loaded = fm.loadTasks(kTasksPath, 1, &skipped);
    ASSERT_EQ(loaded.size(), 1u);
    ASSERT_EQ(skipped, 2);

    std::remove(kTasksPath);
}

JARVIS_TEST(FileManager_MissingFile_ReturnsEmptyDataset) {
    FileManager fm;
    std::vector<Task> loaded = fm.loadTasks("definitely_missing_file.csv", 1);
    ASSERT_TRUE(loaded.empty());
}
