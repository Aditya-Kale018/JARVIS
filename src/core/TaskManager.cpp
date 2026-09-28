#include "core/TaskManager.hpp"

#include <algorithm>

namespace jarvis {

Task& TaskManager::addTask(Task&& task) {
    tasks_.push_back(std::move(task));
    idIndex_[tasks_.back().id()] = tasks_.size() - 1;
    if (tasks_.back().id() >= nextId_) {
        nextId_ = tasks_.back().id() + 1;
    }
    return tasks_.back();
}

bool TaskManager::deleteTask(int id) {
    auto it = idIndex_.find(id);
    if (it == idIndex_.end()) return false;
    tasks_.erase(tasks_.begin() + static_cast<long>(it->second));
    rebuildIndex();
    return true;
}

Task* TaskManager::findById(int id) {
    auto it = idIndex_.find(id);
    if (it == idIndex_.end()) return nullptr;
    return &tasks_[it->second];
}

const Task* TaskManager::findById(int id) const {
    auto it = idIndex_.find(id);
    if (it == idIndex_.end()) return nullptr;
    return &tasks_[it->second];
}

std::vector<Task*> TaskManager::findByTitle(const std::string& titleSubstring) {
    std::vector<Task*> results;
    for (auto& task : tasks_) {
        if (task.title().find(titleSubstring) != std::string::npos) {
            results.push_back(&task);
        }
    }
    return results;
}

bool TaskManager::markComplete(int id, TimePoint when) {
    Task* task = findById(id);
    if (!task) return false;
    task->markCompleted(when);
    return true;
}

bool TaskManager::reopen(int id) {
    Task* task = findById(id);
    if (!task) return false;
    task->reopen();
    return true;
}

std::vector<Task*> TaskManager::all() {
    std::vector<Task*> result;
    result.reserve(tasks_.size());
    for (auto& task : tasks_) result.push_back(&task);
    return result;
}

std::vector<const Task*> TaskManager::all() const {
    std::vector<const Task*> result;
    result.reserve(tasks_.size());
    for (auto& task : tasks_) result.push_back(&task);
    return result;
}

std::vector<const Task*> TaskManager::filterByCategory(TaskCategory category) const {
    std::vector<const Task*> result;
    for (auto& task : tasks_) {
        if (task.category() == category) result.push_back(&task);
    }
    return result;
}

std::vector<const Task*> TaskManager::filterByStatus(TaskStatus status) const {
    std::vector<const Task*> result;
    for (auto& task : tasks_) {
        if (task.status() == status) result.push_back(&task);
    }
    return result;
}

std::vector<const Task*> TaskManager::pending() const {
    return filterByStatus(TaskStatus::PENDING);
}

std::vector<const Task*> TaskManager::sortedBy(SortKey key) const {
    std::vector<const Task*> result = all();
    if (key == SortKey::DEADLINE) {
        std::stable_sort(result.begin(), result.end(), [](const Task* a, const Task* b) {
            bool aHas = a->deadline().has_value();
            bool bHas = b->deadline().has_value();
            if (aHas != bHas) return aHas; // tasks with a deadline sort first
            if (aHas && bHas) return *a->deadline() < *b->deadline();
            return a->id() < b->id();
        });
    } else { // PRIORITY
        std::stable_sort(result.begin(), result.end(), [](const Task* a, const Task* b) {
            if (a->priority() != b->priority()) {
                return static_cast<int>(a->priority()) > static_cast<int>(b->priority());
            }
            return a->id() < b->id();
        });
    }
    return result;
}

void TaskManager::replaceAll(std::vector<Task> tasks, int nextId) {
    tasks_ = std::move(tasks);
    nextId_ = nextId;
    rebuildIndex();
}

void TaskManager::rebuildIndex() {
    idIndex_.clear();
    for (std::size_t i = 0; i < tasks_.size(); ++i) {
        idIndex_[tasks_[i].id()] = i;
    }
}

} // namespace jarvis
