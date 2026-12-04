#pragma once

#include <SDL2/SDL.h>
#include <SDL2/SDL_vulkan.h>
#include <vulkan/vulkan.h>
#include <iostream>
#include <vector>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <algorithm>
#include <fstream>
#include <memory>

#include "scene/SceneManager.h"
#include "ui/BlenderUI.h"

const int WINDOW_WIDTH = 1280;
const int WINDOW_HEIGHT = 720;
const char* const WINDOW_TITLE = "Vulkan Compute Raytracer - Blender UI";

struct QueueFamilyIndices {
    std::optional<uint32_t> computeAndGraphicsFamily;
    std::optional<uint32_t> presentFamily;

    bool isComplete() const {
        return computeAndGraphicsFamily.has_value() && presentFamily.has_value();
    }
};

class VulkanApp {
public:
    VulkanApp();
    ~VulkanApp();

    void run();
    void updateSceneBuffer();
    void updateUIOverlay();

    Vector3 cameraPos = {0.0f, 2.0f, -4.0f};
    float cameraYaw = 0.0f;
    float cameraPitch = -0.15f;
    bool isDragging = false;

private:
    SDL_Window* window = nullptr;
    VkInstance instance = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue computeQueue = VK_NULL_HANDLE;
    VkQueue presentQueue = VK_NULL_HANDLE;
    VkSwapchainKHR swapChain = VK_NULL_HANDLE;
    std::vector<VkImage> swapChainImages;
    std::vector<VkImageView> swapChainImageViews;
    VkFormat swapChainImageFormat;
    VkExtent2D swapChainExtent;

    VkPipelineLayout computePipelineLayout = VK_NULL_HANDLE;
    VkPipeline computePipeline = VK_NULL_HANDLE;
    VkDescriptorSetLayout descriptorSetLayout = VK_NULL_HANDLE;
    VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
    std::vector<VkDescriptorSet> descriptorSets;

    VkCommandPool commandPool = VK_NULL_HANDLE;
    std::vector<VkCommandBuffer> commandBuffers;

    VkBuffer sceneBuffer = VK_NULL_HANDLE;
    VkDeviceMemory sceneBufferMemory = VK_NULL_HANDLE;

    VkBuffer triangleBuffer = VK_NULL_HANDLE;
    VkDeviceMemory triangleBufferMemory = VK_NULL_HANDLE;

    VkBuffer uiBuffer = VK_NULL_HANDLE;
    VkDeviceMemory uiBufferMemory = VK_NULL_HANDLE;

    VkSemaphore imageAvailableSemaphore = VK_NULL_HANDLE;
    VkSemaphore renderFinishedSemaphore = VK_NULL_HANDLE;
    VkFence inFlightFence = VK_NULL_HANDLE;

    SceneManager sceneManager;
    std::unique_ptr<BlenderUI> ui;
    UIState uiState;

    void initSDL();
    void initWindow();
    void initVulkan();
    void createInstance();
    void createSurface();
    QueueFamilyIndices findQueueFamilies(VkPhysicalDevice deviceToQuery);
    void pickPhysicalDevice();
    void createLogicalDevice();
    void createSwapChain();
    void createImageViews();
    void createSceneBuffer();
    void createTriangleBuffer();
    void createUIBuffer();
    void createDescriptorSetLayout();
    void createComputePipeline();
    void createDescriptorPool();
    void createDescriptorSets();
    void createCommandPool();
    void createCommandBuffers();
    void createSyncObjects();

    void drawFrame();
    void cleanup();
};