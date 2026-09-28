#include <iostream>
#include <vector>
#include <string>
#include <sstream>
#include <fstream>
#include <optional>
#include <memory>
#include <algorithm>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <set>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <functional>
#include <cmath>
#include <filesystem>
#include <stdexcept>
#include <cctype>

namespace jarvis {

using TimePoint = std::chrono::system_clock::time_point;

// ============================================================================
// 1. Enums and Exception Classes
// ============================================================================

enum class EnergyLevel { LOW, MEDIUM, HIGH };
enum class Priority { LOW, MEDIUM, HIGH };
enum class TaskCategory { ACADEMIC, PERSONAL, WORK, EMERGENCY };
enum class TaskStatus { PENDING, COMPLETED, BLOCKED };
enum class ConflictSeverity { INFO = 0, LOW = 1, MEDIUM = 2, HIGH = 3, CRITICAL = 4 };
enum class ConflictType {
    INSUFFICIENT_TIME,
    DEADLINE_PASSED,
    TIME_BEFORE_DEADLINE,
    ENERGY_EXCEEDED,
    CRITICAL_BATTERY,
    INCOMPLETE_DEPENDENCY,
    CIRCULAR_DEPENDENCY,
    HIGH_PRIORITY_CONTENTION,
    WORKLOAD_EXCEEDS_TIME
};
enum class RiskLevel { LOW, MODERATE, ELEVATED, HIGH, CRITICAL };
enum class WorkloadStatus { LIGHT, NORMAL, HEAVY, OVERLOADED, CRITICAL };
enum class SortKey { DEADLINE, PRIORITY };
enum class HypotheticalType { CHANGE_STATE, DELAY_TASK, COMPLETE_TASK_FIRST, SKIP_TASK };

inline bool operator<(ConflictSeverity a, ConflictSeverity b) {
    return static_cast<int>(a) < static_cast<int>(b);
}
inline bool operator>(ConflictSeverity a, ConflictSeverity b) { return b < a; }
inline bool operator<=(ConflictSeverity a, ConflictSeverity b) { return !(b < a); }
inline bool operator>=(ConflictSeverity a, ConflictSeverity b) { return !(a < b); }

class InvalidTaskException : public std::runtime_error {
public:
    explicit InvalidTaskException(const std::string& msg) : std::runtime_error(msg) {}
};

class FileException : public std::runtime_error {
public:
    explicit FileException(const std::string& msg) : std::runtime_error(msg) {}
};

class DependencyException : public std::runtime_error {
public:
    explicit DependencyException(const std::string& msg) : std::runtime_error(msg) {}
};

// ============================================================================
// 2. Enum String Conversions and Helpers
// ============================================================================

inline std::string toString(EnergyLevel level) {
    switch (level) {
        case EnergyLevel::LOW: return "LOW";
        case EnergyLevel::MEDIUM: return "MEDIUM";
        case EnergyLevel::HIGH: return "HIGH";
    }
    return "LOW";
}

inline EnergyLevel energyLevelFromString(const std::string& text) {
    if (text == "LOW") return EnergyLevel::LOW;
    if (text == "MEDIUM") return EnergyLevel::MEDIUM;
    if (text == "HIGH") return EnergyLevel::HIGH;
    throw std::invalid_argument("Unknown EnergyLevel: " + text);
}

inline EnergyLevel energyTierFromValue(int val) {
    if (val <= 33) return EnergyLevel::LOW;
    if (val <= 66) return EnergyLevel::MEDIUM;
    return EnergyLevel::HIGH;
}

inline std::string toString(Priority p) {
    switch (p) {
        case Priority::LOW: return "LOW";
        case Priority::MEDIUM: return "MEDIUM";
        case Priority::HIGH: return "HIGH";
    }
    return "LOW";
}

inline Priority priorityFromString(const std::string& text) {
    if (text == "LOW") return Priority::LOW;
    if (text == "MEDIUM") return Priority::MEDIUM;
    if (text == "HIGH") return Priority::HIGH;
    throw std::invalid_argument("Unknown Priority: " + text);
}

inline double prioritySubScore(Priority priority) {
    switch (priority) {
        case Priority::LOW: return 30.0;
        case Priority::MEDIUM: return 65.0;
        case Priority::HIGH: return 100.0;
    }
    return 30.0;
}

inline std::string toString(TaskCategory c) {
    switch (c) {
        case TaskCategory::ACADEMIC: return "ACADEMIC";
        case TaskCategory::PERSONAL: return "PERSONAL";
        case TaskCategory::WORK: return "WORK";
        case TaskCategory::EMERGENCY: return "EMERGENCY";
    }
    return "ACADEMIC";
}

inline TaskCategory taskCategoryFromString(const std::string& text) {
    if (text == "ACADEMIC") return TaskCategory::ACADEMIC;
    if (text == "PERSONAL") return TaskCategory::PERSONAL;
    if (text == "WORK") return TaskCategory::WORK;
    if (text == "EMERGENCY") return TaskCategory::EMERGENCY;
    throw std::invalid_argument("Unknown TaskCategory: " + text);
}

inline std::string toString(TaskStatus s) {
    switch (s) {
        case TaskStatus::PENDING: return "PENDING";
        case TaskStatus::COMPLETED: return "COMPLETED";
        case TaskStatus::BLOCKED: return "BLOCKED";
    }
    return "PENDING";
}

inline TaskStatus taskStatusFromString(const std::string& text) {
    if (text == "PENDING") return TaskStatus::PENDING;
    if (text == "COMPLETED") return TaskStatus::COMPLETED;
    if (text == "BLOCKED") return TaskStatus::BLOCKED;
    throw std::invalid_argument("Unknown TaskStatus: " + text);
}

inline std::string toString(ConflictSeverity s) {
    switch (s) {
        case ConflictSeverity::INFO: return "INFO";
        case ConflictSeverity::LOW: return "LOW";
        case ConflictSeverity::MEDIUM: return "MEDIUM";
        case ConflictSeverity::HIGH: return "HIGH";
        case ConflictSeverity::CRITICAL: return "CRITICAL";
    }
    return "INFO";
}

inline std::string toString(ConflictType type) {
    switch (type) {
        case ConflictType::INSUFFICIENT_TIME: return "Insufficient Time";
        case ConflictType::DEADLINE_PASSED: return "Deadline Passed";
        case ConflictType::TIME_BEFORE_DEADLINE: return "Insufficient Time Before Deadline";
        case ConflictType::ENERGY_EXCEEDED: return "Energy Exceeded";
        case ConflictType::CRITICAL_BATTERY: return "Critical Battery";
        case ConflictType::INCOMPLETE_DEPENDENCY: return "Incomplete Dependency";
        case ConflictType::CIRCULAR_DEPENDENCY: return "Circular Dependency";
        case ConflictType::HIGH_PRIORITY_CONTENTION: return "High-Priority Contention";
        case ConflictType::WORKLOAD_EXCEEDS_TIME: return "Workload Exceeds Available Time";
    }
    return "Unknown";
}

inline std::string toString(RiskLevel level) {
    switch (level) {
        case RiskLevel::LOW: return "LOW";
        case RiskLevel::MODERATE: return "MODERATE";
        case RiskLevel::ELEVATED: return "ELEVATED";
        case RiskLevel::HIGH: return "HIGH";
        case RiskLevel::CRITICAL: return "CRITICAL";
    }
    return "LOW";
}

inline RiskLevel riskLevelFromScore(double score) {
    if (score <= 20.0) return RiskLevel::LOW;
    if (score <= 40.0) return RiskLevel::MODERATE;
    if (score <= 60.0) return RiskLevel::ELEVATED;
    if (score <= 80.0) return RiskLevel::HIGH;
    return RiskLevel::CRITICAL;
}

inline std::string toString(WorkloadStatus status) {
    switch (status) {
        case WorkloadStatus::LIGHT: return "LIGHT";
        case WorkloadStatus::NORMAL: return "NORMAL";
        case WorkloadStatus::HEAVY: return "HEAVY";
        case WorkloadStatus::OVERLOADED: return "OVERLOADED";
        case WorkloadStatus::CRITICAL: return "CRITICAL";
    }
    return "LIGHT";
}

// ============================================================================
// 3. Domain Entities: Task and UserState
// ============================================================================

class Task {
public:
    Task(int id,
         std::string title,
         std::string description,
         TaskCategory category,
         Priority priority,
         int importance,
         std::optional<TimePoint> deadline,
         int estimatedDurationMinutes,
         int difficulty,
         EnergyLevel energyRequired,
         bool requiresLaptop,
         std::set<std::string> requiredResources,
         std::vector<int> dependsOn,
         TaskStatus status,
         TimePoint createdAt,
         std::optional<TimePoint> completedAt)
        : id_(id),
          category_(category),
          priority_(priority),
          importance_(importance),
          deadline_(deadline),
          estimatedDurationMinutes_(estimatedDurationMinutes),
          difficulty_(difficulty),
          energyRequired_(energyRequired),
          requiresLaptop_(requiresLaptop),
          requiredResources_(std::move(requiredResources)),
          dependsOn_(std::move(dependsOn)),
          status_(status),
          createdAt_(createdAt),
          completedAt_(completedAt) {
        setTitle(title);
        setDescription(description);
        if (estimatedDurationMinutes_ <= 0) {
            throw InvalidTaskException("Task duration must be a positive number of minutes.");
        }
        if (importance_ < 0 || importance_ > 100) {
            throw InvalidTaskException("Task importance must be between 0 and 100.");
        }
        if (difficulty_ < 0 || difficulty_ > 100) {
            throw InvalidTaskException("Task difficulty must be between 0 and 100.");
        }
    }

    int id() const { return id_; }
    const std::string& title() const { return title_; }
    const std::string& description() const { return description_; }
    TaskCategory category() const { return category_; }
    Priority priority() const { return priority_; }
    int importance() const { return importance_; }
    const std::optional<TimePoint>& deadline() const { return deadline_; }
    int estimatedDurationMinutes() const { return estimatedDurationMinutes_; }
    int difficulty() const { return difficulty_; }
    EnergyLevel energyRequired() const { return energyRequired_; }
    bool requiresLaptop() const { return requiresLaptop_; }
    const std::set<std::string>& requiredResources() const { return requiredResources_; }
    const std::vector<int>& dependsOn() const { return dependsOn_; }
    TaskStatus status() const { return status_; }
    TimePoint createdAt() const { return createdAt_; }
    const std::optional<TimePoint>& completedAt() const { return completedAt_; }

    void setTitle(const std::string& title) {
        std::string cleaned = title;
        if (cleaned.size() > 200) cleaned.resize(200);
        if (cleaned.empty()) throw InvalidTaskException("Task title must not be empty.");
        title_ = cleaned;
    }
    void setDescription(const std::string& desc) {
        description_ = desc;
        if (description_.size() > 200) description_.resize(200);
    }
    void setCategory(TaskCategory c) { category_ = c; }
    void setPriority(Priority p) { priority_ = p; }
    void setImportance(int imp) {
        if (imp < 0 || imp > 100) throw InvalidTaskException("Task importance must be between 0 and 100.");
        importance_ = imp;
    }
    void setDeadline(std::optional<TimePoint> dl) { deadline_ = dl; }
    void setEstimatedDurationMinutes(int min) {
        if (min <= 0) throw InvalidTaskException("Task duration must be a positive number of minutes.");
        estimatedDurationMinutes_ = min;
    }
    void setDifficulty(int diff) {
        if (diff < 0 || diff > 100) throw InvalidTaskException("Task difficulty must be between 0 and 100.");
        difficulty_ = diff;
    }
    void setEnergyRequired(EnergyLevel lvl) { energyRequired_ = lvl; }
    void setRequiresLaptop(bool req) { requiresLaptop_ = req; }
    void setRequiredResources(std::set<std::string> res) { requiredResources_ = std::move(res); }
    void setDependsOn(std::vector<int> deps) { dependsOn_ = std::move(deps); }

