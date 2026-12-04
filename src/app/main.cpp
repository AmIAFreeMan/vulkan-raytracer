#include "app/VulkanApp.h"

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;
    try {
        VulkanApp app;
        std::cout << "Application running with Blender UI, CAD Gyroscope, and .OBJ Mesh Support!" << std::endl;
        app.run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal Error: " << e.what() << std::endl;
        return 1;
    }
    return 0;
}