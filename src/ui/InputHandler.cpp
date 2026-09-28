#include "ui/InputHandler.hpp"

#include <cctype>
#include <ctime>
#include <iostream>
#include <sstream>

namespace jarvis {

namespace {
constexpr std::size_t kMaxLineLength = 200; // PRD §46

std::string toUpper(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}
} // namespace

std::optional<std::string> InputHandler::readRawLine(const std::string& prompt) {
    std::cout << prompt;
    std::string line;
    if (!std::getline(std::cin, line)) {
        std::cin.clear();
        return std::nullopt; // EOF (Ctrl-D): cancel current operation, PRD §42
    }
    if (line.size() > kMaxLineLength) {
        line.resize(kMaxLineLength);
        std::cout << "[WARN] Input truncated to " << kMaxLineLength << " characters.\n";
    }
    if (line == "q" || line == "Q") return std::nullopt;
    return line;
}

std::optional<int> InputHandler::readInt(const std::string& prompt, int min, int max) {
    while (true) {
        auto line = readRawLine(prompt);
        if (!line) return std::nullopt;
        try {
            std::size_t consumed = 0;
            int value = std::stoi(*line, &consumed);
            if (consumed != line->size()) throw std::invalid_argument("trailing characters");
            if (value < min || value > max) {
                std::cout << "[ERROR] Enter a whole number between " << min << " and " << max << ".\n";
                continue;
            }
            return value;
        } catch (const std::exception&) {
            std::cout << "[ERROR] Enter a whole number between " << min << " and " << max << ".\n";
        }
    }
}

std::optional<std::string> InputHandler::readNonEmptyString(const std::string& prompt) {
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

std::optional<std::string> InputHandler::readOptionalString(const std::string& prompt) {
    return readRawLine(prompt);
}

ReadDateResult InputHandler::readDate(const std::string& prompt, bool allowBlank, bool rejectPast) {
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

bool InputHandler::confirm(const std::string& prompt) {
    while (true) {
        auto line = readRawLine(prompt + " (y/n): ");
        if (!line) return false;
        std::string upper = toUpper(*line);
        if (upper == "Y" || upper == "YES") return true;
        if (upper == "N" || upper == "NO") return false;
        std::cout << "[ERROR] Please answer y or n.\n";
    }
}

std::optional<TaskCategory> InputHandler::readCategory(const std::string& prompt) {
    while (true) {
        auto line = readRawLine(prompt);
        if (!line) return std::nullopt;
        try {
            return taskCategoryFromString(toUpper(*line));
        } catch (const std::exception&) {
            std::cout << "[ERROR] Enter one of ACADEMIC, PERSONAL, WORK, EMERGENCY.\n";
        }
    }
}

std::optional<Priority> InputHandler::readPriority(const std::string& prompt) {
    while (true) {
        auto line = readRawLine(prompt);
        if (!line) return std::nullopt;
        try {
            return priorityFromString(toUpper(*line));
        } catch (const std::exception&) {
            std::cout << "[ERROR] Enter one of LOW, MEDIUM, HIGH.\n";
        }
    }
}

std::optional<EnergyLevel> InputHandler::readEnergyLevel(const std::string& prompt) {
    while (true) {
        auto line = readRawLine(prompt);
        if (!line) return std::nullopt;
        try {
            return energyLevelFromString(toUpper(*line));
        } catch (const std::exception&) {
            std::cout << "[ERROR] Enter one of LOW, MEDIUM, HIGH.\n";
        }
    }
}

} // namespace jarvis