    void markCompleted(TimePoint when) {
        status_ = TaskStatus::COMPLETED;
        completedAt_ = when;
    }
    void reopen() {
        status_ = TaskStatus::PENDING;
        completedAt_ = std::nullopt;
    }

private:
    int id_;
    std::string title_;
    std::string description_;
    TaskCategory category_;
    Priority priority_;
    int importance_;
    std::optional<TimePoint> deadline_;
    int estimatedDurationMinutes_;
    int difficulty_;
    EnergyLevel energyRequired_;
    bool requiresLaptop_;
    std::set<std::string> requiredResources_;
    std::vector<int> dependsOn_;
    TaskStatus status_;
    TimePoint createdAt_;
    std::optional<TimePoint> completedAt_;
};

inline bool operator==(const Task& a, const Task& b) { return a.id() == b.id(); }
inline std::ostream& operator<<(std::ostream& os, const Task& task) {
    os << "#" << task.id() << " [" << toString(task.status()) << "] " << task.title()
       << " (" << toString(task.category()) << ", " << toString(task.priority())
       << ", " << task.estimatedDurationMinutes() << " min)";
    return os;
}

class UserState {
public:
    UserState(int energy, int stress, int availableTimeMinutes, int batteryPercent,
              TimePoint currentTime = std::chrono::system_clock::now(),
              std::optional<int> focusLevel = std::nullopt,
              std::set<std::string> resourceTags = {})
        : energy_(energy),
          stress_(stress),
          availableTimeMinutes_(availableTimeMinutes),
          batteryPercent_(batteryPercent),
          currentTime_(currentTime),
          focusLevel_(focusLevel),
          resourceTags_(std::move(resourceTags)) {
        validate();
    }

    int energy() const { return energy_; }
    int stress() const { return stress_; }
    int availableTimeMinutes() const { return availableTimeMinutes_; }
    int batteryPercent() const { return batteryPercent_; }
    TimePoint currentTime() const { return currentTime_; }
    const std::optional<int>& focusLevel() const { return focusLevel_; }
    const std::set<std::string>& resourceTags() const { return resourceTags_; }

    void setEnergy(int val) { check(val, 0, 100, "energy"); energy_ = val; }
    void setStress(int val) { check(val, 0, 100, "stress"); stress_ = val; }
    void setAvailableTimeMinutes(int val) {
        if (val < 0) throw std::invalid_argument("availableTimeMinutes must be >= 0.");
        availableTimeMinutes_ = val;
    }
    void setBatteryPercent(int val) { check(val, 0, 100, "batteryPercent"); batteryPercent_ = val; }
    void setCurrentTime(TimePoint tp) { currentTime_ = tp; }

    void validate() const {
        check(energy_, 0, 100, "energy");
        check(stress_, 0, 100, "stress");
        if (availableTimeMinutes_ < 0) throw std::invalid_argument("availableTimeMinutes must be >= 0.");
        check(batteryPercent_, 0, 100, "batteryPercent");
        if (focusLevel_.has_value()) check(*focusLevel_, 0, 100, "focusLevel");
    }

private:
    static void check(int val, int lo, int hi, const std::string& field) {
        if (val < lo || val > hi) {
            throw std::invalid_argument(field + " must be between " + std::to_string(lo) + " and " + std::to_string(hi) + ".");
        }
    }
    int energy_;
    int stress_;
    int availableTimeMinutes_;
    int batteryPercent_;
    TimePoint currentTime_;
    std::optional<int> focusLevel_;
    std::set<std::string> resourceTags_;
};

// ============================================================================
// 4. CSV Parser and Persistence Data Structures
// ============================================================================

namespace csv {

inline std::string escapeField(const std::string& field) {
    bool needsQuotes = field.find_first_of(",\"\n") != std::string::npos;
    if (!needsQuotes) return field;
    std::string res = "\"";
    for (char c : field) {
        if (c == '"') res += "\"\"";
        else res += c;
    }
    res += "\"";
    return res;
}

inline std::vector<std::string> parseLine(const std::string& line) {
    std::vector<std::string> fields;
    std::string current;
    bool inQuotes = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        char ch = line[i];
        if (inQuotes) {
            if (ch == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    current += '"';
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                current += ch;
            }
        } else {
            if (ch == '"') {
                inQuotes = true;
            } else if (ch == ',') {
                fields.push_back(current);
                current.clear();
            } else {
                current += ch;
            }
        }
    }
    fields.push_back(current);
    return fields;
}

inline std::string joinFields(const std::vector<std::string>& fields) {
    std::string result;
    for (std::size_t i = 0; i < fields.size(); ++i) {
        if (i > 0) result += ",";
        result += escapeField(fields[i]);
    }
    return result;
}

} // namespace csv

struct HistoryEntry {
    TimePoint timestamp;
    int taskId = 0;
    std::string taskTitle;
    double score = 0.0;
    std::string risk;
    std::string strategyUsed;
};

struct Settings {
    std::string strategyName = "Balanced";
    bool colorEnabled = false;
};

class FileManager {
public:
    void ensureDataDirectory(const std::string& dir) const {
        std::filesystem::create_directories(dir);
    }

    std::vector<Task> loadTasks(const std::string& path, int nextIdHint = 1, int* skipped = nullptr) const {
        (void)nextIdHint;
        std::vector<Task> tasks;
        if (skipped) *skipped = 0;
        std::ifstream in(path);
        if (!in.is_open()) return tasks;

        std::string line;
        bool isHeader = true;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            if (isHeader) { isHeader = false; continue; }
            std::vector<std::string> f = csv::parseLine(line);
            if (f.size() != 16) {
                if (skipped) ++(*skipped);
                continue;
            }
            try {
                int id = std::stoi(f[0]);
                std::string title = f[1];
                std::string desc = f[2];
                TaskCategory cat = taskCategoryFromString(f[3]);
                Priority pri = priorityFromString(f[4]);
                int imp = std::stoi(f[5]);
                std::optional<TimePoint> dl;
                if (!f[6].empty()) dl = epochToTime(std::stoll(f[6]));
                int dur = std::stoi(f[7]);
                int diff = std::stoi(f[8]);
                EnergyLevel eng = energyLevelFromString(f[9]);
                bool laptop = (f[10] == "1" || f[10] == "true");
                std::set<std::string> res = splitStrings(f[11], ';');
                std::vector<int> deps = splitInts(f[12], ';');
                TaskStatus st = taskStatusFromString(f[13]);
                TimePoint ca = f[14].empty() ? std::chrono::system_clock::now() : epochToTime(std::stoll(f[14]));
                std::optional<TimePoint> comp;
                if (!f[15].empty()) comp = epochToTime(std::stoll(f[15]));

                tasks.emplace_back(id, title, desc, cat, pri, imp, dl, dur, diff, eng, laptop, res, deps, st, ca, comp);
            } catch (...) {
                if (skipped) ++(*skipped);
            }
        }
        return tasks;
    }

    void saveTasks(const std::string& path, const std::vector<Task>& tasks) const {
        std::ofstream out(path, std::ios::trunc);
        if (!out.is_open()) throw FileException("Could not open file for writing: " + path);
        out << "id,title,description,category,priority,importance,deadline,durationMin,difficulty,"
               "energyReq,requiresLaptop,resources,dependsOn,status,createdAt,completedAt\n";
        for (const auto& t : tasks) {
            std::vector<std::string> f;
            f.push_back(std::to_string(t.id()));
            f.push_back(t.title());
            f.push_back(t.description());
            f.push_back(toString(t.category()));
            f.push_back(toString(t.priority()));
            f.push_back(std::to_string(t.importance()));
            f.push_back(t.deadline().has_value() ? std::to_string(timeToEpoch(*t.deadline())) : "");
            f.push_back(std::to_string(t.estimatedDurationMinutes()));
            f.push_back(std::to_string(t.difficulty()));
            f.push_back(toString(t.energyRequired()));
            f.push_back(t.requiresLaptop() ? "1" : "0");
            f.push_back(joinStrings(t.requiredResources(), ';'));
            f.push_back(joinInts(t.dependsOn(), ';'));
            f.push_back(toString(t.status()));
            f.push_back(std::to_string(timeToEpoch(t.createdAt())));
            f.push_back(t.completedAt().has_value() ? std::to_string(timeToEpoch(*t.completedAt())) : "");
            out << csv::joinFields(f) << "\n";
        }
    }

    UserState loadUserState(const std::string& path) const {
        int energy = 50, stress = 50, availableTimeMinutes = 60, batteryPercent = 100;
        std::ifstream in(path);
        if (in.is_open()) {
            std::string line;
            while (std::getline(in, line)) {
                auto eq = line.find('=');
                if (eq == std::string::npos) continue;
                std::string k = line.substr(0, eq), v = line.substr(eq + 1);
                try {
                    if (k == "energy") energy = std::stoi(v);
                    else if (k == "stress") stress = std::stoi(v);
                    else if (k == "availableTimeMinutes") availableTimeMinutes = std::stoi(v);
                    else if (k == "batteryPercent") batteryPercent = std::stoi(v);
                } catch (...) {}
            }
        }
        return UserState(energy, stress, availableTimeMinutes, batteryPercent, std::chrono::system_clock::now());
    }

    void saveUserState(const std::string& path, const UserState& s) const {
        std::ofstream out(path, std::ios::trunc);
        if (!out.is_open()) throw FileException("Could not open file for writing: " + path);
        out << "energy=" << s.energy() << "\n"
            << "stress=" << s.stress() << "\n"
            << "availableTimeMinutes=" << s.availableTimeMinutes() << "\n"
            << "batteryPercent=" << s.batteryPercent() << "\n";
    }

    std::vector<HistoryEntry> loadHistory(const std::string& path) const {
        std::vector<HistoryEntry> entries;
        std::ifstream in(path);
        if (!in.is_open()) return entries;
        std::string line;
        bool isHeader = true;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            if (isHeader) { isHeader = false; continue; }
            std::vector<std::string> f = csv::parseLine(line);
            if (f.size() != 6) continue;
            try {
                HistoryEntry e;
                e.timestamp = epochToTime(std::stoll(f[0]));
                e.taskId = std::stoi(f[1]);
                e.taskTitle = f[2];
                e.score = std::stod(f[3]);
                e.risk = f[4];
                e.strategyUsed = f[5];
                entries.push_back(e);
            } catch (...) {}
        }
        return entries;
    }

    void appendHistory(const std::string& path, const HistoryEntry& entry) const {
        bool needsHeader = !std::filesystem::exists(path);
        std::ofstream out(path, std::ios::app);
        if (!out.is_open()) throw FileException("Could not open file for writing: " + path);
        if (needsHeader) out << "timestamp,taskId,taskTitle,score,risk,strategyUsed\n";
        std::vector<std::string> f{
            std::to_string(timeToEpoch(entry.timestamp)),
            std::to_string(entry.taskId),
            entry.taskTitle,
            std::to_string(entry.score),
            entry.risk,
            entry.strategyUsed
        };
        out << csv::joinFields(f) << "\n";
    }

    Settings loadSettings(const std::string& path) const {
        Settings settings;
        std::ifstream in(path);
        if (in.is_open()) {
            std::string line;
            while (std::getline(in, line)) {
                auto eq = line.find('=');
                if (eq == std::string::npos) continue;
                std::string k = line.substr(0, eq), v = line.substr(eq + 1);
                if (k == "strategy") settings.strategyName = v;
                else if (k == "colorEnabled") settings.colorEnabled = (v == "true" || v == "1");
            }
        }
        return settings;
    }

    void saveSettings(const std::string& path, const Settings& settings) const {
        std::ofstream out(path, std::ios::trunc);
        if (!out.is_open()) throw FileException("Could not open file for writing: " + path);
        out << "strategy=" << settings.strategyName << "\n"
            << "colorEnabled=" << (settings.colorEnabled ? "true" : "false") << "\n";
    }

