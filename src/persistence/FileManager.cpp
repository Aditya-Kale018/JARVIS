#include "persistence/FileManager.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>

#include "core/Exceptions.hpp"
#include "persistence/Csv.hpp"

namespace jarvis {

namespace {

long long timeToEpoch(TimePoint tp) {
    return std::chrono::duration_cast<std::chrono::seconds>(tp.time_since_epoch()).count();
}

TimePoint epochToTime(long long seconds) {
    return TimePoint(std::chrono::seconds(seconds));
}

std::string joinInts(const std::vector<int>& values, char sep) {
    std::string result;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i > 0) result += sep;
        result += std::to_string(values[i]);
    }
    return result;
}

std::vector<int> splitInts(const std::string& text, char sep) {
    std::vector<int> result;
    if (text.empty()) return result;
    std::stringstream ss(text);
    std::string token;
    while (std::getline(ss, token, sep)) {
        if (!token.empty()) result.push_back(std::stoi(token));
    }
    return result;
}

std::string joinStrings(const std::set<std::string>& values, char sep) {
    std::string result;
    bool first = true;
    for (const auto& v : values) {
        if (!first) result += sep;
        result += v;
        first = false;
    }
    return result;
}

std::set<std::string> splitStrings(const std::string& text, char sep) {
    std::set<std::string> result;
    if (text.empty()) return result;
    std::stringstream ss(text);
    std::string token;
    while (std::getline(ss, token, sep)) {
        if (!token.empty()) result.insert(token);
    }
    return result;
}

} // namespace

void FileManager::ensureDataDirectory(const std::string& dataDir) const {
    std::filesystem::create_directories(dataDir);
}

std::vector<Task> FileManager::loadTasks(const std::string& path, int nextIdHint, int* skippedRows) const {
    std::vector<Task> tasks;
    if (skippedRows) *skippedRows = 0;

    std::ifstream in(path);
    if (!in.is_open()) {
        return tasks; // missing file => empty dataset, per PRD §32
    }

    std::string line;
    bool isHeader = true;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        if (isHeader) { isHeader = false; continue; }

        std::vector<std::string> f = csv::parseLine(line);
        if (f.size() != 16) {
            if (skippedRows) ++(*skippedRows);
            continue;
        }

        try {
            int id = std::stoi(f[0]);
            std::string title = f[1];
            std::string description = f[2];
            TaskCategory category = taskCategoryFromString(f[3]);
            Priority priority = priorityFromString(f[4]);
            int importance = std::stoi(f[5]);
            std::optional<TimePoint> deadline;
            if (!f[6].empty()) deadline = epochToTime(std::stoll(f[6]));
            int duration = std::stoi(f[7]);
            int difficulty = std::stoi(f[8]);
            EnergyLevel energyReq = energyLevelFromString(f[9]);
            bool requiresLaptop = f[10] == "1" || f[10] == "true";
            std::set<std::string> resources = splitStrings(f[11], ';');
            std::vector<int> dependsOn = splitInts(f[12], ';');
            TaskStatus status = taskStatusFromString(f[13]);
            TimePoint createdAt = f[14].empty() ? std::chrono::system_clock::now() : epochToTime(std::stoll(f[14]));
            std::optional<TimePoint> completedAt;
            if (!f[15].empty()) completedAt = epochToTime(std::stoll(f[15]));

            tasks.emplace_back(id, title, description, category, priority, importance, deadline,
                                duration, difficulty, energyReq, requiresLaptop, resources, dependsOn,
                                status, createdAt, completedAt);
        } catch (const std::exception&) {
            if (skippedRows) ++(*skippedRows);
            continue;
        }
    }
    (void)nextIdHint;
    return tasks;
}

void FileManager::saveTasks(const std::string& path, const std::vector<Task>& tasks) const {
    std::ofstream out(path, std::ios::trunc);
    if (!out.is_open()) {
        throw FileException("Could not open file for writing: " + path);
    }
    out << "id,title,description,category,priority,importance,deadline,durationMin,difficulty,"
           "energyReq,requiresLaptop,resources,dependsOn,status,createdAt,completedAt\n";
    for (const Task& t : tasks) {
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

UserState FileManager::loadUserState(const std::string& path) const {
    int energy = 50, stress = 50, availableTimeMinutes = 60, batteryPercent = 100;
    std::ifstream in(path);
    if (in.is_open()) {
        std::string line;
        while (std::getline(in, line)) {
            auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string key = line.substr(0, eq);
            std::string value = line.substr(eq + 1);
            try {
                if (key == "energy") energy = std::stoi(value);
                else if (key == "stress") stress = std::stoi(value);
                else if (key == "availableTimeMinutes") availableTimeMinutes = std::stoi(value);
                else if (key == "batteryPercent") batteryPercent = std::stoi(value);
            } catch (const std::exception&) {
                // Corrupted value: keep the default for this field.
            }
        }
    }
    return UserState(energy, stress, availableTimeMinutes, batteryPercent, std::chrono::system_clock::now());
}

void FileManager::saveUserState(const std::string& path, const UserState& state) const {
    std::ofstream out(path, std::ios::trunc);
    if (!out.is_open()) {
        throw FileException("Could not open file for writing: " + path);
    }
    out << "energy=" << state.energy() << "\n";
    out << "stress=" << state.stress() << "\n";
    out << "availableTimeMinutes=" << state.availableTimeMinutes() << "\n";
    out << "batteryPercent=" << state.batteryPercent() << "\n";
}

std::vector<HistoryEntry> FileManager::loadHistory(const std::string& path) const {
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
        } catch (const std::exception&) {
            continue;
        }
    }
    return entries;
}

void FileManager::appendHistory(const std::string& path, const HistoryEntry& entry) const {
    bool needsHeader = !std::filesystem::exists(path);
    std::ofstream out(path, std::ios::app);
    if (!out.is_open()) {
        throw FileException("Could not open file for writing: " + path);
    }
    if (needsHeader) {
        out << "timestamp,taskId,taskTitle,score,risk,strategyUsed\n";
    }
    std::vector<std::string> f;
    f.push_back(std::to_string(timeToEpoch(entry.timestamp)));
    f.push_back(std::to_string(entry.taskId));
    f.push_back(entry.taskTitle);
    f.push_back(std::to_string(entry.score));
    f.push_back(entry.risk);
    f.push_back(entry.strategyUsed);
    out << csv::joinFields(f) << "\n";
}

Settings FileManager::loadSettings(const std::string& path) const {
    Settings settings;
    std::ifstream in(path);
    if (in.is_open()) {
        std::string line;
        while (std::getline(in, line)) {
            auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string key = line.substr(0, eq);
            std::string value = line.substr(eq + 1);
            if (key == "strategy") settings.strategyName = value;
            else if (key == "colorEnabled") settings.colorEnabled = (value == "true" || value == "1");
        }
    }
    return settings;
}

void FileManager::saveSettings(const std::string& path, const Settings& settings) const {
    std::ofstream out(path, std::ios::trunc);
    if (!out.is_open()) {
        throw FileException("Could not open file for writing: " + path);
    }
    out << "strategy=" << settings.strategyName << "\n";
    out << "colorEnabled=" << (settings.colorEnabled ? "true" : "false") << "\n";
}

} // namespace jarvis
