#pragma once

#include <string>
#include <vector>

#include "Task.hpp"

namespace jarvis {

struct HistoryRecord {
    std::string timestamp;
    int taskId;
    std::string title;
    double score;
    std::string risk;
};

class Storage {
public:
    explicit Storage(std::string dataDir = "data");

    // Task collection management
    const std::vector<Task>& tasks() const { return tasks_; }
    std::vector<Task>& mutableTasks() { return tasks_; }

    void addTask(Task task);
    bool updateTask(int id, Task updated);
    bool deleteTask(int id);
    bool toggleComplete(int id);
    const Task* findById(int id) const;
    Task* findByIdMutable(int id);
    std::vector<const Task*> searchByKeyword(const std::string& query) const;

    int nextId() const { return nextId_; }

    // Disk persistence
    void load();
    void save() const;
    void appendHistory(const HistoryRecord& record) const;
    std::vector<HistoryRecord> loadHistory() const;

private:
    std::string dataDir_;
    std::string tasksPath_;
    std::string historyPath_;
    std::vector<Task> tasks_;
    int nextId_ = 1;

    void ensureDirectory() const;
};

} // namespace jarvis