private:
    static long long timeToEpoch(TimePoint tp) {
        return std::chrono::duration_cast<std::chrono::seconds>(tp.time_since_epoch()).count();
    }
    static TimePoint epochToTime(long long sec) {
        return TimePoint(std::chrono::seconds(sec));
    }
    static std::string joinInts(const std::vector<int>& vals, char sep) {
        std::string r;
        for (std::size_t i = 0; i < vals.size(); ++i) {
            if (i > 0) r += sep;
            r += std::to_string(vals[i]);
        }
        return r;
    }
    static std::vector<int> splitInts(const std::string& str, char sep) {
        std::vector<int> r;
        if (str.empty()) return r;
        std::stringstream ss(str);
        std::string token;
        while (std::getline(ss, token, sep)) {
            if (!token.empty()) r.push_back(std::stoi(token));
        }
        return r;
    }
    static std::string joinStrings(const std::set<std::string>& vals, char sep) {
        std::string r;
        bool first = true;
        for (const auto& v : vals) {
            if (!first) r += sep;
            r += v;
            first = false;
        }
        return r;
    }
    static std::set<std::string> splitStrings(const std::string& str, char sep) {
        std::set<std::string> r;
        if (str.empty()) return r;
        std::stringstream ss(str);
        std::string token;
        while (std::getline(ss, token, sep)) {
            if (!token.empty()) r.insert(token);
        }
        return r;
    }
};

class HistoryManager {
public:
    void record(HistoryEntry e) { entries_.push_back(std::move(e)); }
    const std::vector<HistoryEntry>& list() const { return entries_; }
    void loadAll(std::vector<HistoryEntry> loaded) { entries_ = std::move(loaded); }
private:
    std::vector<HistoryEntry> entries_;
};

// ============================================================================
// 5. TaskManager: Collections, Search, Filter, Sort
// ============================================================================

class TaskManager {
public:
    Task& addTask(Task&& task) {
        tasks_.push_back(std::move(task));
        idIndex_[tasks_.back().id()] = tasks_.size() - 1;
        if (tasks_.back().id() >= nextId_) nextId_ = tasks_.back().id() + 1;
        return tasks_.back();
    }

    bool deleteTask(int id) {
        auto it = idIndex_.find(id);
        if (it == idIndex_.end()) return false;
        tasks_.erase(tasks_.begin() + static_cast<long>(it->second));
        rebuildIndex();
        return true;
    }

    Task* findById(int id) {
        auto it = idIndex_.find(id);
        if (it == idIndex_.end()) return nullptr;
        return &tasks_[it->second];
    }
    const Task* findById(int id) const {
        auto it = idIndex_.find(id);
        if (it == idIndex_.end()) return nullptr;
        return &tasks_[it->second];
    }

    std::vector<Task*> findByTitle(const std::string& sub) {
        std::vector<Task*> res;
        for (auto& t : tasks_) {
            if (t.title().find(sub) != std::string::npos) res.push_back(&t);
        }
        return res;
    }

    bool markComplete(int id, TimePoint when) {
        Task* t = findById(id);
        if (!t) return false;
        t->markCompleted(when);
        return true;
    }
    bool reopen(int id) {
        Task* t = findById(id);
        if (!t) return false;
        t->reopen();
        return true;
    }

    std::vector<Task*> all() {
        std::vector<Task*> res;
        res.reserve(tasks_.size());
        for (auto& t : tasks_) res.push_back(&t);
        return res;
    }
    std::vector<const Task*> all() const {
        std::vector<const Task*> res;
        res.reserve(tasks_.size());
        for (auto& t : tasks_) res.push_back(&t);
        return res;
    }

    std::vector<const Task*> filterByCategory(TaskCategory cat) const {
        std::vector<const Task*> res;
        for (const auto& t : tasks_) if (t.category() == cat) res.push_back(&t);
        return res;
    }
    std::vector<const Task*> filterByStatus(TaskStatus st) const {
        std::vector<const Task*> res;
        for (const auto& t : tasks_) if (t.status() == st) res.push_back(&t);
        return res;
    }
    std::vector<const Task*> pending() const { return filterByStatus(TaskStatus::PENDING); }

    std::vector<const Task*> sortedBy(SortKey key) const {
        std::vector<const Task*> res = all();
        if (key == SortKey::DEADLINE) {
            std::stable_sort(res.begin(), res.end(), [](const Task* a, const Task* b) {
                bool aHas = a->deadline().has_value();
                bool bHas = b->deadline().has_value();
                if (aHas != bHas) return aHas;
                if (aHas && bHas) return *a->deadline() < *b->deadline();
                return a->id() < b->id();
            });
        } else {
            std::stable_sort(res.begin(), res.end(), [](const Task* a, const Task* b) {
                if (a->priority() != b->priority()) {
                    return static_cast<int>(a->priority()) > static_cast<int>(b->priority());
                }
                return a->id() < b->id();
            });
        }
        return res;
    }

    void replaceAll(std::vector<Task> tasks, int nextId) {
        tasks_ = std::move(tasks);
        nextId_ = nextId;
        rebuildIndex();
    }
    std::size_t size() const { return tasks_.size(); }
    int nextId() const { return nextId_; }
    const std::vector<Task>& raw() const { return tasks_; }

private:
    void rebuildIndex() {
        idIndex_.clear();
        for (std::size_t i = 0; i < tasks_.size(); ++i) {
            idIndex_[tasks_[i].id()] = i;
        }
    }
    std::vector<Task> tasks_;
    std::unordered_map<int, std::size_t> idIndex_;
    int nextId_ = 1;
};

// ============================================================================
// 6. Decision Engine & Rules (Polymorphism and Strategy)
// ============================================================================

struct RuleResult {
    double scoreContribution = 0.0;
    bool passed = true;
    bool blocking = false;
    ConflictSeverity severity = ConflictSeverity::INFO;
    std::string explanation;
};

struct Conflict {
    ConflictType type;
    ConflictSeverity severity;
    std::vector<int> affectedTaskIds;
    std::string message;
};

struct StrategyWeights {
    double deadline;
    double priority;
    double importance;
    double time;
    double energy;
    double battery;
    double emergency;
};

class DecisionStrategy {
public:
    virtual ~DecisionStrategy() = default;
    virtual StrategyWeights weights() const = 0;
    virtual std::string name() const = 0;
};

class BalancedStrategy : public DecisionStrategy {
public:
    StrategyWeights weights() const override {
        return StrategyWeights{0.25, 0.15, 0.10, 0.15, 0.15, 0.10, 0.10};
    }
    std::string name() const override { return "Balanced"; }
};

class DeadlineFocusedStrategy : public DecisionStrategy {
public:
    StrategyWeights weights() const override {
        const double scale = 0.55 / 0.75;
        return StrategyWeights{
            0.45,
            0.15 * scale,
            0.10 * scale,
            0.15 * scale,
            0.15 * scale,
            0.10 * scale,
            0.10 * scale,
        };
    }
    std::string name() const override { return "DeadlineFocused"; }
};

class Rule {
public:
    virtual ~Rule() = default;
    virtual RuleResult evaluate(const Task& task, const UserState& state) const = 0;
    virtual double weight() const = 0;
    virtual std::string name() const = 0;
};

class DeadlineRule : public Rule {
public:
    double weight() const override { return 0.25; }
    std::string name() const override { return "DeadlineRule"; }

    static double urgencySubScore(const Task& task, const UserState& state, bool* isOverdue = nullptr) {
        if (isOverdue) *isOverdue = false;
        if (!task.deadline().has_value()) return 10.0;
        TimePoint now = state.currentTime();
        TimePoint dl = *task.deadline();
        if (dl < now) {
            if (isOverdue) *isOverdue = true;
            return 100.0;
        }
        auto diffHrs = std::chrono::duration_cast<std::chrono::hours>(dl - now).count();
        long days = diffHrs / 24;
        if (days <= 0) return 95.0;
        if (days <= 3) return 80.0;
        if (days <= 7) return 55.0;
        return 30.0;
    }

    RuleResult evaluate(const Task& task, const UserState& state) const override {
        RuleResult result;
        bool overdue = false;
        result.scoreContribution = urgencySubScore(task, state, &overdue);
        if (overdue) {
            result.passed = false;
            result.severity = ConflictSeverity::HIGH;
            result.explanation = "Deadline has already passed (overdue).";
        } else if (result.scoreContribution >= 95.0) {
            result.explanation = "Deadline is today (urgency " + std::to_string(static_cast<int>(result.scoreContribution)) + "/100).";
        } else if (result.scoreContribution >= 80.0) {
            result.explanation = "Deadline is within 1-3 days (urgency " + std::to_string(static_cast<int>(result.scoreContribution)) + "/100).";
        } else if (result.scoreContribution >= 55.0) {
            result.explanation = "Deadline is within a week (urgency " + std::to_string(static_cast<int>(result.scoreContribution)) + "/100).";
        } else if (result.scoreContribution >= 30.0) {
            result.explanation = "Deadline is more than a week away (urgency " + std::to_string(static_cast<int>(result.scoreContribution)) + "/100).";
        } else {
            result.explanation = "No deadline set.";
        }
        return result;
    }
};

class PriorityRule : public Rule {
public:
    double weight() const override { return 0.15; }
    std::string name() const override { return "PriorityRule"; }
    RuleResult evaluate(const Task& task, const UserState& /*state*/) const override {
        RuleResult r;
        r.scoreContribution = prioritySubScore(task.priority());
        r.explanation = "Priority is " + toString(task.priority()) + ".";
        return r;
    }
};

class ImportanceRule : public Rule {
public:
    double weight() const override { return 0.10; }
    std::string name() const override { return "ImportanceRule"; }
    RuleResult evaluate(const Task& task, const UserState& /*state*/) const override {
        RuleResult r;
        r.scoreContribution = static_cast<double>(task.importance());
        r.explanation = "Importance is rated " + std::to_string(task.importance()) + "/100.";
        return r;
    }
};

class TimeCompatibilityRule : public Rule {
public:
    double weight() const override { return 0.15; }
    std::string name() const override { return "TimeCompatibilityRule"; }
    RuleResult evaluate(const Task& task, const UserState& state) const override {
        RuleResult result;
        int duration = task.estimatedDurationMinutes();
        int available = state.availableTimeMinutes();
        if (duration <= available) {
            result.scoreContribution = 100.0;
            result.explanation = "Fits comfortably within the " + std::to_string(available) + " minutes available.";
        } else {
            double penalty = 2.0 * static_cast<double>(duration - available);
            result.scoreContribution = std::max(0.0, 100.0 - penalty);
            result.passed = false;
            result.severity = result.scoreContribution <= 0.0 ? ConflictSeverity::HIGH : ConflictSeverity::MEDIUM;
            result.explanation = "Requires " + std::to_string(duration) + " min but only " + std::to_string(available) + " min available.";
        }
        return result;
    }
};

class EnergyRule : public Rule {
public:
    double weight() const override { return 0.15; }
    std::string name() const override { return "EnergyRule"; }
    RuleResult evaluate(const Task& task, const UserState& state) const override {
        RuleResult result;
        EnergyLevel currentTier = energyTierFromValue(state.energy());
        auto tierIndex = [](EnergyLevel l) {
            return l == EnergyLevel::LOW ? 0 : (l == EnergyLevel::MEDIUM ? 1 : 2);
        };
        int gap = tierIndex(task.energyRequired()) - tierIndex(currentTier);
        double score = 100.0;
        if (gap > 0) score -= 33.0 * gap;

        double stressPenalty = (state.stress() / 100.0) * (task.difficulty() / 100.0) * 30.0;
        score -= stressPenalty;
        score = std::max(0.0, std::min(100.0, score));

        result.scoreContribution = score;
        if (gap > 0) {
            result.passed = false;
            result.severity = gap >= 2 ? ConflictSeverity::HIGH : ConflictSeverity::MEDIUM;
            result.explanation = "Requires " + toString(task.energyRequired()) +
                " energy but current energy is only " + toString(currentTier) + ".";
        } else if (stressPenalty > 10.0) {
            result.passed = false;
            result.severity = ConflictSeverity::LOW;
            result.explanation = "High stress makes this difficult task riskier right now.";
        } else {
            result.explanation = "Energy requirement (" + toString(task.energyRequired()) + ") is comfortably met.";
        }
        return result;
    }
};

