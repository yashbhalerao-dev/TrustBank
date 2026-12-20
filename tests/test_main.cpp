#include <exception>
#include <iostream>
#include <string>

#include "test_framework.hpp"

// Usage: trustbank_tests [name-substring]
int main(int argc, char** argv) {
    const std::string filter = argc > 1 ? argv[1] : "";
    int passed = 0, failed = 0;
    for (const auto& c : tbtest::registry()) {
        if (!filter.empty() && c.name.find(filter) == std::string::npos) continue;
        try {
            c.fn();
            ++passed;
            std::cout << "[ PASS ] " << c.name << "\n";
        } catch (const std::exception& e) {
            ++failed;
            std::cout << "[ FAIL ] " << c.name << "\n         " << e.what() << "\n";
        }
    }
    std::cout << "\n" << passed << " passed, " << failed << " failed\n";
    return failed == 0 ? 0 : 1;
}
