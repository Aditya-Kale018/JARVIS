#pragma once

#include <chrono>
#include <optional>
#include <set>
#include <string>

namespace jarvis {

using TimePoint = std::chrono::system_clock::time_point;

// Captures the user's live situation (PRD §10). Kept as a concrete value
// type with a validating constructor/validate() — no polymorphism needed
// since every field is a simple measurement, not a behaviour.
class UserState {
public:
    UserState(int energy,
               int stress,
               int availableTimeMinutes,
               int batteryPercent,
               TimePoint currentTime,
               std::optional<int> focusLevel = std::nullopt,
               std::set<std::string> resourceTags = {});

    int energy() const { return energy_; }
    int stress() const { return stress_; }
    int availableTimeMinutes() const { return availableTimeMinutes_; }
    int batteryPercent() const { return batteryPercent_; }
    TimePoint currentTime() const { return currentTime_; }
    int focusLevel() const { return focusLevel_.value_or(energy_); }
    const std::set<std::string>& resourceTags() const { return resourceTags_; }

    void setEnergy(int value);
    void setStress(int value);
    void setAvailableTimeMinutes(int value);
    void setBatteryPercent(int value);
    void setCurrentTime(TimePoint value) { currentTime_ = value; }

    // Throws InvalidTaskException-style validation via std::invalid_argument
    // if any field is out of its documented range (PRD §10).
    void validate() const;

private:
    int energy_;
    int stress_;
    int availableTimeMinutes_;
    int batteryPercent_;
    TimePoint currentTime_;
    std::optional<int> focusLevel_;
    std::set<std::string> resourceTags_;
};

} // namespace jarvis
