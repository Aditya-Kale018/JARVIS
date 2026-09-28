#pragma once

#include <chrono>
#include <optional>
#include <string>

#include "core/EnergyLevel.hpp"
#include "core/Priority.hpp"
#include "core/TaskCategory.hpp"

namespace jarvis {

using TimePoint = std::chrono::system_clock::time_point;

struct ReadDateResult {
    bool cancelled = false;
    std::optional<TimePoint> value; // nullopt (with cancelled=false) means "no deadline"
};

// Validated terminal input (PRD §26/§42). Every read loops until valid, or
// returns a cancellation signal on 'q' or EOF (Ctrl-D) so callers can abort
// the current operation cleanly instead of looping forever.
class InputHandler {
public:
    std::optional<int> readInt(const std::string& prompt, int min, int max);
    std::optional<std::string> readNonEmptyString(const std::string& prompt);
    std::optional<std::string> readOptionalString(const std::string& prompt);
    ReadDateResult readDate(const std::string& prompt, bool allowBlank, bool rejectPast);
    bool confirm(const std::string& prompt);

    std::optional<TaskCategory> readCategory(const std::string& prompt);
    std::optional<Priority> readPriority(const std::string& prompt);
    std::optional<EnergyLevel> readEnergyLevel(const std::string& prompt);

private:
    std::optional<std::string> readRawLine(const std::string& prompt);
};

} // namespace jarvis