class BatteryRule : public Rule {
public:
    double weight() const override { return 0.10; }
    std::string name() const override { return "BatteryRule"; }
    RuleResult evaluate(const Task& task, const UserState& state) const override {
        RuleResult result;
        if (!task.requiresLaptop()) {
            result.scoreContribution = 100.0;
            result.explanation = "Does not require a laptop; battery is not a constraint.";
            return result;
        }
        int battery = state.batteryPercent();
        if (battery >= 30) {
            result.scoreContribution = 100.0;
            result.explanation = "Laptop required; battery at " + std::to_string(battery) + "% is sufficient.";
            return result;
        }
        result.scoreContribution = std::max(0.0, (battery / 30.0) * 100.0);
        result.passed = false;
        if (battery < 10) {
            result.severity = ConflictSeverity::CRITICAL;
            result.explanation = "Laptop required and battery is critically low (" + std::to_string(battery) + "%).";
        } else {
            result.severity = ConflictSeverity::MEDIUM;
            result.explanation = "Laptop required and battery is low (" + std::to_string(battery) + "%).";
        }
        return result;
    }
};

class EmergencyRule : public Rule {
public:
    double weight() const override { return 0.10; }
    std::string name() const override { return "EmergencyRule"; }
    RuleResult evaluate(const Task& task, const UserState& /*state*/) const override {
        RuleResult result;
        if (task.category() == TaskCategory::EMERGENCY) {
            result.scoreContribution = 100.0;
            result.explanation = "This is an EMERGENCY task and should dominate ranking.";
        } else {
            result.scoreContribution = 0.0;
            result.explanation = "Not an emergency task.";
        }
        return result;
    }
};

class DependencyRule : public Rule {
public:
    explicit DependencyRule(const std::vector<Task>& allTasks) : allTasks_(allTasks) {}
    double weight() const override { return 0.0; }
    std::string name() const override { return "DependencyRule"; }

    RuleResult evaluate(const Task& task, const UserState& /*state*/) const override {
        RuleResult result;
        result.scoreContribution = 100.0;

        if (hasCycleFrom(allTasks_, task.id())) {
            result.passed = false;
            result.blocking = true;
            result.scoreContribution = 0.0;
            result.severity = ConflictSeverity::CRITICAL;
            result.explanation = "Circular dependency detected involving this task.";
            return result;
        }

        for (int depId : task.dependsOn()) {
            const Task* dep = findTask(allTasks_, depId);
            if (!dep) {
                result.passed = false;
                result.blocking = true;
                result.scoreContribution = 0.0;
                result.severity = ConflictSeverity::HIGH;
                result.explanation = "Depends on missing task #" + std::to_string(depId) + ".";
                return result;
            }
            if (dep->status() != TaskStatus::COMPLETED) {
                result.passed = false;
                result.blocking = true;
                result.scoreContribution = 0.0;
                result.severity = ConflictSeverity::HIGH;
                result.explanation = "Depends on incomplete task #" + std::to_string(depId) + " (" + dep->title() + ").";
                return result;
            }
        }

        result.explanation = "All dependencies satisfied.";
        return result;
    }

private:
    const std::vector<Task>& allTasks_;

    static const Task* findTask(const std::vector<Task>& tasks, int id) {
        for (const auto& t : tasks) if (t.id() == id) return &t;
        return nullptr;
    }

    static bool hasCycleFrom(const std::vector<Task>& tasks, int startId) {
        std::unordered_set<int> visiting;
        std::unordered_set<int> visited;
        std::function<bool(int)> dfs = [&](int id) -> bool {
            if (visiting.count(id)) return true;
            if (visited.count(id)) return false;
            visiting.insert(id);
            const Task* t = findTask(tasks, id);
            if (t) {
                for (int dep : t->dependsOn()) {
                    if (dfs(dep)) return true;
                }
            }
            visiting.erase(id);
            visited.insert(id);
            return false;
        };
        return dfs(startId);
    }
};

class ConflictDetector {
public:
    bool isHardBlocked(const Task& task, const std::vector<Task>& allTasks, const UserState& state) const {
        DependencyRule depRule(allTasks);
        RuleResult depResult = depRule.evaluate(task, state);
        if (depResult.blocking) return true;
        if (task.estimatedDurationMinutes() > 3 * state.availableTimeMinutes()) return true;
        return false;
    }

    std::vector<Conflict> detectTaskConflicts(const Task& task, const UserState& state) const {
        std::vector<Conflict> conflicts;
        if (task.deadline().has_value() && *task.deadline() < state.currentTime()) {
            ConflictSeverity severity = task.priority() == Priority::HIGH ? ConflictSeverity::CRITICAL : ConflictSeverity::HIGH;
            conflicts.push_back(Conflict{ConflictType::DEADLINE_PASSED, severity, {task.id()}, "\"" + task.title() + "\" is overdue."});
        } else if (task.deadline().has_value()) {
            auto minutesLeft = std::chrono::duration_cast<std::chrono::minutes>(*task.deadline() - state.currentTime()).count();
            if (minutesLeft < task.estimatedDurationMinutes()) {
                conflicts.push_back(Conflict{ConflictType::TIME_BEFORE_DEADLINE, ConflictSeverity::HIGH, {task.id()},
                    "\"" + task.title() + "\" needs " + std::to_string(task.estimatedDurationMinutes()) +
                    " min but only " + std::to_string(minutesLeft) + " min remain before its deadline."});
            }
        }

        if (task.estimatedDurationMinutes() > state.availableTimeMinutes() &&
            task.estimatedDurationMinutes() <= 3 * state.availableTimeMinutes()) {
            conflicts.push_back(Conflict{ConflictType::INSUFFICIENT_TIME, ConflictSeverity::MEDIUM, {task.id()},
                "Requires " + std::to_string(task.estimatedDurationMinutes()) + " min but only " +
                std::to_string(state.availableTimeMinutes()) + " min available."});
        }

        EnergyRule energyRule;
        RuleResult energyResult = energyRule.evaluate(task, state);
        if (!energyResult.passed && energyResult.severity >= ConflictSeverity::MEDIUM) {
            conflicts.push_back(Conflict{ConflictType::ENERGY_EXCEEDED, energyResult.severity, {task.id()}, energyResult.explanation});
        }

        if (task.requiresLaptop() && state.batteryPercent() < 10) {
            conflicts.push_back(Conflict{ConflictType::CRITICAL_BATTERY, ConflictSeverity::CRITICAL, {task.id()},
                "Laptop required and battery is below 10%."});
        }
        return conflicts;
    }

    std::vector<Conflict> detectWorkloadConflicts(const std::vector<const Task*>& pending, const UserState& state) const {
        std::vector<Conflict> conflicts;
        int totalMinutes = 0;
        std::vector<int> highPriorityIds;
        int highPriorityMinutes = 0;
        for (const Task* task : pending) {
            totalMinutes += task->estimatedDurationMinutes();
            if (task->priority() == Priority::HIGH) {
                highPriorityIds.push_back(task->id());
                highPriorityMinutes += task->estimatedDurationMinutes();
            }
        }
        if (totalMinutes > state.availableTimeMinutes()) {
            conflicts.push_back(Conflict{ConflictType::WORKLOAD_EXCEEDS_TIME, ConflictSeverity::MEDIUM, {},
                "Total pending work (" + std::to_string(totalMinutes) + " min) exceeds available time (" +
                std::to_string(state.availableTimeMinutes()) + " min)."});
        }
        if (highPriorityIds.size() >= 2 && highPriorityMinutes > state.availableTimeMinutes()) {
            conflicts.push_back(Conflict{ConflictType::HIGH_PRIORITY_CONTENTION, ConflictSeverity::HIGH, highPriorityIds,
                std::to_string(highPriorityIds.size()) + " HIGH-priority tasks are competing for insufficient shared time."});
        }
        return conflicts;
    }

    std::vector<Conflict> detectAll(const std::vector<Task>& allTasks, const UserState& state) const {
        std::vector<Conflict> conflicts;
        DependencyRule depRule(allTasks);
        std::vector<const Task*> pending;
        for (const Task& task : allTasks) {
            if (task.status() != TaskStatus::PENDING) continue;
            pending.push_back(&task);

            RuleResult depResult = depRule.evaluate(task, state);
            if (depResult.blocking) {
                ConflictType type = depResult.explanation.find("Circular") != std::string::npos
                    ? ConflictType::CIRCULAR_DEPENDENCY
                    : ConflictType::INCOMPLETE_DEPENDENCY;
                conflicts.push_back(Conflict{type, ConflictSeverity::CRITICAL, {task.id()}, depResult.explanation});
            }
            for (auto& c : detectTaskConflicts(task, state)) conflicts.push_back(c);
        }
        for (auto& c : detectWorkloadConflicts(pending, state)) conflicts.push_back(c);
        return conflicts;
    }
};

struct WorkloadReport {
    int totalPendingMinutes = 0;
    int availableMinutes = 0;
    int highRiskDeadlineCount = 0;
    int mediumRiskDeadlineCount = 0;
    WorkloadStatus status = WorkloadStatus::LIGHT;
    std::string suggestedAction;
};

inline WorkloadReport analyzeWorkload(const std::vector<const Task*>& pendingTasks, const UserState& state) {
    WorkloadReport report;
    report.availableMinutes = state.availableTimeMinutes();
    bool anyOverdueHighPriority = false;

    for (const Task* task : pendingTasks) {
        report.totalPendingMinutes += task->estimatedDurationMinutes();
        bool overdue = false;
        double urgency = DeadlineRule::urgencySubScore(*task, state, &overdue);
        if (urgency >= 80.0) ++report.highRiskDeadlineCount;
        else if (urgency >= 55.0 && urgency < 80.0) ++report.mediumRiskDeadlineCount;
        if (overdue && task->priority() == Priority::HIGH) anyOverdueHighPriority = true;
    }

    double ratio = report.availableMinutes > 0
        ? (100.0 * report.totalPendingMinutes / report.availableMinutes)
        : (report.totalPendingMinutes > 0 ? 1000.0 : 0.0);

    if (anyOverdueHighPriority || ratio > 250.0) {
        report.status = WorkloadStatus::CRITICAL;
        report.suggestedAction = "Address overdue high-priority tasks immediately.";
    } else if (ratio >= 151.0 || report.highRiskDeadlineCount >= 2) {
        report.status = WorkloadStatus::OVERLOADED;
        report.suggestedAction = "Focus on deadline-sensitive tasks; consider deferring low-priority items.";
    } else if (ratio >= 101.0 || report.highRiskDeadlineCount >= 1) {
        report.status = WorkloadStatus::HEAVY;
        report.suggestedAction = "Prioritize tasks with the nearest deadlines today.";
    } else if (ratio >= 51.0) {
        report.status = WorkloadStatus::NORMAL;
        report.suggestedAction = "Workload is manageable; proceed with your top recommendation.";
    } else {
        report.status = WorkloadStatus::LIGHT;
        report.suggestedAction = "Workload is light; a good time to get ahead or rest.";
    }
    return report;
}

struct AlternativeTask {
    int taskId = -1;
    std::string title;
    double score = 0.0;
};

