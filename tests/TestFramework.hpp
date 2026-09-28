#pragma once

#include <functional>
#include <iostream>
#include <string>
#include <vector>

// Minimal, dependency-free test framework — consistent with the PRD's
// no-external-dependency build policy (no need to fetch GoogleTest).
namespace jarvis::test {

struct TestCase {
    std::string name;
    std::function<void()> fn;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> cases;
    return cases;
}

struct Registrar {
    Registrar(const std::string& name, std::function<void()> fn) {
        registry().push_back({name, std::move(fn)});
    }
};

struct AssertionFailure {
    std::string message;
};

inline void checkTrue(bool condition, const std::string& message) {
    if (!condition) throw AssertionFailure{message};
}

template <typename A, typename B>
void checkEqual(const A& actual, const B& expected, const std::string& label) {
    if (!(actual == expected)) {
        throw AssertionFailure{label};
    }
}

inline int runAll() {
    int passed = 0, failed = 0;
    for (auto& tc : registry()) {
        try {
            tc.fn();
            std::cout << "[PASS] " << tc.name << "\n";
            ++passed;
        } catch (const AssertionFailure& af) {
            std::cout << "[FAIL] " << tc.name << " -- " << af.message << "\n";
            ++failed;
        } catch (const std::exception& e) {
            std::cout << "[FAIL] " << tc.name << " -- unexpected exception: " << e.what() << "\n";
            ++failed;
        }
    }
    std::cout << "\n" << passed << " passed, " << failed << " failed, " << registry().size() << " total.\n";
    return failed == 0 ? 0 : 1;
}

} // namespace jarvis::test

#define JARVIS_TEST(name) \
    void name(); \
    static jarvis::test::Registrar registrar_##name(#name, name); \
    void name()

#define ASSERT_TRUE(cond) jarvis::test::checkTrue((cond), #cond " was false at " __FILE__)
#define ASSERT_EQ(actual, expected) jarvis::test::checkEqual((actual), (expected), #actual " != " #expected " at " __FILE__)
#define ASSERT_THROWS(expr, exceptionType) \
    do { \
        bool threw = false; \
        try { expr; } catch (const exceptionType&) { threw = true; } \
        jarvis::test::checkTrue(threw, "expected " #exceptionType " from " #expr); \
    } while (0)
