#pragma once

#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/Task.hpp"
#include "core/TaskStatus.hpp"

namespace jarvis {

enum class SortKey { DEADLINE, PRIORITY };

// Owns all Task objects by value (composition, PRD §26/§28): task lifetime
// is bound to the manager. Provides CRUD + query operations (PRD §11).
class TaskManager {
public:
    TaskManager() = default;

    // Adds a task, taking ownership via move (PRD §28 move-semantics example).
    Task& addTask(Task&& task);

    bool deleteTask(int id);
    Task* findById(int id);
    const Task* findById(int id) const;

    // Overload set demonstrating function overloading (PRD §28/§36).
    std::vector<Task*> findByTitle(const std::string& titleSubstring);

    bool markComplete(int id, TimePoint when);
    bool reopen(int id);

    std::vector<Task*> all();
    std::vector<const Task*> all() const;

    std::vector<const Task*> filterByCategory(TaskCategory category) const;
    std::vector<const Task*> filterByStatus(TaskStatus status) const;
    std::vector<const Task*> pending() const;

    std::vector<const Task*> sortedBy(SortKey key) const;

    // Direct access to the underlying storage, needed by DecisionEngine
    // (which requires a contiguous vector<Task> for dependency lookups).
    const std::vector<Task>& raw() const { return tasks_; }

    int nextId() const { return nextId_; }
    void setNextId(int value) { nextId_ = value; }
    std::size_t size() const { return tasks_.size(); }

    void replaceAll(std::vector<Task> tasks, int nextId);

private:
    void rebuildIndex();

    std::vector<Task> tasks_;
    std::unordered_map<int, std::size_t> idIndex_;
    int nextId_ = 1;
};

} // namespace jarvis