struct Recommendation {
    bool hasRecommendation = false;
    int taskId = -1;
    std::string taskTitle;
    double decisionScore = 0.0;
    std::vector<std::string> topReasons;
    RiskLevel riskIfDelayed = RiskLevel::LOW;
    std::vector<AlternativeTask> alternatives;
    std::vector<std::string> warnings;
    std::string explanationSentence;
};

struct TaskEvaluation {
    int taskId = -1;
    std::string title;
    double score = 0.0;
    RiskLevel risk = RiskLevel::LOW;
    std::vector<RuleResult> ruleResults;
    std::optional<TimePoint> deadline;
    Priority priority = Priority::LOW;
    int importance = 0;
    int durationMinutes = 0;
};

struct DecisionResult {
    std::vector<TaskEvaluation> rankedEligible;
    std::vector<Conflict> conflicts;
    Recommendation recommendation;
};

class DecisionEngine {
public:
    explicit DecisionEngine(std::unique_ptr<DecisionStrategy> strategy = nullptr) {
        rules_.push_back(std::make_unique<DeadlineRule>());
        rules_.push_back(std::make_unique<PriorityRule>());
        rules_.push_back(std::make_unique<ImportanceRule>());
        rules_.push_back(std::make_unique<TimeCompatibilityRule>());
        rules_.push_back(std::make_unique<EnergyRule>());
        rules_.push_back(std::make_unique<BatteryRule>());
        rules_.push_back(std::make_unique<EmergencyRule>());
        setStrategy(strategy ? std::move(strategy) : std::make_unique<BalancedStrategy>());
    }

    void setStrategy(std::unique_ptr<DecisionStrategy> strategy) {
        strategy_ = std::move(strategy);
        strategyName_ = strategy_->name();
    }
    const std::string& strategyName() const { return strategyName_; }

    DecisionResult evaluate(const std::vector<Task>& allTasks, const UserState& state) const {
        DecisionResult result;
        result.conflicts = conflictDetector_.detectAll(allTasks, state);

        for (const Task& task : allTasks) {
            if (task.status() != TaskStatus::PENDING) continue;
            if (conflictDetector_.isHardBlocked(task, allTasks, state)) continue;
            result.rankedEligible.push_back(scoreTask(task, state));
        }

        std::stable_sort(result.rankedEligible.begin(), result.rankedEligible.end(),
            [](const TaskEvaluation& a, const TaskEvaluation& b) {
                if (std::abs(a.score - b.score) > 1e-9) return a.score > b.score;
                return tieBreakLess(a, b);
            });

        Recommendation& rec = result.recommendation;
        if (result.rankedEligible.empty()) {
            rec.hasRecommendation = false;
            return result;
        }

        const TaskEvaluation& top = result.rankedEligible.front();
        rec.hasRecommendation = true;
        rec.taskId = top.taskId;
        rec.taskTitle = top.title;
        rec.decisionScore = top.score;
        rec.riskIfDelayed = top.risk;

        std::vector<std::size_t> order(top.ruleResults.size());
        for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
        std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
            return std::abs(top.ruleResults[a].scoreContribution - 50.0) >
                   std::abs(top.ruleResults[b].scoreContribution - 50.0);
        });

        std::vector<std::string> positives, negatives;
        for (std::size_t idx : order) {
            const RuleResult& rr = top.ruleResults[idx];
            if (rr.scoreContribution >= 50.0) positives.push_back(rr.explanation);
            else negatives.push_back(rr.explanation);
        }

        for (std::size_t i = 0; i < positives.size() && i < 2; ++i) rec.topReasons.push_back(positives[i]);
        if (!negatives.empty()) rec.topReasons.push_back(negatives.front());
        while (rec.topReasons.size() < 3 && rec.topReasons.size() < positives.size()) {
            for (const auto& p : positives) {
                if (std::find(rec.topReasons.begin(), rec.topReasons.end(), p) == rec.topReasons.end()) {
                    rec.topReasons.push_back(p);
                    break;
                }
            }
        }

        auto lowerFirstAndTrim = [](std::string text) {
            if (!text.empty() && text.back() == '.') text.pop_back();
            if (!text.empty()) text[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(text[0])));
            return text;
        };

        std::string sentence = "Complete \"" + top.title + "\" now";
        if (!positives.empty()) {
            sentence += " because " + lowerFirstAndTrim(positives[0]);
            if (positives.size() > 1) sentence += " and " + lowerFirstAndTrim(positives[1]);
        }
        if (!negatives.empty()) {
            sentence += "; note that " + lowerFirstAndTrim(negatives.front());
        }
        sentence += ".";
        rec.explanationSentence = sentence;

        for (const RuleResult& rr : top.ruleResults) {
            if (!rr.passed && rr.severity >= ConflictSeverity::MEDIUM) {
                rec.warnings.push_back(rr.explanation);
            }
        }

        for (std::size_t i = 1; i < result.rankedEligible.size() && i <= 2; ++i) {
            const TaskEvaluation& alt = result.rankedEligible[i];
            rec.alternatives.push_back(AlternativeTask{alt.taskId, alt.title, alt.score});
        }
        return result;
    }

private:
    std::vector<std::unique_ptr<Rule>> rules_;
    std::unique_ptr<DecisionStrategy> strategy_;
    std::string strategyName_;
    ConflictDetector conflictDetector_;

    TaskEvaluation scoreTask(const Task& task, const UserState& state) const {
        TaskEvaluation eval;
        eval.taskId = task.id();
        eval.title = task.title();
        eval.deadline = task.deadline();
        eval.priority = task.priority();
        eval.importance = task.importance();
        eval.durationMinutes = task.estimatedDurationMinutes();

        eval.ruleResults.reserve(rules_.size());
        for (const auto& rule : rules_) {
            eval.ruleResults.push_back(rule->evaluate(task, state));
        }

        StrategyWeights w = strategy_->weights();
        double weights[7] = {w.deadline, w.priority, w.importance, w.time, w.energy, w.battery, w.emergency};
        double score = 0.0;
        for (std::size_t i = 0; i < eval.ruleResults.size(); ++i) {
            score += weights[i] * eval.ruleResults[i].scoreContribution;
        }
        eval.score = std::clamp(score, 0.0, 100.0);
        eval.risk = riskLevelFromScore(riskScore(eval.ruleResults));
        return eval;
    }

    static double riskScore(const std::vector<RuleResult>& ruleResults) {
        double deadlineProximity = ruleResults[0].scoreContribution;
        double priorityFactor = ruleResults[1].scoreContribution;
        double dependencyBlockingFactor = 0.0;
        return 0.5 * deadlineProximity + 0.3 * priorityFactor + 0.2 * dependencyBlockingFactor;
    }

    static bool tieBreakLess(const TaskEvaluation& a, const TaskEvaluation& b) {
        bool aHas = a.deadline.has_value();
        bool bHas = b.deadline.has_value();
        if (aHas != bHas) return aHas;
        if (aHas && bHas && *a.deadline != *b.deadline) return *a.deadline < *b.deadline;
        if (a.priority != b.priority) return static_cast<int>(a.priority) > static_cast<int>(b.priority);
        if (a.importance != b.importance) return a.importance > b.importance;
        if (a.durationMinutes != b.durationMinutes) return a.durationMinutes < b.durationMinutes;
        return a.taskId < b.taskId;
    }
};

// ============================================================================
// 7. Simulation Layer
// ============================================================================

struct Hypothetical {
    HypotheticalType type = HypotheticalType::CHANGE_STATE;
    std::optional<UserState> newState;
    std::optional<int> targetTaskId;
    std::optional<int> delayMinutes;
};

struct SimulationOutcome {
    Recommendation recommendation;
    int simulatedAvailableMinutes = 0;
    std::vector<std::string> impactNotes;
};

class WhatIfSimulator {
public:
    SimulationOutcome run(std::vector<Task> tasksCopy, UserState stateCopy,
                         const Hypothetical& hyp, const DecisionEngine& engine) const {
        SimulationOutcome outcome;
        int computedAvailable = stateCopy.availableTimeMinutes();

        switch (hyp.type) {
            case HypotheticalType::CHANGE_STATE:
                if (hyp.newState.has_value()) {
                    stateCopy = *hyp.newState;
                    computedAvailable = stateCopy.availableTimeMinutes();
                }
                outcome.impactNotes.push_back("Simulated a change to your current state.");
                break;
            case HypotheticalType::DELAY_TASK:
                if (hyp.targetTaskId.has_value()) {
                    Task* target = findMutable(tasksCopy, *hyp.targetTaskId);
                    if (target && target->deadline().has_value()) {
                        int minutes = hyp.delayMinutes.value_or(24 * 60);
                        target->setDeadline(*target->deadline() + std::chrono::minutes(minutes));
                        outcome.impactNotes.push_back("\"" + target->title() + "\" deadline pushed back by " + std::to_string(minutes) + " minutes.");
                    } else if (target) {
                        outcome.impactNotes.push_back("\"" + target->title() + "\" has no deadline to delay; hypothetical had no effect.");
                    }
                }
                break;
            case HypotheticalType::COMPLETE_TASK_FIRST:
                if (hyp.targetTaskId.has_value()) {
                    Task* target = findMutable(tasksCopy, *hyp.targetTaskId);
                    if (target) {
                        computedAvailable = stateCopy.availableTimeMinutes() - target->estimatedDurationMinutes();
                        stateCopy.setAvailableTimeMinutes(std::max(0, computedAvailable));
                        target->markCompleted(stateCopy.currentTime());
                        outcome.impactNotes.push_back("Completed \"" + target->title() + "\" first (" +
                            std::to_string(target->estimatedDurationMinutes()) + " min consumed).");
                    }
                }
                break;
            case HypotheticalType::SKIP_TASK:
                if (hyp.targetTaskId.has_value()) {
                    Task* target = findMutable(tasksCopy, *hyp.targetTaskId);
                    if (target) {
                        target->markCompleted(stateCopy.currentTime());
                        outcome.impactNotes.push_back("\"" + target->title() + "\" skipped for this simulation.");
                    }
                }
                break;
        }

        outcome.simulatedAvailableMinutes = computedAvailable;
        DecisionResult res = engine.evaluate(tasksCopy, stateCopy);
        outcome.recommendation = res.recommendation;
        return outcome;
    }

private:
    static Task* findMutable(std::vector<Task>& tasks, int id) {
        for (auto& t : tasks) if (t.id() == id) return &t;
        return nullptr;
    }
};

// ============================================================================
// 8. UI Layer: InputHandler and ConsoleInterface
// ============================================================================

struct ReadDateResult {
    bool cancelled;
    std::optional<TimePoint> value;
};

class InputHandler {
public:
    std::optional<std::string> readRawLine(const std::string& prompt) const {
        std::cout << prompt;
        std::string line;
        if (!std::getline(std::cin, line)) {
            std::cin.clear();
            return std::nullopt;
        }
        if (line.size() > 200) {
            line.resize(200);
            std::cout << "[WARN] Input truncated to 200 characters.\n";
        }
        if (line == "q" || line == "Q") return std::nullopt;
        return line;
    }

    std::optional<int> readInt(const std::string& prompt, int min, int max) const {
        while (true) {
            auto line = readRawLine(prompt);
            if (!line) return std::nullopt;
            try {
                std::size_t consumed = 0;
                int val = std::stoi(*line, &consumed);
                if (consumed != line->size() || val < min || val > max) {
                    std::cout << "[ERROR] Enter a whole number between " << min << " and " << max << ".\n";
                    continue;
                }
                return val;
            } catch (...) {
                std::cout << "[ERROR] Enter a whole number between " << min << " and " << max << ".\n";
            }
        }
    }

    std::optional<std::string> readNonEmptyString(const std::string& prompt) const {
        while (true) {
            auto line = readRawLine(prompt);
            if (!line) return std::nullopt;
            if (line->empty()) {
                std::cout << "[ERROR] This field cannot be empty.\n";
                continue;
            }
            return line;
        }
    }

