#pragma once

#include <string>
#include <vector>

namespace jarvis {

// Minimal, dependency-free CSV helper. Fields containing a comma, quote, or
// newline are wrapped in double quotes with "" escaping, matching common CSV
// convention while needing only <sstream>/<string> (PRD §31).
namespace csv {

std::string escapeField(const std::string& field);
std::vector<std::string> parseLine(const std::string& line);
std::string joinFields(const std::vector<std::string>& fields);

} // namespace csv
} // namespace jarvis
