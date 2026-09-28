#include "TestFramework.hpp"

#include <sstream>

#include "ui/InputHandler.hpp"

using namespace jarvis;

// T19: non-numeric input where an int is expected should reprompt (loop)
// rather than crash, and eventually accept a valid value. Simulated by
// redirecting std::cin to a stream with bad input followed by good input.
JARVIS_TEST(InputHandler_NonNumericInput_RepromptsThenAccepts) {
    std::istringstream fakeInput("abc\n-5\n42\n");
    std::streambuf* original = std::cin.rdbuf(fakeInput.rdbuf());

    InputHandler handler;
    auto result = handler.readInt("Enter: ", 0, 100);

    std::cin.rdbuf(original);

    ASSERT_TRUE(result.has_value());
    ASSERT_EQ(*result, 42);
}

JARVIS_TEST(InputHandler_EOF_ReturnsCancelledNotCrash) {
    std::istringstream fakeInput(""); // immediate EOF
    std::streambuf* original = std::cin.rdbuf(fakeInput.rdbuf());

    InputHandler handler;
    auto result = handler.readInt("Enter: ", 0, 100);

    std::cin.rdbuf(original);

    ASSERT_TRUE(!result.has_value());
}