    std::optional<std::string> readOptionalString(const std::string& prompt) const {
        return readRawLine(prompt);
    }

    ReadDateResult readDate(const std::string& prompt, bool allowBlank, bool rejectPast) const {
        while (true) {
            auto line = readRawLine(prompt);
            if (!line) return ReadDateResult{true, std::nullopt};
            if (line->empty()) {
                if (allowBlank) return ReadDateResult{false, std::nullopt};
                std::cout << "[ERROR] A date is required (YYYY-MM-DD).\n";
                continue;
            }

            int y = 0, m = 0, d = 0;
            char dash1 = 0, dash2 = 0;
            std::istringstream iss(*line);
            iss >> y >> dash1 >> m >> dash2 >> d;
            if (iss.fail() || dash1 != '-' || dash2 != '-') {
                std::cout << "[ERROR] Enter a date in YYYY-MM-DD format.\n";
                continue;
            }

            std::tm tm{};
            tm.tm_year = y - 1900;
            tm.tm_mon = m - 1;
            tm.tm_mday = d;
            tm.tm_hour = 23;
            tm.tm_min = 59;
            tm.tm_sec = 0;
            tm.tm_isdst = -1;
            std::tm check = tm;
            std::time_t t = std::mktime(&check);
            if (t == -1 || check.tm_year != tm.tm_year || check.tm_mon != tm.tm_mon || check.tm_mday != tm.tm_mday) {
                std::cout << "[ERROR] That is not a real calendar date.\n";
                continue;
            }

            TimePoint deadline = std::chrono::system_clock::from_time_t(t);
            if (rejectPast && deadline < std::chrono::system_clock::now()) {
                std::cout << "[ERROR] Deadline cannot be in the past.\n";
                continue;
            }
            return ReadDateResult{false, deadline};
        }
    }

    bool confirm(const std::string& prompt) const {
        while (true) {
            auto line = readRawLine(prompt + " (y/n): ");
            if (!line) return false;
            std::string u = toUpper(*line);
            if (u == "Y" || u == "YES") return true;
            if (u == "N" || u == "NO") return false;
            std::cout << "[ERROR] Please answer y or n.\n";
        }
    }

    std::optional<TaskCategory> readCategory(const std::string& prompt) const {
        while (true) {
            auto line = readRawLine(prompt);
            if (!line) return std::nullopt;
            try { return taskCategoryFromString(toUpper(*line)); }
            catch (...) { std::cout << "[ERROR] Enter one of ACADEMIC, PERSONAL, WORK, EMERGENCY.\n"; }
        }
    }

    std::optional<Priority> readPriority(const std::string& prompt) const {
        while (true) {
            auto line = readRawLine(prompt);
            if (!line) return std::nullopt;
            try { return priorityFromString(toUpper(*line)); }
            catch (...) { std::cout << "[ERROR] Enter one of LOW, MEDIUM, HIGH.\n"; }
        }
    }

    std::optional<EnergyLevel> readEnergyLevel(const std::string& prompt) const {
        while (true) {
            auto line = readRawLine(prompt);
            if (!line) return std::nullopt;
            try { return energyLevelFromString(toUpper(*line)); }
            catch (...) { std::cout << "[ERROR] Enter one of LOW, MEDIUM, HIGH.\n"; }
        }
    }

private:
    static std::string toUpper(std::string s) {
        for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return s;
    }
};

class ConsoleInterface {
public:
    explicit ConsoleInterface(const InputHandler& input) : input_(input) {}

    void showDashboard(const UserState* state, std::size_t taskCount, int urgentCount, int highRiskCount) const {
        std::cout << "==========================================================\n";
        std::cout << " J.A.R.V.I.S. — Personal Decision Intelligence System\n";
        std::cout << "==========================================================\n";
        if (state) {
            std::cout << " Energy: " << state->energy() << "%   Stress: " << state->stress()
                      << "%   Time: " << state->availableTimeMinutes() << " min   Battery: "
                      << state->batteryPercent() << "%\n";
        } else {
            std::cout << " Energy: --   Stress: --   Time: -- min   Battery: --\n";
        }
        std::cout << " Tasks: " << taskCount << "   Urgent: " << urgentCount
                  << "   High-Risk: " << highRiskCount << "\n";
        std::cout << "----------------------------------------------------------\n";
    }

    void showMainMenu() const {
        std::cout << " [1] Manage Tasks\n"
                     " [2] Update Current State\n"
                     " [3] Ask JARVIS — What Should I Do?\n"
                     " [4] Workload Analysis\n"
                     " [5] Conflict Analysis\n"
                     " [6] What-If Simulator\n"
                     " [7] Decision History\n"
                     " [8] Settings\n"
                     " [9] Exit\n"
                     "----------------------------------------------------------\n";
    }

    int readMenuChoice(int minChoice, int maxChoice) const {
        auto choice = input_.readInt("Enter choice: ", minChoice, maxChoice);
        return choice.value_or(maxChoice);
    }

    void renderRecommendation(const Recommendation& rec) const {
        std::cout << "-- Ask JARVIS --\n";
        if (!rec.hasRecommendation) {
            std::cout << "No eligible tasks right now. Consider adding one or freeing up time/energy.\n";
            return;
        }
        std::cout << "Recommended Action : " << rec.taskTitle << "\n";
        std::cout << "Decision Score      : " << static_cast<int>(rec.decisionScore + 0.5) << " / 100\n";
        std::cout << "Reasoning           : " << rec.explanationSentence << "\n";
        std::cout << "Risk if Delayed     : " << toString(rec.riskIfDelayed) << "\n";
        for (const auto& alt : rec.alternatives) {
            std::cout << "Alternative         : " << alt.title << " (Score " << static_cast<int>(alt.score + 0.5) << ")\n";
        }
        for (const auto& w : rec.warnings) {
            std::cout << "[WARN] " << w << "\n";
        }
    }

    void renderDetailedBreakdown(const TaskEvaluation& eval) const {
        std::cout << "-- Detailed Analysis: " << eval.title << " --\n";
        std::cout << std::left << std::setw(24) << "Rule" << std::setw(10) << "Score" << "Explanation\n";
        static const char* names[] = {"Deadline", "Priority", "Importance", "Time", "Energy", "Battery", "Emergency"};
        for (std::size_t i = 0; i < eval.ruleResults.size() && i < 7; ++i) {
            std::cout << std::left << std::setw(24) << names[i] << std::setw(10)
                      << static_cast<int>(eval.ruleResults[i].scoreContribution)
                      << eval.ruleResults[i].explanation << "\n";
        }
        std::cout << "Total Score: " << static_cast<int>(eval.score + 0.5) << " / 100    Risk: "
                  << toString(eval.risk) << "\n";
    }

    void renderTaskList(const std::vector<const Task*>& tasks) const {
        if (tasks.empty()) {
            std::cout << "(no tasks)\n";
            return;
        }
        for (const Task* t : tasks) {
            std::cout << *t;
            if (t->deadline().has_value()) std::cout << " due " << formatDate(*t->deadline());
            std::cout << "\n";
        }
    }

    void renderConflicts(const std::vector<Conflict>& conflicts) const {
        if (conflicts.empty()) {
            std::cout << "[OK] No active conflicts.\n";
            return;
        }
        std::vector<Conflict> sorted = conflicts;
        std::stable_sort(sorted.begin(), sorted.end(), [](const Conflict& a, const Conflict& b) {
            return a.severity > b.severity;
        });
        for (const auto& c : sorted) {
            std::cout << "[" << toString(c.severity) << "] " << toString(c.type) << ": " << c.message << "\n";
        }
    }

    void renderWorkload(const WorkloadReport& report) const {
        std::cout << "Total Pending Work : " << report.totalPendingMinutes << " minutes\n";
        std::cout << "Available Time     : " << report.availableMinutes << " minutes\n";
        std::cout << "Deadline Risk      : " << report.highRiskDeadlineCount << " tasks HIGH, "
                  << report.mediumRiskDeadlineCount << " task(s) MEDIUM\n";
        std::cout << "Workload Status    : " << toString(report.status) << "\n";
        std::cout << "Suggested Action   : " << report.suggestedAction << "\n";
    }

    void renderHistory(const std::vector<HistoryEntry>& entries) const {
        if (entries.empty()) {
            std::cout << "(no decision history yet)\n";
            return;
        }
        for (const auto& e : entries) {
            std::cout << formatDate(e.timestamp) << "  #" << e.taskId << " " << e.taskTitle
                      << "  score=" << static_cast<int>(e.score) << "  risk=" << e.risk
                      << "  strategy=" << e.strategyUsed << "\n";
        }
    }

    void renderComparison(const Recommendation& current, int currentAvailableMinutes,
                          const SimulationOutcome& sim) const {
        std::cout << "CURRENT\n";
        std::cout << "  Recommended Task : " << (current.hasRecommendation ? current.taskTitle : "(none)") << "\n";
        std::cout << "  Risk             : " << (current.hasRecommendation ? toString(current.riskIfDelayed) : "-") << "\n";
        std::cout << "  Available Time   : " << currentAvailableMinutes << " min\n\n";

        std::cout << "SIMULATED\n";
        std::cout << "  Remaining Time   : " << sim.simulatedAvailableMinutes << " min"
                  << (sim.simulatedAvailableMinutes < 0 ? " (deficit)" : "") << "\n";
        std::cout << "  Recommended Task : " << (sim.recommendation.hasRecommendation ? sim.recommendation.taskTitle : "(none)") << "\n";
        std::cout << "  Risk             : " << (sim.recommendation.hasRecommendation ? toString(sim.recommendation.riskIfDelayed) : "-") << "\n";

        bool changed = (current.hasRecommendation != sim.recommendation.hasRecommendation) ||
                       (current.hasRecommendation && sim.recommendation.hasRecommendation &&
                        current.taskId != sim.recommendation.taskId);
        std::cout << "  Recommendation   : " << (changed ? "CHANGED" : "UNCHANGED") << "\n\n";

        if (!sim.impactNotes.empty()) {
            std::cout << "Impact:\n";
            for (const auto& note : sim.impactNotes) std::cout << "  - " << note << "\n";
        }
        std::cout << "Conclusion: The simulated decision is "
                  << (changed ? "NOT recommended (it changes your plan)." : "consistent with your current plan.") << "\n";
    }

    std::optional<Task> promptNewTask(int id) const {
        auto title = input_.readNonEmptyString("Title: ");
        if (!title) return std::nullopt;
        auto description = input_.readOptionalString("Description (optional): ");
        if (!description) return std::nullopt;
        auto category = input_.readCategory("Category (ACADEMIC/PERSONAL/WORK/EMERGENCY): ");
        if (!category) return std::nullopt;
        auto priority = input_.readPriority("Priority (LOW/MEDIUM/HIGH): ");
        if (!priority) return std::nullopt;
        auto importance = input_.readInt("Importance (0-100): ", 0, 100);
        if (!importance) return std::nullopt;
        auto dateResult = input_.readDate("Deadline (YYYY-MM-DD or blank): ", true, true);
        if (dateResult.cancelled) return std::nullopt;
        auto duration = input_.readInt("Estimated duration (min): ", 1, 100000);
        if (!duration) return std::nullopt;
        auto difficulty = input_.readInt("Difficulty (0-100): ", 0, 100);
        if (!difficulty) return std::nullopt;
        auto energy = input_.readEnergyLevel("Energy required (LOW/MEDIUM/HIGH): ");
        if (!energy) return std::nullopt;
        bool laptop = input_.confirm("Requires laptop?");

        try {
            return Task(id, *title, *description, *category, *priority, *importance, dateResult.value,
                        *duration, *difficulty, *energy, laptop, {}, {}, TaskStatus::PENDING,
                        std::chrono::system_clock::now(), std::nullopt);
        } catch (const InvalidTaskException& e) {
            printMessage("ERROR", e.what());
            return std::nullopt;
        }
    }

