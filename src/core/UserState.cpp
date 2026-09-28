#include "core/UserState.hpp"

#include <stdexcept>

namespace jarvis {

namespace {
void checkRange(int value, int lo, int hi, const std::string& field) {
    if (value < lo || value > hi) {
        throw std::invalid_argument(field + " must be between " + std::to_string(lo) +
                                     " and " + std::to_string(hi) + ".");
    }
}
} // namespace

UserState::UserState(int energy,
                      int stress,
                      int availableTimeMinutes,
                      int batteryPercent,
                      TimePoint currentTime,
                      std::optional<int> focusLevel,
                      std::set<std::string> resourceTags)
    : energy_(energy),
      stress_(stress),
      availableTimeMinutes_(availableTimeMinutes),
      batteryPercent_(batteryPercent),
      currentTime_(currentTime),
      focusLevel_(focusLevel),
      resourceTags_(std::move(resourceTags)) {
    validate();
}

void UserState::setEnergy(int value) {
    checkRange(value, 0, 100, "energy");
    energy_ = value;
}

void UserState::setStress(int value) {
    checkRange(value, 0, 100, "stress");
    stress_ = value;
}

void UserState::setAvailableTimeMinutes(int value) {
    if (value < 0) {
        throw std::invalid_argument("availableTimeMinutes must be >= 0.");
    }
    availableTimeMinutes_ = value;
}

void UserState::setBatteryPercent(int value) {
    checkRange(value, 0, 100, "batteryPercent");
    batteryPercent_ = value;
}

void UserState::validate() const {
    checkRange(energy_, 0, 100, "energy");
    checkRange(stress_, 0, 100, "stress");
    if (availableTimeMinutes_ < 0) {
        throw std::invalid_argument("availableTimeMinutes must be >= 0.");
    }
    checkRange(batteryPercent_, 0, 100, "batteryPercent");
    if (focusLevel_.has_value()) {
        checkRange(*focusLevel_, 0, 100, "focusLevel");
    }
}

} // namespace jarvis
