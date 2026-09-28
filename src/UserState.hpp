#pragma once

#include <algorithm>
#include <chrono>

namespace jarvis {

using TimePoint = std::chrono::system_clock::time_point;

class UserState {
private:
    int energy_;            // 0 - 100%
    int stress_;            // 0 - 100%
    int availableTime_;     // in minutes
    int batteryPercent_;    // device battery 0 - 100%
    TimePoint currentTime_;

public:
    UserState(int energy = 70,
              int stress = 25,
              int availableTime = 90,
              int batteryPercent = 100,
              TimePoint currentTime = std::chrono::system_clock::now())
        : energy_(std::clamp(energy, 0, 100)),
          stress_(std::clamp(stress, 0, 100)),
          availableTime_(std::max(0, availableTime)),
          batteryPercent_(std::clamp(batteryPercent, 0, 100)),
          currentTime_(currentTime) {}

    int energy() const { return energy_; }
    int stress() const { return stress_; }
    int availableTime() const { return availableTime_; }
    int batteryPercent() const { return batteryPercent_; }
    TimePoint currentTime() const { return currentTime_; }

    void setEnergy(int val) { energy_ = std::clamp(val, 0, 100); }
    void setStress(int val) { stress_ = std::clamp(val, 0, 100); }
    void setAvailableTime(int val) { availableTime_ = std::max(0, val); }
    void setBatteryPercent(int val) { batteryPercent_ = std::clamp(val, 0, 100); }
    void setCurrentTime(TimePoint tp) { currentTime_ = tp; }
};

} // namespace jarvis
