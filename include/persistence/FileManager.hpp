#pragma once

#include <string>
#include <vector>

#include "core/Task.hpp"
#include "core/UserState.hpp"
#include "persistence/HistoryEntry.hpp"
#include "persistence/Settings.hpp"

namespace jarvis {

// Local persistence only (PRD §31-33). Does I/O + row parsing exclusively —
// never business rules, keeping SRP clean against TaskManager's validation.
class FileManager {
public:
    // `skippedRows`, if non-null, receives the count of corrupted rows that
    // were defensively skipped (PRD §32 "Skipped N corrupted task record(s)").
    std::vector<Task> loadTasks(const std::string& path, int nextIdHint, int* skippedRows = nullptr) const;
    void saveTasks(const std::string& path, const std::vector<Task>& tasks) const;

    UserState loadUserState(const std::string& path) const;
    void saveUserState(const std::string& path, const UserState& state) const;

    std::vector<HistoryEntry> loadHistory(const std::string& path) const;
    void appendHistory(const std::string& path, const HistoryEntry& entry) const;

    Settings loadSettings(const std::string& path) const;
    void saveSettings(const std::string& path, const Settings& settings) const;

    void ensureDataDirectory(const std::string& dataDir) const;
};

} // namespace jarvis
