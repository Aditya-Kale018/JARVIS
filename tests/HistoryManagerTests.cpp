#include "TestFramework.hpp"

#include <cstdio>

#include "persistence/FileManager.hpp"
#include "persistence/HistoryManager.hpp"

using namespace jarvis;

namespace {
const char* kHistoryPath = "test_history.csv";
} // namespace

// T20
JARVIS_TEST(HistoryManager_RecordAndReload_PreservesFields) {
    FileManager fm;
    HistoryEntry entry;
    entry.timestamp = std::chrono::system_clock::now();
    entry.taskId = 7;
    entry.taskTitle = "Finish Report";
    entry.score = 82.0;
    entry.risk = "HIGH";
    entry.strategyUsed = "Balanced";

    fm.appendHistory(kHistoryPath, entry);
    std::vector<HistoryEntry> loaded = fm.loadHistory(kHistoryPath);

    ASSERT_EQ(loaded.size(), 1u);
    ASSERT_EQ(loaded[0].taskId, 7);
    ASSERT_EQ(loaded[0].taskTitle, "Finish Report");
    ASSERT_EQ(loaded[0].risk, "HIGH");
    ASSERT_EQ(loaded[0].strategyUsed, "Balanced");

    std::remove(kHistoryPath);
}

JARVIS_TEST(HistoryManager_List_ReflectsRecordedEntries) {
    HistoryManager manager;
    HistoryEntry e;
    e.taskId = 1;
    e.taskTitle = "X";
    manager.record(e);
    ASSERT_EQ(manager.list().size(), 1u);
}
