#include "app/VulkanApp.h"
#include <cstring>

static uint32_t findMemoryType(VkPhysicalDevice physicalDev, uint32_t typeFilter, VkMemoryPropertyFlags properties) {
    VkPhysicalDeviceMemoryProperties memProperties;
    vkGetPhysicalDeviceMemoryProperties(physicalDev, &memProperties);
    for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++) {
        if ((typeFilter & (1 << i)) && (memProperties.memoryTypes[i].propertyFlags & properties) == properties) {
            return i;
        }
    }
    throw std::runtime_error("Failed to find suitable memory type!");
}

namespace {
    struct GPUSceneData {
        SceneObject objects[10];
        int objectCount;
        float cameraYaw;
        float cameraPitch;
        float _padMeta;
        Vector3 cameraPos;
        float _padPos;
    };

    GPUSceneData packSceneData(const SceneManager& sceneManager, Vector3 cameraPos, float cameraYaw, float cameraPitch) {
        GPUSceneData gpuScene{};
        gpuScene.objectCount = static_cast<int>(std::min<size_t>(sceneManager.objects.size(), 10));
        for (int i = 0; i < gpuScene.objectCount; i++) {
            gpuScene.objects[i] = sceneManager.objects[i];
        }
        gpuScene.cameraYaw = cameraYaw;
        gpuScene.cameraPitch = cameraPitch;
        gpuScene.cameraPos = cameraPos;
        return gpuScene;
    }
}

void VulkanApp::createSceneBuffer() {
    GPUSceneData gpuScene = packSceneData(sceneManager, cameraPos, cameraYaw, cameraPitch);
    VkDeviceSize bufferSize = sizeof(GPUSceneData);

    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = bufferSize;
    bufferInfo.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (vkCreateBuffer(device, &bufferInfo, nullptr, &sceneBuffer) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create scene storage buffer!");
    }

    VkMemoryRequirements memRequirements;
    vkGetBufferMemoryRequirements(device, sceneBuffer, &memRequirements);

    VkMemoryAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = memRequirements.size;
    allocInfo.memoryTypeIndex = findMemoryType(physicalDevice, memRequirements.memoryTypeBits,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    if (vkAllocateMemory(device, &allocInfo, nullptr, &sceneBufferMemory) != VK_SUCCESS) {
        throw std::runtime_error("Failed to allocate scene buffer memory!");
    }

    vkBindBufferMemory(device, sceneBuffer, sceneBufferMemory, 0);

    void* data;
    vkMapMemory(device, sceneBufferMemory, 0, bufferSize, 0, &data);
    std::memcpy(data, &gpuScene, static_cast<size_t>(bufferSize));
    vkUnmapMemory(device, sceneBufferMemory);
}

void VulkanApp::createTriangleBuffer() {
    const size_t maxTris = 65536;
    VkDeviceSize bufferSize = maxTris * sizeof(GPUTriangle);

    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = bufferSize;
    bufferInfo.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (vkCreateBuffer(device, &bufferInfo, nullptr, &triangleBuffer) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create triangle storage buffer!");
    }

    VkMemoryRequirements memRequirements;
    vkGetBufferMemoryRequirements(device, triangleBuffer, &memRequirements);

    VkMemoryAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = memRequirements.size;
    allocInfo.memoryTypeIndex = findMemoryType(physicalDevice, memRequirements.memoryTypeBits,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    if (vkAllocateMemory(device, &allocInfo, nullptr, &triangleBufferMemory) != VK_SUCCESS) {
        throw std::runtime_error("Failed to allocate triangle buffer memory!");
    }

    vkBindBufferMemory(device, triangleBuffer, triangleBufferMemory, 0);
}

void VulkanApp::createUIBuffer() {
    VkDeviceSize bufferSize = static_cast<VkDeviceSize>(WINDOW_WIDTH) * WINDOW_HEIGHT * sizeof(uint32_t);

    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = bufferSize;
    bufferInfo.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (vkCreateBuffer(device, &bufferInfo, nullptr, &uiBuffer) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create UI storage buffer!");
    }

    VkMemoryRequirements memRequirements;
    vkGetBufferMemoryRequirements(device, uiBuffer, &memRequirements);

    VkMemoryAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = memRequirements.size;
    allocInfo.memoryTypeIndex = findMemoryType(physicalDevice, memRequirements.memoryTypeBits,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    if (vkAllocateMemory(device, &allocInfo, nullptr, &uiBufferMemory) != VK_SUCCESS) {
        throw std::runtime_error("Failed to allocate UI buffer memory!");
    }

    vkBindBufferMemory(device, uiBuffer, uiBufferMemory, 0);
}

void VulkanApp::updateSceneBuffer() {
    if (sceneBufferMemory == VK_NULL_HANDLE) return;

    if (triangleBufferMemory != VK_NULL_HANDLE && !sceneManager.allTriangles.empty()) {
        const size_t maxTris = 65536;
        size_t copyCount = std::min(sceneManager.allTriangles.size(), maxTris);
        void* triData;
        vkMapMemory(device, triangleBufferMemory, 0, copyCount * sizeof(GPUTriangle), 0, &triData);
        std::memcpy(triData, sceneManager.allTriangles.data(), copyCount * sizeof(GPUTriangle));
        vkUnmapMemory(device, triangleBufferMemory);
    }

    GPUSceneData gpuScene = packSceneData(sceneManager, cameraPos, cameraYaw, cameraPitch);
    void* data;
    vkMapMemory(device, sceneBufferMemory, 0, sizeof(GPUSceneData), 0, &data);
    std::memcpy(data, &gpuScene, sizeof(GPUSceneData));
    vkUnmapMemory(device, sceneBufferMemory);
}

void VulkanApp::updateUIOverlay() {
    if (!ui || uiBufferMemory == VK_NULL_HANDLE) return;

    std::vector<uint8_t> rgba;
    ui->render(rgba, uiState, sceneManager, cameraPos, cameraYaw, cameraPitch);

    size_t expectedBytes = static_cast<size_t>(WINDOW_WIDTH) * WINDOW_HEIGHT * 4;
    if (rgba.size() != expectedBytes) return;

    void* data;
    vkMapMemory(device, uiBufferMemory, 0, expectedBytes, 0, &data);
    std::memcpy(data, rgba.data(), expectedBytes);
    vkUnmapMemory(device, uiBufferMemory);
}