    bool promptEditTask(Task& task) const {
        std::cout << "(leave blank to keep current value)\n";
        auto title = input_.readOptionalString("Title [" + task.title() + "]: ");
        if (!title) return false;
        if (!title->empty()) {
            try { task.setTitle(*title); } catch (const InvalidTaskException& e) { printMessage("ERROR", e.what()); }
        }
        auto priority = input_.readOptionalString("Priority [" + toString(task.priority()) + "]: ");
        if (!priority) return false;
        if (!priority->empty()) {
            try { task.setPriority(priorityFromString(*priority)); } catch (...) {
                printMessage("ERROR", "Invalid priority; kept previous value.");
            }
        }
        auto durationStr = input_.readOptionalString("Duration minutes [" + std::to_string(task.estimatedDurationMinutes()) + "]: ");
        if (!durationStr) return false;
        if (!durationStr->empty()) {
            try { task.setEstimatedDurationMinutes(std::stoi(*durationStr)); } catch (const std::exception& e) {
                printMessage("ERROR", e.what());
            }
        }
        auto importanceStr = input_.readOptionalString("Importance 0-100 [" + std::to_string(task.importance()) + "]: ");
        if (!importanceStr) return false;
        if (!importanceStr->empty()) {
            try { task.setImportance(std::stoi(*importanceStr)); } catch (const std::exception& e) {
                printMessage("ERROR", e.what());
            }
        }
        auto difficultyStr = input_.readOptionalString("Difficulty 0-100 [" + std::to_string(task.difficulty()) + "]: ");
        if (!difficultyStr) return false;
        if (!difficultyStr->empty()) {
            try { task.setDifficulty(std::stoi(*difficultyStr)); } catch (const std::exception& e) {
                printMessage("ERROR", e.what());
            }
        }
        auto energyStr = input_.readOptionalString("Energy required LOW/MEDIUM/HIGH [" + toString(task.energyRequired()) + "]: ");
        if (!energyStr) return false;
        if (!energyStr->empty()) {
            try { task.setEnergyRequired(energyLevelFromString(*energyStr)); } catch (...) {
                printMessage("ERROR", "Invalid energy level; kept previous value.");
            }
        }
        std::string deadlinePrompt = "Deadline YYYY-MM-DD [" +
            (task.deadline().has_value() ? std::string("set") : std::string("none")) + ", blank=keep, 'clear' to remove]: ";
        auto deadlineRaw = input_.readOptionalString(deadlinePrompt);
        if (!deadlineRaw) return false;
        if (*deadlineRaw == "clear") {
            task.setDeadline(std::nullopt);
        } else if (!deadlineRaw->empty()) {
            auto dateResult = input_.readDate("Confirm deadline (YYYY-MM-DD): ", false, false);
            if (!dateResult.cancelled) task.setDeadline(dateResult.value);
        }
        return true;
    }

    std::optional<UserState> promptUserState(const UserState& previous) const {
        auto energy = input_.readInt("Energy (0-100): ", 0, 100);
        if (!energy) return std::nullopt;
        auto stress = input_.readInt("Stress (0-100): ", 0, 100);
        if (!stress) return std::nullopt;
        auto time = input_.readInt("Available time (min): ", 0, 100000);
        if (!time) return std::nullopt;
        auto battery = input_.readInt("Battery (0-100): ", 0, 100);
        if (!battery) return std::nullopt;
        return UserState(*energy, *stress, *time, *battery, std::chrono::system_clock::now(), std::nullopt, previous.resourceTags());
    }

    void printMessage(const std::string& prefix, const std::string& text) const {
        std::cout << "[" << prefix << "] " << text << "\n";
    }

    static std::string formatDate(TimePoint tp) {
        std::time_t t = std::chrono::system_clock::to_time_t(tp);
        std::tm tmv{};
#if defined(_WIN32)
        localtime_s(&tmv, &t);
#else
        localtime_r(&t, &tmv);
#endif
        std::ostringstream oss;
        oss << std::put_time(&tmv, "%Y-%m-%d");
        return oss.str();
    }

private:
    const InputHandler& input_;
};

// ============================================================================
// 9. User Profile & App Controller
// ============================================================================

class User {
public:
    explicit User(std::string name) : name_(std::move(name)) {}
    const std::string& name() const { return name_; }
    TaskManager& taskManager() { return taskManager_; }
    const TaskManager& taskManager() const { return taskManager_; }
    Settings& settings() { return settings_; }
    const Settings& settings() const { return settings_; }
    bool hasState() const { return state_.has_value(); }
    const UserState& state() const { return *state_; }
    void setState(UserState state) { state_ = std::move(state); }
private:
    std::string name_;
    TaskManager taskManager_;
    Settings settings_;
    std::optional<UserState> state_;
};

class JarvisApp {
public:
    explicit JarvisApp(std::string dataDirectory = "data")
        : dataDir_(std::move(dataDirectory)),
          tasksPath_(dataDir_ + "/tasks.csv"),
          userStatePath_(dataDir_ + "/user_state.txt"),
          historyPath_(dataDir_ + "/history.csv"),
          settingsPath_(dataDir_ + "/settings.txt"),
          console_(inputHandler_),
          user_("Local User") {}

    void run() {
        loadAll();

        while (running_) {
            std::size_t taskCount = user_.taskManager().size();
            int urgent = 0, highRisk = 0;
            if (user_.hasState()) {
                DecisionResult result = evaluateNow();
                for (const auto& eval : result.rankedEligible) {
                    if (eval.ruleResults[0].scoreContribution >= 80.0) ++urgent;
                    if (eval.risk == RiskLevel::HIGH || eval.risk == RiskLevel::CRITICAL) ++highRisk;
                }
            }
            console_.showDashboard(user_.hasState() ? &user_.state() : nullptr, taskCount, urgent, highRisk);
            console_.showMainMenu();
            int choice = console_.readMenuChoice(1, 9);

            switch (choice) {
                case 1: handleManageTasks(); break;
                case 2: handleUpdateState(); break;
                case 3: handleAskJarvis(); break;
                case 4: handleWorkloadAnalysis(); break;
                case 5: handleConflictAnalysis(); break;
                case 6: handleWhatIf(); break;
                case 7: handleHistory(); break;
                case 8: handleSettings(); break;
                case 9:
                default:
                    saveTasksAndState();
                    console_.printMessage("OK", "All data saved. Goodbye.");
                    running_ = false;
                    break;
            }
            std::cout << "\n";
        }
    }

private:
    std::string dataDir_;
    std::string tasksPath_;
    std::string userStatePath_;
    std::string historyPath_;
    std::string settingsPath_;

    FileManager fileManager_;
    InputHandler inputHandler_;
    ConsoleInterface console_;
    User user_;
    HistoryManager historyManager_;
    DecisionEngine engine_;
    WhatIfSimulator simulator_;
    bool running_ = true;

    void applyStrategyFromSettings() {
        if (user_.settings().strategyName == "DeadlineFocused") {
            engine_.setStrategy(std::make_unique<DeadlineFocusedStrategy>());
        } else {
            engine_.setStrategy(std::make_unique<BalancedStrategy>());
        }
    }

    void loadAll() {
        fileManager_.ensureDataDirectory(dataDir_);
        Settings settings = fileManager_.loadSettings(settingsPath_);
        user_.settings() = settings;
        applyStrategyFromSettings();

        UserState state = fileManager_.loadUserState(userStatePath_);
        user_.setState(state);

        int skipped = 0;
        std::vector<Task> tasks = fileManager_.loadTasks(tasksPath_, 1, &skipped);
        int nextId = 1;
        for (const auto& t : tasks) nextId = std::max(nextId, t.id() + 1);

        try {
            checkForCircularDependencies(tasks);
        } catch (const DependencyException& e) {
            console_.printMessage("WARN", std::string(e.what()) + " It will be excluded from recommendations until fixed.");
        }

        user_.taskManager().replaceAll(std::move(tasks), nextId);
        if (skipped > 0) {
            console_.printMessage("WARN", "Skipped " + std::to_string(skipped) + " corrupted task record(s).");
        }
        historyManager_.loadAll(fileManager_.loadHistory(historyPath_));
    }

    void saveTasksAndState() {
        fileManager_.saveTasks(tasksPath_, user_.taskManager().raw());
        if (user_.hasState()) {
            fileManager_.saveUserState(userStatePath_, user_.state());
        }
    }

    DecisionResult evaluateNow() const {
        static const UserState kFallback(0, 0, 0, 0, std::chrono::system_clock::now());
        const UserState& state = user_.hasState() ? user_.state() : kFallback;
        return engine_.evaluate(user_.taskManager().raw(), state);
    }

    void handleManageTasks() {
        std::cout << "-- Manage Tasks --\n"
                     "[1] Add [2] Edit [3] Delete [4] Complete/Reopen [5] Search\n"
                     "[6] List All [7] Filter [8] Sort [9] Back\n";
        int choice = console_.readMenuChoice(1, 9);
        switch (choice) {
            case 1: handleAddTask(); break;
            case 2: handleEditTask(); break;
            case 3: handleDeleteTask(); break;
            case 4: handleCompleteReopen(); break;
            case 5: handleSearchTasks(); break;
            case 6: handleListTasks(); break;
            case 7: handleFilterTasks(); break;
            case 8: handleSortTasks(); break;
            default: break;
        }
    }

    void handleFilterTasks() {
        std::cout << "[1] By Category [2] By Status\n";
        int choice = console_.readMenuChoice(1, 2);
        if (choice == 1) {
            auto cat = inputHandler_.readCategory("Category (ACADEMIC/PERSONAL/WORK/EMERGENCY): ");
            if (!cat) return;
            console_.renderTaskList(user_.taskManager().filterByCategory(*cat));
        } else {
            std::cout << "[1] PENDING [2] COMPLETED [3] BLOCKED\n";
            int s = console_.readMenuChoice(1, 3);
            TaskStatus status = s == 1 ? TaskStatus::PENDING : s == 2 ? TaskStatus::COMPLETED : TaskStatus::BLOCKED;
            console_.renderTaskList(user_.taskManager().filterByStatus(status));
        }
    }

    void handleSortTasks() {
        std::cout << "[1] By Deadline [2] By Priority\n";
        int choice = console_.readMenuChoice(1, 2);
        SortKey key = choice == 1 ? SortKey::DEADLINE : SortKey::PRIORITY;
        console_.renderTaskList(user_.taskManager().sortedBy(key));
    }

    void handleAddTask() {
        int id = user_.taskManager().nextId();
        auto task = console_.promptNewTask(id);
        if (!task) {
            console_.printMessage("WARN", "Add Task cancelled.");
            return;
        }
        user_.taskManager().addTask(std::move(*task));
        saveTasksAndState();
        console_.printMessage("OK", "Task #" + std::to_string(id) + " added.");
    }

    void handleEditTask() {
        auto id = inputHandler_.readInt("Task id to edit: ", 1, 1000000);
        if (!id) return;
        Task* task = user_.taskManager().findById(*id);
        if (!task) {
            console_.printMessage("ERROR", "No task with that id.");
            return;
        }
        if (console_.promptEditTask(*task)) {
            saveTasksAndState();
            console_.printMessage("OK", "Task #" + std::to_string(*id) + " updated.");
        }
    }

    void handleDeleteTask() {
        auto id = inputHandler_.readInt("Task id to delete: ", 1, 1000000);
        if (!id) return;
        Task* task = user_.taskManager().findById(*id);
        if (!task) {
            console_.printMessage("ERROR", "No task with that id.");
            return;
        }
        if (!inputHandler_.confirm("Delete \"" + task->title() + "\"?")) {
            console_.printMessage("WARN", "Delete cancelled.");
            return;
        }
        user_.taskManager().deleteTask(*id);
        saveTasksAndState();
        console_.printMessage("OK", "Task #" + std::to_string(*id) + " deleted.");
    }

