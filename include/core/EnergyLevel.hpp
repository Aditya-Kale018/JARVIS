#pragma once

#include <string>

namespace jarvis {

enum class EnergyLevel { LOW, MEDIUM, HIGH };

std::string toString(EnergyLevel level);
EnergyLevel energyLevelFromString(const std::string& text);

// Maps a 0-100 energy/battery-style value onto a tier, consistent with how
// UserState.energy is compared against Task.energyRequired (PRD §17).
EnergyLevel energyTierFromValue(int value0to100);

} // namespace jarvis
