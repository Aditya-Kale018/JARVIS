#pragma once

#include <optional>
#include <string>

#include "core/TaskManager.hpp"
#include "core/UserState.hpp"
#include "persistence/Settings.hpp"

namespace jarvis {

// Profile wrapper (PRD §26): owns UserState and TaskManager (composition).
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

} // namespace jarvis
