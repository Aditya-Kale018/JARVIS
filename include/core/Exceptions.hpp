#pragma once

#include <stdexcept>
#include <string>

namespace jarvis {

// Thrown when constructing/mutating a Task with structurally invalid data
// (empty title, non-positive duration). This is a programmer/data-integrity
// error, not an expected user typo, per PRD §37.
class InvalidTaskException : public std::runtime_error {
public:
    explicit InvalidTaskException(const std::string& message)
        : std::runtime_error(message) {}
};

// Thrown when a requested file cannot be opened for read/write, per PRD §37.
class FileException : public std::runtime_error {
public:
    explicit FileException(const std::string& message)
        : std::runtime_error(message) {}
};

// Thrown when a circular dependency is detected in the task graph, per PRD §37.
class DependencyException : public std::runtime_error {
public:
    explicit DependencyException(const std::string& message)
        : std::runtime_error(message) {}
};

} // namespace jarvis
