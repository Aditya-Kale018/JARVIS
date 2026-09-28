#include "persistence/Csv.hpp"

namespace jarvis {
namespace csv {

std::string escapeField(const std::string& field) {
    bool needsQuoting = field.find_first_of(",\"\n") != std::string::npos;
    if (!needsQuoting) return field;
    std::string result = "\"";
    for (char ch : field) {
        if (ch == '"') result += "\"\"";
        else result += ch;
    }
    result += "\"";
    return result;
}

std::vector<std::string> parseLine(const std::string& line) {
    std::vector<std::string> fields;
    std::string current;
    bool inQuotes = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        char ch = line[i];
        if (inQuotes) {
            if (ch == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    current += '"';
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                current += ch;
            }
        } else {
            if (ch == '"') {
                inQuotes = true;
            } else if (ch == ',') {
                fields.push_back(current);
                current.clear();
            } else {
                current += ch;
            }
        }
    }
    fields.push_back(current);
    return fields;
}

std::string joinFields(const std::vector<std::string>& fields) {
    std::string result;
    for (std::size_t i = 0; i < fields.size(); ++i) {
        if (i > 0) result += ",";
        result += escapeField(fields[i]);
    }
    return result;
}

} // namespace csv
} // namespace jarvis
