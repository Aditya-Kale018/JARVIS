#include "Storage.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace jarvis {

namespace {
long long timeToEpoch(TimePoint tp) {
    return std::chrono::duration_cast<std::chrono::seconds>(tp.time_since_epoch()).count();
}

TimePoint epochToTime(long long sec) {
    return TimePoint(std::chrono::seconds(sec));
}

std::string joinInts(const std::vector<int>& vec, char sep = ';') {
    std::string res;
    for (std::size_t i = 0; i < vec.size(); ++i) {
        if (i > 0) res += sep;
        res += std::to_string(vec[i]);
    }
    return res;
}

std::vector<int> splitInts(const std::string& str, char sep = ';') {
    std::vector<int> res;
    if (str.empty()) return res;
    std::stringstream ss(str);
    std::string token;
    while (std::getline(ss, token, sep)) {
        if (!token.empty()) {
            try { res.push_back(std::stoi(token)); } catch (...) {}
        }
    }
    return res;
}
} // namespace

Storage::Storage(std::string dataDir)
    : dataDir_(std::move(dataDir)),
      tasksPath_(dataDir_ + "/tasks.csv"),
      historyPath_(dataDir_ + "/history.csv") {
    ensureDirectory();
    load();
}

void Storage::ensureDirectory() const {
    std::filesystem::create_directories(dataDir_);
}

void Storage::addTask(Task task) {
    if (task.id() >= nextId_) nextId_ = task.id() + 1;
    tasks_.push_back(std::move(task));
    save();
}

bool Storage::updateTask(int id, Task updated) {
    for (auto& t : tasks_) {
        if (t.id() == id) {
            t = std::move(updated);
            save();
            return true;
        }
    }
    return false;
}

bool Storage::deleteTask(int id) {
    auto it = std::remove_if(tasks_.begin(), tasks_.end(), [id](const Task& t) { return t.id() == id; });
    if (it != tasks_.end()) {
        tasks_.erase(it, tasks_.end());
        save();
        return true;
    }
    return false;
}

bool Storage::toggleComplete(int id) {
    for (auto& t : tasks_) {
        if (t.id() == id) {
            if (t.status() == TaskStatus::COMPLETED) t.reopen();
            else t.markCompleted();
            save();
            return true;
        }
    }
    return false;
}

const Task* Storage::findById(int id) const {
    for (const auto& t : tasks_) {
        if (t.id() == id) return &t;
    }
    return nullptr;
}

Task* Storage::findByIdMutable(int id) {
    for (auto& t : tasks_) {
        if (t.id() == id) return &t;
    }
    return nullptr;
}

std::vector<const Task*> Storage::searchByKeyword(const std::string& query) const {
    std::vector<const Task*> results;
    std::string q = query;
    for (char& c : q) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    for (const auto& t : tasks_) {
        std::string title = t.title();
        for (char& c : title) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (title.find(q) != std::string::npos) {
            results.push_back(&t);
        }
    }
    return results;
}

void Storage::load() {
    tasks_.clear();
    std::ifstream in(tasksPath_);
    if (!in.is_open()) return;

    std::string line;
    bool isHeader = true;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        if (isHeader) { isHeader = false; continue; }

        std::stringstream ss(line);
        std::string idStr, title, catStr, priStr, durStr, dlStr, engStr, lapStr, depStr, stStr;

        if (std::getline(ss, idStr, ',') &&
            std::getline(ss, title, ',') &&
            std::getline(ss, catStr, ',') &&
            std::getline(ss, priStr, ',') &&
            std::getline(ss, durStr, ',') &&
            std::getline(ss, dlStr, ',') &&
            std::getline(ss, engStr, ',') &&
            std::getline(ss, lapStr, ',') &&
            std::getline(ss, depStr, ',') &&
            std::getline(ss, stStr, ',')) {
            try {
                int id = std::stoi(idStr);
                TaskCategory cat = categoryFromString(catStr);
                Priority pri = priorityFromString(priStr);
                int dur = std::stoi(durStr);
                std::optional<TimePoint> dl;
                if (!dlStr.empty()) dl = epochToTime(std::stoll(dlStr));
                EnergyLevel eng = energyFromString(engStr);
                bool laptop = (lapStr == "1" || lapStr == "true");
                std::vector<int> deps = splitInts(depStr, ';');
                TaskStatus st = statusFromString(stStr);

                tasks_.emplace_back(id, title, cat, pri, dur, dl, eng, laptop, deps, st);
                nextId_ = std::max(nextId_, id + 1);
            } catch (...) {}
        }
    }
}

void Storage::save() const {
    std::ofstream out(tasksPath_, std::ios::trunc);
    if (!out.is_open()) return;

    out << "id,title,category,priority,duration,deadline,energy,laptop,dependsOn,status\n";
    for (const auto& t : tasks_) {
        out << t.id() << ","
            << t.title() << ","
            << toString(t.category()) << ","
            << toString(t.priority()) << ","
            << t.duration() << ","
            << (t.deadline().has_value() ? std::to_string(timeToEpoch(*t.deadline())) : "") << ","
            << toString(t.energyRequired()) << ","
            << (t.requiresLaptop() ? "1" : "0") << ","
            << joinInts(t.dependsOn(), ';') << ","
            << toString(t.status()) << "\n";
    }
}

void Storage::appendHistory(const HistoryRecord& record) const {
    bool needsHeader = !std::filesystem::exists(historyPath_);
    std::ofstream out(historyPath_, std::ios::app);
    if (!out.is_open()) return;

    if (needsHeader) out << "timestamp,taskId,title,score,risk\n";
    out << record.timestamp << ","
        << record.taskId << ","
        << record.title << ","
        << record.score << ","
        << record.risk << "\n";
}

std::vector<HistoryRecord> Storage::loadHistory() const {
    std::vector<HistoryRecord> history;
    std::ifstream in(historyPath_);
    if (!in.is_open()) return history;

    std::string line;
    bool isHeader = true;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        if (isHeader) { isHeader = false; continue; }

        std::stringstream ss(line);
        std::string ts, idStr, title, scStr, risk;
        if (std::getline(ss, ts, ',') &&
            std::getline(ss, idStr, ',') &&
            std::getline(ss, title, ',') &&
            std::getline(ss, scStr, ',') &&
            std::getline(ss, risk, ',')) {
            try {
                history.push_back({ts, std::stoi(idStr), title, std::stod(scStr), risk});
            } catch (...) {}
        }
    }
    return history;
}

} // namespace jarvis
