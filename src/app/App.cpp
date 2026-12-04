#include "app/VulkanApp.h"
#include <cmath>
#include <algorithm>

VulkanApp::VulkanApp() {
    sceneManager.loadDefaultScene();

    initSDL();
    initWindow();
    ui = std::make_unique<BlenderUI>(WINDOW_WIDTH, WINDOW_HEIGHT);
    initVulkan();
    createSyncObjects();
    updateUIOverlay();
}

VulkanApp::~VulkanApp() {
    cleanup();
}

void VulkanApp::run() {
    bool isRunning = true;
    bool uiDirty = false;
    SDL_Event event;

    std::cout << "[App] Controls: W/A/S/D (Move XZ), Up/Down (Move Y), Drag BG (Look), Click Object + Gyroscope (X/Y/Z), Drop .OBJ." << std::endl;

    while (isRunning) {
        bool sceneDirty = false;

        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                isRunning = false;
                break;
            }
            if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE && !uiState.typingPath) {
                isRunning = false;
                break;
            }

            if (event.type == SDL_DROPFILE) {
                char* droppedFile = event.drop.file;
                std::string pathStr(droppedFile ? droppedFile : "");
                if (droppedFile) SDL_free(droppedFile);

                if (!pathStr.empty()) {
                    uiState.objPathInput = pathStr;
                    if (sceneManager.loadBlenderObj(pathStr, {0.0f, 1.0f, 4.0f}, 1.0f)) {
                        uiState.selectedObject = static_cast<int>(sceneManager.objects.size()) - 1;
                        uiState.statusMessage = "Dropped & loaded: " + pathStr;
                        sceneDirty = true;
                    } else {
                        uiState.statusMessage = "Unsupported or invalid file: " + pathStr;
                    }
                    uiDirty = true;
                }
                continue;
            }

            if (ui && ui->handleEvent(event, uiState, sceneManager, cameraPos, cameraYaw, cameraPitch, sceneDirty)) {
                uiDirty = true;
                continue;
            }

            if (!uiState.typingPath) {
                if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
                    isDragging = true;
                } else if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
                    isDragging = false;
                } else if (event.type == SDL_MOUSEMOTION && isDragging) {
                    constexpr float lookSensitivity = 0.0035f;
                    cameraYaw += static_cast<float>(event.motion.xrel) * lookSensitivity;
                    cameraPitch -= static_cast<float>(event.motion.yrel) * lookSensitivity;
                    cameraPitch = std::clamp(cameraPitch, -1.45f, 1.45f);
                    sceneDirty = true;
                }
            }
        }

        if (!uiState.typingPath) {
            const Uint8* keystate = SDL_GetKeyboardState(nullptr);
            float moveSpeed = 0.08f;

            float fwdX = std::sin(cameraYaw);
            float fwdZ = std::cos(cameraYaw);

            float rightX = std::cos(cameraYaw);
            float rightZ = -std::sin(cameraYaw);

            if (keystate[SDL_SCANCODE_W]) {
                cameraPos.x += fwdX * moveSpeed;
                cameraPos.z += fwdZ * moveSpeed;
                sceneDirty = true;
            }
            if (keystate[SDL_SCANCODE_S]) {
                cameraPos.x -= fwdX * moveSpeed;
                cameraPos.z -= fwdZ * moveSpeed;
                sceneDirty = true;
            }
            if (keystate[SDL_SCANCODE_D]) {
                cameraPos.x += rightX * moveSpeed;
                cameraPos.z += rightZ * moveSpeed;
                sceneDirty = true;
            }
            if (keystate[SDL_SCANCODE_A]) {
                cameraPos.x -= rightX * moveSpeed;
                cameraPos.z -= rightZ * moveSpeed;
                sceneDirty = true;
            }
            if (keystate[SDL_SCANCODE_UP]) {
                cameraPos.y += moveSpeed;
                sceneDirty = true;
            }
            if (keystate[SDL_SCANCODE_DOWN]) {
                cameraPos.y -= moveSpeed;
                sceneDirty = true;
            }
        }

        if (sceneDirty) {
            updateSceneBuffer();
            uiDirty = true;
        }
        if (uiDirty) {
            updateUIOverlay();
            uiDirty = false;
        }
        drawFrame();
    }

    if (device != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(device);
    }
}

void VulkanApp::initSDL() {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        throw std::runtime_error("Failed to initialize SDL: " + std::string(SDL_GetError()));
    }
}

void VulkanApp::initWindow() {
    window = SDL_CreateWindow(
        WINDOW_TITLE,
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        WINDOW_WIDTH,
        WINDOW_HEIGHT,
        SDL_WINDOW_VULKAN | SDL_WINDOW_SHOWN
    );

    if (!window) {
        throw std::runtime_error("Failed to create SDL window: " + std::string(SDL_GetError()));
    }
}

void VulkanApp::cleanup() {
    if (device != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(device);

        if (imageAvailableSemaphore != VK_NULL_HANDLE) vkDestroySemaphore(device, imageAvailableSemaphore, nullptr);
        if (renderFinishedSemaphore != VK_NULL_HANDLE) vkDestroySemaphore(device, renderFinishedSemaphore, nullptr);
        if (inFlightFence != VK_NULL_HANDLE) vkDestroyFence(device, inFlightFence, nullptr);

        if (sceneBuffer != VK_NULL_HANDLE) vkDestroyBuffer(device, sceneBuffer, nullptr);
        if (sceneBufferMemory != VK_NULL_HANDLE) vkFreeMemory(device, sceneBufferMemory, nullptr);

        if (triangleBuffer != VK_NULL_HANDLE) vkDestroyBuffer(device, triangleBuffer, nullptr);
        if (triangleBufferMemory != VK_NULL_HANDLE) vkFreeMemory(device, triangleBufferMemory, nullptr);

        if (uiBuffer != VK_NULL_HANDLE) vkDestroyBuffer(device, uiBuffer, nullptr);
        if (uiBufferMemory != VK_NULL_HANDLE) vkFreeMemory(device, uiBufferMemory, nullptr);

        for (auto iv : swapChainImageViews) {
            if (iv != VK_NULL_HANDLE) vkDestroyImageView(device, iv, nullptr);
        }
        swapChainImageViews.clear();

        if (swapChain != VK_NULL_HANDLE) {
            vkDestroySwapchainKHR(device, swapChain, nullptr);
            swapChain = VK_NULL_HANDLE;
        }

        if (commandPool != VK_NULL_HANDLE) vkDestroyCommandPool(device, commandPool, nullptr);
        if (descriptorPool != VK_NULL_HANDLE) vkDestroyDescriptorPool(device, descriptorPool, nullptr);
        if (computePipeline != VK_NULL_HANDLE) vkDestroyPipeline(device, computePipeline, nullptr);
        if (computePipelineLayout != VK_NULL_HANDLE) vkDestroyPipelineLayout(device, computePipelineLayout, nullptr);
        if (descriptorSetLayout != VK_NULL_HANDLE) vkDestroyDescriptorSetLayout(device, descriptorSetLayout, nullptr);

        vkDestroyDevice(device, nullptr);
        device = VK_NULL_HANDLE;
    }

    if (surface != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(instance, surface, nullptr);
        surface = VK_NULL_HANDLE;
    }

    if (instance != VK_NULL_HANDLE) {
        vkDestroyInstance(instance, nullptr);
        instance = VK_NULL_HANDLE;
    }

    ui.reset();

    if (window) {
        SDL_DestroyWindow(window);
        window = nullptr;
    }

    SDL_Quit();
}