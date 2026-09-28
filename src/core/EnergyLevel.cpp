#include "core/EnergyLevel.hpp"

#include <stdexcept>

namespace jarvis {

std::string toString(EnergyLevel level) {
    switch (level) {
        case EnergyLevel::LOW: return "LOW";
        case EnergyLevel::MEDIUM: return "MEDIUM";
        case EnergyLevel::HIGH: return "HIGH";
    }
    return "LOW";
}

EnergyLevel energyLevelFromString(const std::string& text) {
    if (text == "LOW") return EnergyLevel::LOW;
    if (text == "MEDIUM") return EnergyLevel::MEDIUM;
    if (text == "HIGH") return EnergyLevel::HIGH;
    throw std::invalid_argument("Unknown EnergyLevel: " + text);
}

EnergyLevel energyTierFromValue(int value0to100) {
    if (value0to100 <= 33) return EnergyLevel::LOW;
    if (value0to100 <= 66) return EnergyLevel::MEDIUM;
    return EnergyLevel::HIGH;
}

} // namespace jarvis
