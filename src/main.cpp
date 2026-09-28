#include <iostream>

#include "app/JarvisApp.hpp"
#include "core/Exceptions.hpp"

int main() {
    try {
        jarvis::JarvisApp app;
        app.run();
    } catch (const jarvis::FileException& e) {
        std::cerr << "[ERROR] " << e.what() << "\n";
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "[ERROR] Unexpected failure: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
