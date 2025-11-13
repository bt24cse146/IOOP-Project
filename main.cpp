#include "SystemManager.h"
#include <iostream>

int main() {
    try {
        SystemManager system;
        system.run();
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}