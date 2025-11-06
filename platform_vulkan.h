#ifndef PLATFORM_VULKAN_H
#define PLATFORM_VULKAN_H

#include <vulkan/vulkan.h>

#define INFLIGHT_FRAME_COUNT 2

typedef struct {
    VkDevice device;

    VkFormat format;
    VkImageTiling tiling;
    VkImageUsageFlags usage;
    VkMemoryPropertyFlags properties;
    int width, height;

    VkImage image;
    VkDeviceMemory memory;
    VkImageView view;
    VkImageLayout layout;
} R_VK_ImageBuffer;

typedef struct {
    VkDevice device;

    R_VK_ImageBuffer buffer;
    VkSampler sampler;
} R_VK_Texture;

typedef struct {
    VkDevice device;

    VkDeviceSize size;
    VkBufferUsageFlags usage;
    VkMemoryPropertyFlags properties;

    VkBuffer buffer;
    VkDeviceMemory memory;

    void *mapped;
} R_VK_Buffer;

typedef struct {
    const char *vertexPath;
    const char *fragmentPath;

    VkDescriptorSetLayout descriptorSetLayout;
    VkDescriptorSet *descriptorSets;

    VkPipelineLayout pipelineLayout;
    VkPipeline pipeline;
    VkDevice device;
} R_VK_Pipeline;

typedef struct {
    int asd;
} R_VK_Renderpass;

typedef struct {
    Vector3 pos;
    Vector2 uv;
    Vector4 color;
} Vertex3D;

typedef struct {
    Matrix4x4 model;
    Matrix4x4 view;
    Matrix4x4 projection;
} MVP;

VkResult CreateWindowSurface(VkInstance instance, const VkAllocationCallbacks *allocator, VkSurfaceKHR *surface);

#endif

