#pragma once

#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace aether::testing {

struct TestCase {
    std::string name;
    std::function<void()> fn;
};

class TestRunner {
public:
    static TestRunner& instance() {
        static TestRunner runner;
        return runner;
    }

    void add(std::string name, std::function<void()> fn) {
        tests_.push_back({std::move(name), std::move(fn)});
    }

    int runAll() const {
        int passed = 0;
        int failed = 0;
        std::cout << "=== Running AetherCore C++ Test Suite (" << tests_.size() << " tests) ===\n";
        for (const auto& t : tests_) {
            try {
                t.fn();
                ++passed;
                std::cout << "[PASS] " << t.name << "\n";
            } catch (const std::exception& ex) {
                ++failed;
                std::cerr << "[FAIL] " << t.name << " -> " << ex.what() << "\n";
            }
        }
        std::cout << "=== Summary: " << passed << " passed, " << failed << " failed ===\n";
        return failed == 0 ? 0 : 1;
    }

private:
    std::vector<TestCase> tests_;
};

struct TestRegistrar {
    TestRegistrar(const std::string& name, std::function<void()> fn) {
        TestRunner::instance().add(name, std::move(fn));
    }
};

#define AETHER_TEST(name)                                                       \
    static void aether_test_##name();                                           \
    static ::aether::testing::TestRegistrar aether_reg_##name(#name, aether_test_##name); \
    static void aether_test_##name()

#define ASSERT_TRUE(cond)                                                       \
    do {                                                                        \
        if (!(cond)) {                                                          \
            throw std::runtime_error(std::string("Assertion failed: ") + #cond); \
        }                                                                       \
    } while (0)

#define ASSERT_EQ(actual, expected)                                             \
    do {                                                                        \
        auto _a = (actual);                                                     \
        auto _e = (expected);                                                   \
        if (!(_a == _e)) {                                                      \
            std::ostringstream _oss;                                            \
            _oss << "Expected [" << _e << "] but got [" << _a << "]";           \
            throw std::runtime_error(_oss.str());                               \
        }                                                                       \
    } while (0)

#define ASSERT_THROWS(expr, ExcType)                                            \
    do {                                                                        \
        bool _caught = false;                                                   \
        try {                                                                   \
            expr;                                                               \
        } catch (const ExcType&) {                                              \
            _caught = true;                                                     \
        }                                                                       \
        if (!_caught) {                                                         \
            throw std::runtime_error(std::string("Expected exception: ") + #ExcType); \
        }                                                                       \
    } while (0)

} // namespace aether::testing