    void handleCompleteReopen() {
        auto id = inputHandler_.readInt("Task id: ", 1, 1000000);
        if (!id) return;
        Task* task = user_.taskManager().findById(*id);
        if (!task) {
            console_.printMessage("ERROR", "No task with that id.");
            return;
        }
        if (task->status() == TaskStatus::COMPLETED) {
            user_.taskManager().reopen(*id);
            console_.printMessage("OK", "Task #" + std::to_string(*id) + " reopened.");
        } else {
            user_.taskManager().markComplete(*id, std::chrono::system_clock::now());
            console_.printMessage("OK", "Task #" + std::to_string(*id) + " marked COMPLETED.");
        }
        saveTasksAndState();
    }

    void handleSearchTasks() {
        auto query = inputHandler_.readOptionalString("Search title substring: ");
        if (!query) return;
        auto matches = user_.taskManager().findByTitle(*query);
        std::vector<const Task*> constMatches(matches.begin(), matches.end());
        console_.renderTaskList(constMatches);
    }

    void handleListTasks() {
        console_.renderTaskList(user_.taskManager().sortedBy(SortKey::DEADLINE));
    }

    void handleUpdateState() {
        auto state = console_.promptUserState(user_.hasState() ? user_.state()
                                                                 : UserState(50, 50, 60, 100, std::chrono::system_clock::now()));
        if (!state) {
            console_.printMessage("WARN", "State update cancelled.");
            return;
        }
        user_.setState(*state);
        saveTasksAndState();
        console_.printMessage("OK", "State updated.");
    }

    void handleAskJarvis() {
        if (!user_.hasState()) {
            console_.printMessage("ERROR", "Update your current state first (option 2).");
            return;
        }
        std::cout << "-- Ask JARVIS --\n"
                     "[1] Quick Recommendation [2] Detailed Score Breakdown [3] Alternatives [4] Back\n";
        int choice = console_.readMenuChoice(1, 4);

        DecisionResult result = evaluateNow();
        if (choice == 2 && !result.rankedEligible.empty()) {
            console_.renderDetailedBreakdown(result.rankedEligible.front());
        } else {
            console_.renderRecommendation(result.recommendation);
        }

        if (result.recommendation.hasRecommendation) {
            HistoryEntry entry;
            entry.timestamp = std::chrono::system_clock::now();
            entry.taskId = result.recommendation.taskId;
            entry.taskTitle = result.recommendation.taskTitle;
            entry.score = result.recommendation.decisionScore;
            entry.risk = toString(result.recommendation.riskIfDelayed);
            entry.strategyUsed = engine_.strategyName();
            historyManager_.record(entry);
            fileManager_.appendHistory(historyPath_, entry);
        }
    }

    void handleWorkloadAnalysis() {
        if (!user_.hasState()) {
            console_.printMessage("ERROR", "Update your current state first (option 2).");
            return;
        }
        auto pending = user_.taskManager().pending();
        WorkloadReport report = analyzeWorkload(pending, user_.state());
        console_.renderWorkload(report);
    }

    void handleConflictAnalysis() {
        if (!user_.hasState()) {
            console_.printMessage("ERROR", "Update your current state first (option 2).");
            return;
        }
        DecisionResult result = evaluateNow();
        console_.renderConflicts(result.conflicts);
    }

    void handleWhatIf() {
        if (!user_.hasState()) {
            console_.printMessage("ERROR", "Update your current state first (option 2).");
            return;
        }
        std::cout << "-- What-If Simulator --\n"
                     "[1] Change State [2] Delay Task [3] Complete-Task-First [4] Skip Task [5] Back\n";
        int choice = console_.readMenuChoice(1, 5);
        if (choice == 5) return;

        Hypothetical hyp;
        if (choice == 1) {
            hyp.type = HypotheticalType::CHANGE_STATE;
            auto s = console_.promptUserState(user_.state());
            if (!s) return;
            hyp.newState = *s;
        } else if (choice == 2) {
            hyp.type = HypotheticalType::DELAY_TASK;
            auto id = inputHandler_.readInt("Task id to delay: ", 1, 1000000);
            if (!id) return;
            hyp.targetTaskId = *id;
        } else if (choice == 3) {
            hyp.type = HypotheticalType::COMPLETE_TASK_FIRST;
            auto id = inputHandler_.readInt("Task id to complete first: ", 1, 1000000);
            if (!id) return;
            hyp.targetTaskId = *id;
        } else if (choice == 4) {
            hyp.type = HypotheticalType::SKIP_TASK;
            auto id = inputHandler_.readInt("Task id to skip: ", 1, 1000000);
            if (!id) return;
            hyp.targetTaskId = *id;
        } else {
            return;
        }

        DecisionResult current = evaluateNow();
        SimulationOutcome outcome = simulator_.run(user_.taskManager().raw(), user_.state(), hyp, engine_);
        console_.renderComparison(current.recommendation, user_.state().availableTimeMinutes(), outcome);
    }

    void handleHistory() {
        console_.renderHistory(historyManager_.list());
    }

    void handleSettings() {
        std::cout << "Current strategy: " << user_.settings().strategyName << "\n";
        std::cout << "[1] Balanced [2] DeadlineFocused [3] Back\n";
        int choice = console_.readMenuChoice(1, 3);
        if (choice == 1) user_.settings().strategyName = "Balanced";
        else if (choice == 2) user_.settings().strategyName = "DeadlineFocused";
        else return;
        applyStrategyFromSettings();
        fileManager_.saveSettings(settingsPath_, user_.settings());
        console_.printMessage("OK", "Strategy set to " + user_.settings().strategyName + ".");
    }

    static void checkForCircularDependencies(const std::vector<Task>& tasks) {
        DependencyRule rule(tasks);
        for (const Task& task : tasks) {
            RuleResult result = rule.evaluate(task, UserState(0, 0, 0, 0, std::chrono::system_clock::now()));
            if (result.blocking && result.explanation.find("Circular") != std::string::npos) {
                throw DependencyException("Circular dependency detected involving task #" +
                                           std::to_string(task.id()) + " (" + task.title() + ").");
            }
        }
    }
};

// ============================================================================
// 10. Built-in Self Tests (Runs when invoked with --test)
// ============================================================================

namespace test {

inline int runUnitTests() {
    int passed = 0, failed = 0;
    auto test = [&](const std::string& name, auto fn) {
        try {
            fn();
            std::cout << "[PASS] " << name << "\n";
            ++passed;
        } catch (const std::exception& e) {
            std::cout << "[FAIL] " << name << " -- " << e.what() << "\n";
            ++failed;
        }
    };

    auto check = [](bool cond, const std::string& msg = "assertion failed") {
        if (!cond) throw std::runtime_error(msg);
    };

    // Task & TaskManager
    test("Task_InvalidCtor", [&]() {
        bool threw = false;
        try { Task(1, "", "", TaskCategory::ACADEMIC, Priority::LOW, 50, std::nullopt, 10, 10, EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING, std::chrono::system_clock::now(), std::nullopt); }
        catch (const InvalidTaskException&) { threw = true; }
        check(threw);
    });

    test("Task_MarkCompletedAndReopen", [&]() {
        Task t(1, "T", "", TaskCategory::ACADEMIC, Priority::LOW, 50, std::nullopt, 10, 10, EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING, std::chrono::system_clock::now(), std::nullopt);
        t.markCompleted(std::chrono::system_clock::now());
        check(t.status() == TaskStatus::COMPLETED && t.completedAt().has_value());
        t.reopen();
        check(t.status() == TaskStatus::PENDING && !t.completedAt().has_value());
    });

    test("TaskManager_CRUD", [&]() {
        TaskManager tm;
        int id = tm.nextId();
        tm.addTask(Task(id, "Title", "", TaskCategory::ACADEMIC, Priority::HIGH, 80, std::nullopt, 30, 10, EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING, std::chrono::system_clock::now(), std::nullopt));
        check(tm.size() == 1);
        check(tm.findById(id) != nullptr);
        check(tm.deleteTask(id));
        check(tm.size() == 0);
    });

    // DeadlineRule
    test("DeadlineRule_Scoring", [&]() {
        UserState state(50, 50, 100, 100, std::chrono::system_clock::now());
        DeadlineRule rule;
        Task tDueToday(1, "T", "", TaskCategory::ACADEMIC, Priority::LOW, 50, state.currentTime() + std::chrono::hours(2), 10, 10, EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING, state.currentTime(), std::nullopt);
        check(rule.evaluate(tDueToday, state).scoreContribution == 95.0);

        Task tOverdue(2, "T", "", TaskCategory::ACADEMIC, Priority::LOW, 50, state.currentTime() - std::chrono::hours(24), 10, 10, EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING, state.currentTime(), std::nullopt);
        RuleResult rOverdue = rule.evaluate(tOverdue, state);
        check(rOverdue.scoreContribution == 100.0 && !rOverdue.passed);
    });

    // DependencyRule
    test("DependencyRule_CyclesAndIncomplete", [&]() {
        std::vector<Task> tasks;
        tasks.push_back(Task(1, "T1", "", TaskCategory::ACADEMIC, Priority::LOW, 50, std::nullopt, 10, 10, EnergyLevel::LOW, false, {}, {2}, TaskStatus::PENDING, std::chrono::system_clock::now(), std::nullopt));
        tasks.push_back(Task(2, "T2", "", TaskCategory::ACADEMIC, Priority::LOW, 50, std::nullopt, 10, 10, EnergyLevel::LOW, false, {}, {1}, TaskStatus::PENDING, std::chrono::system_clock::now(), std::nullopt));
        UserState state(50, 50, 100, 100, std::chrono::system_clock::now());
        DependencyRule depRule(tasks);
        check(depRule.evaluate(tasks[0], state).blocking);
    });

    // DecisionEngine
    test("DecisionEngine_Ranking", [&]() {
        UserState state(80, 10, 200, 100, std::chrono::system_clock::now());
        Task normal(1, "Normal", "", TaskCategory::PERSONAL, Priority::LOW, 10, std::nullopt, 20, 10, EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING, state.currentTime(), std::nullopt);
        Task emergency(2, "Emergency", "", TaskCategory::EMERGENCY, Priority::LOW, 10, std::nullopt, 20, 10, EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING, state.currentTime(), std::nullopt);
        DecisionEngine engine;
        DecisionResult res = engine.evaluate({normal, emergency}, state);
        check(res.recommendation.hasRecommendation);
        check(res.recommendation.taskId == 2);
    });

    // WhatIfSimulator
    test("WhatIfSimulator_PreservesRealData", [&]() {
        UserState state(50, 50, 100, 100, std::chrono::system_clock::now());
        Task t(1, "T", "", TaskCategory::ACADEMIC, Priority::HIGH, 80, state.currentTime() + std::chrono::hours(24), 30, 10, EnergyLevel::LOW, false, {}, {}, TaskStatus::PENDING, state.currentTime(), std::nullopt);
        DecisionEngine engine;
        WhatIfSimulator sim;
        Hypothetical hyp;
        hyp.type = HypotheticalType::DELAY_TASK;
        hyp.targetTaskId = 1;
        hyp.delayMinutes = 1440;
        sim.run({t}, state, hyp, engine);
        check(t.deadline().has_value());
    });

    std::cout << "\nResults: " << passed << " passed, " << failed << " failed.\n";
    return failed == 0 ? 0 : 1;
}

} // namespace test

} // namespace jarvis

// ============================================================================
// 11. Program Entry Point
// ============================================================================

int main(int argc, char* argv[]) {
    if (argc > 1 && std::string(argv[1]) == "--test") {
        return jarvis::test::runUnitTests();
    }

    try {
        jarvis::JarvisApp app;
        app.run();
    } catch (const jarvis::FileException& e) {
        std::cerr << "[ERROR] " << e.what() << "\n";
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "[ERROR] Unexpected failure: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
