//
// Created by Michał Sulej on 14/10/2025.
//

#include "platform.h"
#include "platform_vulkan.h"

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

// TODO: Remove these pesky libs
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <vulkan/vulkan.h>

#include "renderer.h"
#include "renderer_defines.h"

#define MAX_COMMAND_COUNT 1024
#define TILE_SIZE 32
#define INITIAL_TILE_CAP 20
#define BAKED_FONT_HEIGHT 50

const char *validationLayers[] = {
    "VK_LAYER_KHRONOS_validation",
};

typedef struct TileMetadata {
    Vector2 resolution;
    Vector2 tileDims;
    u32 tileStride;
    u32 tileMask;
    f32 tileMaskGain;
    f32 tileMaskOpacity;
} TileMetadata;

typedef struct Tile { 
    u32 base;
    u32 count;
} Tile;

typedef struct TileEntryIndexBucket TileEntryIndexBucket;
struct TileEntryIndexBucket {
    TileEntryIndexBucket *next, *prev;
    usize count;
    u32 indices[INITIAL_TILE_CAP];
};

typedef struct TileEntry TileEntry;
struct TileEntry {
    TileEntry *next, *prev;
    TileEntryIndexBucket *first, *last;
    u64 hash;
    u32 x, y;
    b32 grouping;
};

typedef struct TileEntryHashSetEntry {
    TileEntry *first, *last;
} TileEntryHashSetEntry;

typedef struct TileEntryHashSet {
    TileEntryHashSetEntry hashSet[1024];
} TileEntryHashSet;

typedef struct {
    u32 type;

    float glowDistance;
    float glowStrength;

    float _padding;

    Vector2 positions[2];
    Vector2 dimensions;

    float _padding2[2];

    Vector4 glowColor;

    Vector4 colors[4];
    Vector4 radii;
    Vector4 texCoords;
} DrawCmd;

typedef struct {
    b32 graphicsFamilyAvailable;
    u32 graphicsFamily;
    b32 presentFamilyAvailable;
    u32 presentFamily;
} QueueFamilyIndicies;

typedef struct {
    VkSurfaceCapabilitiesKHR  capabilities;
    VkSurfaceFormatKHR       *formats;
    VkPresentModeKHR         *presentModes;
} SwapChainSupportDetails;

typedef struct {
    Vector2 pos;
    Vector2 uv;
} Vertex;

const Vertex vertexBuffer[] = {
    { -1, -1, 0, 0, },
    { -1,  3, 0, 2, },
    {  3, -1, 2, 0, },
};

const u32 indexBuffer[] = {
    0, 1, 2,
};

// const Vertex vertexBuffer[] = {
//     { 0, -0.5, 0, 0, },
//     { 0.5,  0.5, 0, 1, },
//     {  -0.5, 1, 1, 0, },
// };

typedef struct {
    VkBuffer buffer;
    VkDeviceMemory memory;
    void *mapped;
} VulkanBuffer;

typedef struct {
    VkImage image;
    VkImageView view;
} VulkanTexture;

struct {
    VkDebugUtilsMessengerEXT debugMessenger;
    VkInstance instance;
    VkSurfaceKHR surface;
    VkPhysicalDevice physicalDevice;
    VkDevice device;

    VkQueue graphicsQueue;
    VkQueue presentQueue;

    VkSwapchainKHR swapchain;
    VkImage *swapChainImages;
    VkFormat swapChainImageFormat;
    VkExtent2D swapChainExtent;

    VkImageView *swapChainImageViews;

    VkRenderPass renderPass;

    R_VK_Pipeline pipeline;
    
    VkFramebuffer *swapchainFramebuffers;

    VkCommandPool commandPool;
    VkCommandBuffer *commandBuffers;

    s32 currentFrame;

    VkSemaphore *imageAvailableSemaphores;
    VkSemaphore *renderFinishedSemaphores;
    VkFence *inFlightFences;

    R_VK_Buffer vertexBuffer;
    R_VK_Buffer indexBuffer;

    VkDescriptorPool descriptorPool;

    R_VK_Buffer *uniformBuffers;

    VkDescriptorSetLayout descriptorSetLayout;
    VkDescriptorSet *descriptorSets;

    // The command list stuff

    R_VK_Buffer drawCmdBuffers[INFLIGHT_FRAME_COUNT];

    f32 glowDistance;
    Vector4 glowColor;
    DrawCmd *drawCmdList;

    Arena fontArena;
    stbtt_fontinfo fontInfo;
    stbtt_bakedchar charData[96];

    R_VK_Texture fontTexture;

    // Tile renderer

    Arena tileArena;

    Tile *tiles;
    u32 *tileIndices;
    TileMetadata tileMetadata;

    R_VK_Buffer tileBuffers[INFLIGHT_FRAME_COUNT];
    R_VK_Buffer tileIndexBuffers[INFLIGHT_FRAME_COUNT];
    R_VK_Buffer tileMetadataBuffers[INFLIGHT_FRAME_COUNT];
} vk = {0};

b32 CheckValidationLayerSupport() {
    u32 layerCount = 0;
    vkEnumerateInstanceLayerProperties(&layerCount, NULL);

    VkLayerProperties *properties = ArenaAlloc(&scratchSpace, sizeof(VkLayerProperties) * layerCount);
    vkEnumerateInstanceLayerProperties(&layerCount, properties);

    for (usize vl = 0; vl < ArrayCount(validationLayers); ++vl) {
        b32 layerFound = false;

        for (usize lp = 0; lp < layerCount; ++lp) {
            if (strcmp(validationLayers[vl], properties[lp].layerName) == 0) {
                layerFound = true;
                break;
            }
        }

        if (!layerFound) {
            return false;
        }
    }

    return true;
}

static VKAPI_ATTR VkBool32 VKAPI_CALL VKDebugCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
    VkDebugUtilsMessageTypeFlagsEXT messageType,
    const VkDebugUtilsMessengerCallbackDataEXT *callbackData,
    void *userData) {
    
    printf("Validation Layer: %s\n", callbackData->pMessage);
    
    return VK_FALSE;
}

static b32 QueueFamilyComplete(QueueFamilyIndicies idx) {
    return idx.graphicsFamilyAvailable && idx.presentFamilyAvailable;
}

QueueFamilyIndicies VKFindQueueFamilies(VkPhysicalDevice device) {
    QueueFamilyIndicies indicies = {0};
    
    u32 queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, NULL);
    
    VkQueueFamilyProperties *queueFamilies = ArenaAlloc(&scratchSpace, sizeof(VkQueueFamilyProperties)*queueFamilyCount);
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, queueFamilies);
    
    for (usize i = 0; i < queueFamilyCount; ++i) {
        if (QueueFamilyComplete(indicies)) {
            break;
        }

        u32 availableQueues = queueFamilies[i].queueCount;

        VkBool32 presentSupport = false;
        vkGetPhysicalDeviceSurfaceSupportKHR(device, i, vk.surface, &presentSupport);

        if (availableQueues && presentSupport && !indicies.presentFamilyAvailable) {
            indicies.presentFamilyAvailable = true;
            indicies.presentFamily = i;
            --availableQueues;
        }
        if (availableQueues && (queueFamilies[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0 && !indicies.graphicsFamilyAvailable) {
            indicies.graphicsFamilyAvailable = true;
            indicies.graphicsFamily = i;
            --availableQueues;
        }
    }
    
    return indicies;
}

b32 CheckDeviceExtensionSupport(VkPhysicalDevice device) {
    u32 extensionCount = 0;
    vkEnumerateDeviceExtensionProperties(device, NULL, &extensionCount, NULL);

    VkExtensionProperties *extensionProps = ArenaAlloc(&scratchSpace, sizeof(VkExtensionProperties)*extensionCount);
    vkEnumerateDeviceExtensionProperties(device, NULL, &extensionCount, extensionProps);

    const char *requiredExts[] = {
        VK_KHR_SWAPCHAIN_EXTENSION_NAME,
    };

    for (usize rext = 0; rext < ArrayCount(requiredExts); ++rext) {
        b32 found = false;
        for (usize ext = 0; ext < extensionCount; ++ext) {
            if (strcmp(requiredExts[rext], extensionProps[ext].extensionName) == 0) {
                found = true;
            }
        }

        if (!found) {
            return false;
        }
    }

    return true;
}

SwapChainSupportDetails QuerySwapChainSupport(VkPhysicalDevice device) {
    SwapChainSupportDetails details = {0};

    u32 formatCount = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(device, vk.surface, &formatCount, NULL);

    if (formatCount) {
        ArraySetLength(details.formats, formatCount);
        vkGetPhysicalDeviceSurfaceFormatsKHR(device, vk.surface, &formatCount, details.formats);
    }

    u32 presentModeCount = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(device, vk.surface, &presentModeCount, NULL);

    if (presentModeCount) {
        ArraySetLength(details.presentModes, presentModeCount);
        vkGetPhysicalDeviceSurfacePresentModesKHR(device, vk.surface, &presentModeCount, details.presentModes);
    }

    if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, vk.surface, &details.capabilities) != VK_SUCCESS) {
        printf("Failed to get capabilities\n");
        DebugBreak();
    }

    return details;
}

VkSurfaceFormatKHR ChooseSwapSurfaceFormat(VkSurfaceFormatKHR *availableFormats) {
    for (usize i = 0; i < ArrayLen(availableFormats); ++i) {
        if (availableFormats[i].format == VK_FORMAT_B8G8R8A8_SRGB && availableFormats[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            return availableFormats[i];
        }
    }

    return availableFormats[0];
}

VkPresentModeKHR ChooseSwapPresentMode(VkPresentModeKHR *presentModes) {
    //return VK_PRESENT_MODE_IMMEDIATE_KHR; // NOTE: This disables vsync
    for (usize i = 0; i < ArrayLen(presentModes); ++i) {
        if (presentModes[i] == VK_PRESENT_MODE_MAILBOX_KHR) {
            return presentModes[i];
        }
    }

    return VK_PRESENT_MODE_FIFO_KHR;
}

VkExtent2D ChooseSwapExtent(const VkSurfaceCapabilitiesKHR capabilities) {
    if (capabilities.currentExtent.width != UINT32_MAX) {
        return capabilities.currentExtent;
    } else {
        u32 width, height;
        GetFramebufferSize(&width, &height);

        VkExtent2D actualExtent = {
            width,
            height
        };

        actualExtent.width = Clamp(actualExtent.width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
        actualExtent.height = Clamp(actualExtent.width, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);

        return actualExtent;
    }
}

b32 VKIsDeviceSuitable(VkPhysicalDevice device) {
    VkPhysicalDeviceProperties deviceProperties;
    vkGetPhysicalDeviceProperties(device, &deviceProperties);
    
    VkPhysicalDeviceFeatures deviceFeatures;
    vkGetPhysicalDeviceFeatures(device, &deviceFeatures);
    
    QueueFamilyIndicies idx = VKFindQueueFamilies(device);
   
    b32 extensionsSupported = CheckDeviceExtensionSupport(device);

    b32 swapChainAdequate = false;
    if (extensionsSupported) {
        SwapChainSupportDetails swapChainSupport = QuerySwapChainSupport(device);
        swapChainAdequate = ArrayLen(swapChainSupport.formats) && ArrayLen(swapChainSupport.presentModes);

        ArrayFree(swapChainSupport.formats);
        ArrayFree(swapChainSupport.presentModes);
    }

    return QueueFamilyComplete(idx) && extensionsSupported && swapChainAdequate;
    return deviceProperties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU && deviceFeatures.geometryShader && deviceFeatures.samplerAnisotropy;
}

VkShaderModule CreateShaderModule(VkDevice device, u8 *code, usize codeSize) {
    VkShaderModuleCreateInfo createInfo = {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = codeSize,
        .pCode = (const u32*)code,
    };

    VkShaderModule shaderModule;
    if (vkCreateShaderModule(device, &createInfo, NULL, &shaderModule) != VK_SUCCESS) {
        printf("Failed to create shader module\n");
        DebugBreak();
    }

    return shaderModule;
}

void RecordCommandBuffer(VkCommandBuffer cmdBuffer, u32 imageIndex) {
    VkCommandBufferBeginInfo beginInfo = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags  = 0,
        .pInheritanceInfo = NULL,
    };

    if (vkBeginCommandBuffer(cmdBuffer, &beginInfo) != VK_SUCCESS) {
        printf("Failed to begin command buffer!\n");
        DebugBreak();
    }
    
    VkClearValue clearColor = {{{0.0f, 0.0f, 0.0f, 1.0f}}};

    VkRenderPassBeginInfo renderPassInfo = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass = vk.renderPass,
        .framebuffer = vk.swapchainFramebuffers[imageIndex],

        .renderArea.offset = { 0, 0 },
        .renderArea.extent = vk.swapChainExtent,

        .clearValueCount = 1,
        .pClearValues = &clearColor,
    };

    vkCmdBeginRenderPass(cmdBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);

    vkCmdBindPipeline(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.pipeline.pipeline);

    VkBuffer vertexBuffers[] = {vk.vertexBuffer.buffer};
    VkDeviceSize offsets[] = {0};
    vkCmdBindVertexBuffers(cmdBuffer, 0, 1, vertexBuffers, offsets);

    vkCmdBindIndexBuffer(cmdBuffer, vk.indexBuffer.buffer, 0, VK_INDEX_TYPE_UINT32);

    VkViewport viewport = {
        .x = 0,
        .y = 0,
        .width = (f32)vk.swapChainExtent.width,
        .height = (f32)vk.swapChainExtent.height,
        .minDepth = 0.0f,
        .maxDepth = 1.0f,
    };

    vkCmdSetViewport(cmdBuffer, 0, 1, &viewport);

    VkRect2D scissor = {
        .offset = {0,0},
        .extent = vk.swapChainExtent,
    };

    vkCmdSetScissor(cmdBuffer, 0, 1, &scissor);

    VkDescriptorSet sets[] = {vk.descriptorSets[vk.currentFrame]};
    vkCmdBindDescriptorSets(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.pipeline.pipelineLayout, 0, ArrayCount(sets), sets, 0, NULL);

    vkCmdDrawIndexed(cmdBuffer, ArrayCount(indexBuffer), 1, 0, 0, 0);

    vkCmdEndRenderPass(cmdBuffer);

    if (vkEndCommandBuffer(cmdBuffer) != VK_SUCCESS) {
        printf("Failed to record command buffer!\n");
        DebugBreak();
    }
}

void CreateSwapchain() {
    QueueFamilyIndicies indicies = VKFindQueueFamilies(vk.physicalDevice);

    SwapChainSupportDetails swapChainSupport = QuerySwapChainSupport(vk.physicalDevice);

    VkSurfaceFormatKHR surfaceFormat = ChooseSwapSurfaceFormat(swapChainSupport.formats);
    VkPresentModeKHR presentMode = ChooseSwapPresentMode(swapChainSupport.presentModes);
    VkExtent2D extent = ChooseSwapExtent(swapChainSupport.capabilities);

    u32 imageCount = swapChainSupport.capabilities.minImageCount + 1;
    if (swapChainSupport.capabilities.maxImageCount > 0 && imageCount > swapChainSupport.capabilities.maxImageCount) {
        imageCount = swapChainSupport.capabilities.maxImageCount;
    }

    VkSwapchainCreateInfoKHR swapchainCreateInfo = {
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface = vk.surface,
        .minImageCount = imageCount,
        .imageFormat = surfaceFormat.format,
        .imageExtent = extent,
        .imageColorSpace = surfaceFormat.colorSpace,
        .imageArrayLayers = 1,
        .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, // VK_IMAGE_USAGE_TRANSFER_DST_BIT
    };

    u32 queueFamilyIndices[] = {indicies.graphicsFamily, indicies.presentFamily};
    if (indicies.graphicsFamily != indicies.presentFamily) {
        swapchainCreateInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
        swapchainCreateInfo.queueFamilyIndexCount = 2;
        swapchainCreateInfo.pQueueFamilyIndices = queueFamilyIndices;
    } else {
        swapchainCreateInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    }

    swapchainCreateInfo.preTransform = swapChainSupport.capabilities.currentTransform;
//    swapchainCreateInfo.preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    swapchainCreateInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;

    swapchainCreateInfo.presentMode = presentMode;
    swapchainCreateInfo.clipped = VK_TRUE;
    swapchainCreateInfo.oldSwapchain = VK_NULL_HANDLE;

    if (vkCreateSwapchainKHR(vk.device, &swapchainCreateInfo, NULL, &vk.swapchain) != VK_SUCCESS) {
        printf("Failed to create swapchain!\n");
        DebugBreak();
    }

    vk.swapChainImageFormat = surfaceFormat.format;
    vk.swapChainExtent = extent;
}

static VkImageView CreateImageView(VkImage image, VkFormat format) {
    VkImageView imageView;

    VkImageViewCreateInfo createInfo = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = format,
        .subresourceRange = {
            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
            .baseMipLevel = 0,
            .levelCount = 1,
            .baseArrayLayer = 0,
            .layerCount = 1,
        },
    };

    if (vkCreateImageView(vk.device, &createInfo, NULL, &imageView) != VK_SUCCESS) {
        printf("Failed to create font image view\n");
        DebugBreak();
    }

    return imageView;
}

void CreateImageViews() {
    u32 imageCount = 0;
    vkGetSwapchainImagesKHR(vk.device, vk.swapchain, &imageCount, NULL);
    ArraySetLength(vk.swapChainImages, imageCount);
    vkGetSwapchainImagesKHR(vk.device, vk.swapchain, &imageCount, vk.swapChainImages);

    ArraySetLength(vk.swapChainImageViews, ArrayLen(vk.swapChainImages));

    for (usize i = 0; i < ArrayLen(vk.swapChainImages); ++i) {
        vk.swapChainImageViews[i] = CreateImageView(vk.swapChainImages[i], vk.swapChainImageFormat);
    }
}

void CreateFramebuffers() {
    ArraySetLength(vk.swapchainFramebuffers, ArrayLen(vk.swapChainImageViews));

    for (usize i = 0; i < ArrayLen(vk.swapChainImageViews); ++i) {
        VkImageView attachments[] = {
            vk.swapChainImageViews[i],
        };

        VkFramebufferCreateInfo framebufferInfo = {
            .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
            .renderPass = vk.renderPass,
            .attachmentCount = 1,
            .pAttachments = attachments,
            .width = vk.swapChainExtent.width,
            .height = vk.swapChainExtent.height,
            .layers = 1,
        };

        if (vkCreateFramebuffer(vk.device, &framebufferInfo, NULL, &vk.swapchainFramebuffers[i]) != VK_SUCCESS) {
            printf("Failed to create framebuffer!\n");
            DebugBreak();
        }
    }
}

void CleanupSwapchain() {
    for (usize i = 0; i < ArrayLen(vk.swapchainFramebuffers); ++i) {
        vkDestroyFramebuffer(vk.device, vk.swapchainFramebuffers[i], NULL);
    }

    for (usize i = 0; i < ArrayLen(vk.swapChainImageViews); ++i) {
        vkDestroyImageView(vk.device, vk.swapChainImageViews[i], NULL);
    }

    vkDestroySwapchainKHR(vk.device, vk.swapchain, NULL);
}

void RecreateSwapchain() {
    // printf("\n\nRecreating swapchain\n\n\n");

    vkDeviceWaitIdle(vk.device);

    CleanupSwapchain();

    CreateSwapchain();
    CreateImageViews();
    CreateFramebuffers();
}

void CreateDescriptorSetLayout() {
    {
        VkDescriptorSetLayoutBinding uboBinding = {
            .binding = 0,
            .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
            .descriptorCount = 1,
            .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
            .pImmutableSamplers = NULL,
        };

        VkDescriptorSetLayoutBinding drawCmdListBinding = {
            .binding = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
            .descriptorCount = 1,
            .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
            .pImmutableSamplers = NULL,
        };

        VkDescriptorSetLayoutBinding tileListBinding = {
            .binding = 4,
            .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
            .descriptorCount = 1,
            .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
            .pImmutableSamplers = NULL,
        };

        VkDescriptorSetLayoutBinding tileIndexListBinding = {
            .binding = 5,
            .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
            .descriptorCount = 1,
            .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
            .pImmutableSamplers = NULL,
        };

        VkDescriptorSetLayoutBinding tileMetadataBinding = {
            .binding = 3,
            .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
            .descriptorCount = 1,
            .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
            .pImmutableSamplers = NULL,
        };

        VkDescriptorSetLayoutBinding fontSamplerBinding = {
            .binding = 2,
            .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .descriptorCount = 1,
            .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
            .pImmutableSamplers = NULL,
        };

        VkDescriptorSetLayoutBinding bindings[] = { uboBinding, drawCmdListBinding, tileListBinding, tileIndexListBinding, tileMetadataBinding, fontSamplerBinding };

        VkDescriptorSetLayoutCreateInfo layoutInfo = {
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
            .bindingCount = ArrayCount(bindings),
            .pBindings = bindings,  
        };

        if (vkCreateDescriptorSetLayout(vk.device, &layoutInfo, NULL, &vk.descriptorSetLayout) != VK_SUCCESS) {
            printf("Failed to create descriptor set layout!\n");
            DebugBreak();
        }
    }
}

void R_DestroyPipeline(R_VK_Pipeline pipeline) {
    vkDestroyPipeline(pipeline.device, pipeline.pipeline, NULL);
    vkDestroyPipelineLayout(pipeline.device, pipeline.pipelineLayout, NULL);
}

void R_CreatePipeline(VkDevice device, R_VK_Pipeline *pipeline, VkRenderPass renderPass, int subpass) {
    pipeline->device = device;
                           
    usize vertShaderCodeSize = 0;
    u8 *vertShaderCode = LoadFile(&scratchSpace, pipeline->vertexPath, &vertShaderCodeSize);

    usize fragShaderCodeSize = 0;
    u8 *fragShaderCode = LoadFile(&scratchSpace, pipeline->fragmentPath, &fragShaderCodeSize);

    VkShaderModule vertShaderModule = CreateShaderModule(device, vertShaderCode, vertShaderCodeSize);
    VkShaderModule fragShaderModule = CreateShaderModule(device, fragShaderCode, fragShaderCodeSize);

    VkPipelineShaderStageCreateInfo vertShaderStageInfo = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
        .stage = VK_SHADER_STAGE_VERTEX_BIT,
        .module = vertShaderModule,
        .pName = "main",
    };

    VkPipelineShaderStageCreateInfo fragShaderStageInfo = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
        .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
        .module = fragShaderModule,
        .pName = "main",
    };

    VkPipelineShaderStageCreateInfo shaderStages[] = {vertShaderStageInfo, fragShaderStageInfo};

    VkVertexInputBindingDescription bindingDesc = {
        .binding = 0,
        .stride = sizeof(Vertex),
        .inputRate = VK_VERTEX_INPUT_RATE_VERTEX,
    };

    VkVertexInputAttributeDescription attributeDesctiptions[] = {
        {
            .binding = 0,
            .location = 0,
            .format = VK_FORMAT_R32G32_SFLOAT,
            .offset = (u32)OffsetOf(Vertex, pos),
        },
        {
            .binding = 0,
            .location = 1,
            .format = VK_FORMAT_R32G32_SFLOAT,
            .offset = (u32)OffsetOf(Vertex, uv),
        },
    };

    VkPipelineVertexInputStateCreateInfo vertexInputInfo = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = 1,
        .pVertexBindingDescriptions = &bindingDesc,
        .vertexAttributeDescriptionCount = ArrayCount(attributeDesctiptions),
        .pVertexAttributeDescriptions = attributeDesctiptions,
    };

    VkDynamicState dynamicStates[] = {
        VK_DYNAMIC_STATE_VIEWPORT,
        VK_DYNAMIC_STATE_SCISSOR,
    };

    VkPipelineDynamicStateCreateInfo dynamicState = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = ArrayCount(dynamicStates),
        .pDynamicStates = dynamicStates,
    };

    VkPipelineInputAssemblyStateCreateInfo inputAssemblyInfo = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
        .primitiveRestartEnable = VK_FALSE,
    };

    VkPipelineViewportStateCreateInfo viewportStateInfo = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount = 1,
        .scissorCount = 1,
    };

    VkPipelineRasterizationStateCreateInfo rasterizerInfo = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .depthClampEnable = VK_FALSE,
        .rasterizerDiscardEnable = VK_FALSE,
        .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = VK_CULL_MODE_BACK_BIT,
        .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
        .depthBiasEnable = VK_FALSE,
        .lineWidth = 1.0f,
    };

    VkPipelineMultisampleStateCreateInfo multisamplingInfo = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .sampleShadingEnable = VK_FALSE,
        .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
        .minSampleShading = 1,
        .pSampleMask = NULL,
        .alphaToCoverageEnable = VK_FALSE,
        .alphaToOneEnable = VK_FALSE,
    };

    // Depth and stencil goes here

    VkPipelineColorBlendAttachmentState colorBlendAttachment = {
        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
        .blendEnable = VK_FALSE,
    };

    VkPipelineColorBlendStateCreateInfo colorBlendingInfo = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .logicOpEnable = VK_FALSE,
        .attachmentCount = 1,
        .pAttachments = &colorBlendAttachment,
    };

    VkDescriptorSetLayout setLayouts[] = {pipeline->descriptorSetLayout};

    VkPipelineLayoutCreateInfo pipelineLayoutInfo = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = ArrayCount(setLayouts),
        .pSetLayouts = setLayouts,
        .pushConstantRangeCount = 0,
        .pPushConstantRanges = NULL,
    };

    if (vkCreatePipelineLayout(device, &pipelineLayoutInfo, NULL, &pipeline->pipelineLayout) != VK_SUCCESS) {
        printf("Failed to create pipeline layout!\n");
        DebugBreak();
    }

    VkGraphicsPipelineCreateInfo pipelineInfo = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .stageCount = 2,
        .pStages = shaderStages,
        .pVertexInputState = &vertexInputInfo,
        .pInputAssemblyState = &inputAssemblyInfo,
        .pViewportState = &viewportStateInfo,
        .pRasterizationState = &rasterizerInfo,
        .pMultisampleState = &multisamplingInfo,
        .pDepthStencilState = NULL,
        .pColorBlendState = &colorBlendingInfo,
        .pDynamicState = &dynamicState,

        .layout = pipeline->pipelineLayout,
        .renderPass = renderPass,
        .subpass = subpass,
        .basePipelineHandle = VK_NULL_HANDLE,
        .basePipelineIndex = -1,
    };

    if (vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo, NULL, &pipeline->pipeline) != VK_SUCCESS) {
        printf("Failed to create graphics pipeline\n");
        DebugBreak();
    }

    vkDestroyShaderModule(device, vertShaderModule, NULL);
    vkDestroyShaderModule(device, fragShaderModule, NULL);
}

void CreatePipeline() {
    vk.pipeline.vertexPath = "vert.spv";
    vk.pipeline.fragmentPath = "frag.spv";

    vk.pipeline.descriptorSetLayout = vk.descriptorSetLayout;
    vk.pipeline.descriptorSets = vk.descriptorSets;

    R_CreatePipeline(vk.device, &vk.pipeline, vk.renderPass, 0);
}

void CreateInstance() {
    VkApplicationInfo info = {
            .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
            .pApplicationName = "game2",
            .applicationVersion = VK_MAKE_VERSION(1, 0, 0),
            .pEngineName = "NoEngine",
            .engineVersion = VK_MAKE_VERSION(1, 0, 0),
            .apiVersion = VK_API_VERSION_1_0,
    };

    // TODO: Move to the platform layer
    const char *extensions[] = {
            "VK_KHR_surface",
            "VK_EXT_metal_surface",
            "VK_KHR_get_physical_device_properties2",
            VK_EXT_DEBUG_UTILS_EXTENSION_NAME,
            VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME,
    };
    usize extensionCount = ArrayCount(extensions);

    if (!CheckValidationLayerSupport()) {
        printf("Sad validation layer check:(\n");
        DebugBreak();
    }
    
    VkDebugUtilsMessengerCreateInfoEXT createDebugInfo = {
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
        .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
        .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
        .pfnUserCallback = VKDebugCallback,
    };
    
    VkInstanceCreateInfo createInfo = {
            .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
            .pApplicationInfo = &info,
            .enabledExtensionCount = extensionCount,
            .ppEnabledExtensionNames = extensions,
            .enabledLayerCount = ArrayCount(validationLayers),
            .ppEnabledLayerNames = validationLayers,
            .flags = VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR,
            .pNext = &createDebugInfo,
    };

    VkResult result;
    if ((result = vkCreateInstance(&createInfo, NULL, &vk.instance)) != VK_SUCCESS) {
        printf("Failed to create VkInstance:(, %d\n", result);
        DebugBreak();
    }
}

void CreateSurface() {
    if (CreateWindowSurface(vk.instance, NULL, &vk.surface) != VK_SUCCESS) {
        printf("Failed to create window surface\n");
        DebugBreak();
    }   
}

void PickPhysicalDevice() {
    vk.physicalDevice = VK_NULL_HANDLE;
    
    u32 deviceCount = 0;
    vkEnumeratePhysicalDevices(vk.instance, &deviceCount, NULL);
    
    if (deviceCount == 0) {
        printf("Failed to find a vulkan compatible device\n");
        vkDestroyInstance(vk.instance, NULL);
        DebugBreak();
    }
    
    VkPhysicalDevice *devices = ArenaAlloc(&scratchSpace, sizeof(VkPhysicalDevice)*deviceCount);
    vkEnumeratePhysicalDevices(vk.instance, &deviceCount, devices);
    
    for (usize i = 0; i < deviceCount; ++i) {
        if (VKIsDeviceSuitable(devices[i])) {
            vk.physicalDevice = devices[i];
            break;
        }
    }

    if (vk.physicalDevice == VK_NULL_HANDLE) {
        printf("Failed to find suitable physical device\n");
        vkDestroyInstance(vk.instance, NULL);
        DebugBreak();
    }
}

void CreateLogicalDevice() {
    QueueFamilyIndicies indicies = VKFindQueueFamilies(vk.physicalDevice);    
    
    f32 queuePriority = 1.0f;

    usize queueCount = indicies.graphicsFamily != indicies.presentFamily ? 2 : 1;
    VkDeviceQueueCreateInfo queueCreateInfos[2] = {0};
    
    queueCreateInfos[indicies.graphicsFamily].sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueCreateInfos[indicies.graphicsFamily].queueFamilyIndex = indicies.graphicsFamily;
    queueCreateInfos[indicies.graphicsFamily].pQueuePriorities = &queuePriority;
    queueCreateInfos[indicies.graphicsFamily].queueCount += 1;
    
    queueCreateInfos[indicies.presentFamily].sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueCreateInfos[indicies.presentFamily].queueFamilyIndex = indicies.presentFamily;
    queueCreateInfos[indicies.presentFamily].pQueuePriorities = &queuePriority;
    queueCreateInfos[indicies.presentFamily].queueCount += 1;

    VkPhysicalDeviceFeatures deviceFeatures = {0};
    deviceFeatures.samplerAnisotropy = VK_TRUE;
    
    const char *exts[] = {
        "VK_KHR_portability_subset",
        "VK_KHR_swapchain",
//        "VK_KHR_get_physical_device_properties2",
    };
    
    VkDeviceCreateInfo deviceCreateInfo = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pQueueCreateInfos = queueCreateInfos,
        .queueCreateInfoCount = queueCount,
        .pEnabledFeatures = &deviceFeatures,
        .enabledExtensionCount = ArrayCount(exts),
        .ppEnabledExtensionNames = exts,
    };
    
    VkResult result;
    if ((result = vkCreateDevice(vk.physicalDevice, &deviceCreateInfo, NULL, &vk.device)) != VK_SUCCESS) {
        printf("Failed to initialize logical device, %d\n", result);
        DebugBreak();
    }
    
    vkGetDeviceQueue(vk.device, indicies.graphicsFamily, 0, &vk.graphicsQueue);
    vkGetDeviceQueue(vk.device, indicies.presentFamily, 0, &vk.presentQueue);
}

void CreateRenderPass() {
    VkAttachmentDescription colorAttachment = {
        .format = vk.swapChainImageFormat,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        .finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
    };

    VkAttachmentReference colorAttachmentRef = {
        .attachment = 0,
        .layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
    };

    VkSubpassDependency dependency = {
        .srcSubpass = VK_SUBPASS_EXTERNAL,
        .dstSubpass = 0,

        .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        .srcAccessMask = 0,

        .dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
    };

    VkSubpassDescription subpass = {
        .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
        .colorAttachmentCount = 1,
        .pColorAttachments = &colorAttachmentRef,
    };

    VkRenderPassCreateInfo renderPassInfo = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
        .attachmentCount = 1,
        .pAttachments = &colorAttachment,
        .subpassCount = 1,
        .pSubpasses = &subpass,
        .dependencyCount = 1,
        .pDependencies = &dependency,
    };

    if (vkCreateRenderPass(vk.device, &renderPassInfo, NULL, &vk.renderPass) != VK_SUCCESS) {
        printf("Failed to create render pass!\n");
        DebugBreak();
    }
}

void CreateCommandPool() {
    QueueFamilyIndicies queueFamilyIndices = VKFindQueueFamilies(vk.physicalDevice);

    VkCommandPoolCreateInfo poolInfo = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
        .queueFamilyIndex = queueFamilyIndices.graphicsFamily,
    };

    if (vkCreateCommandPool(vk.device, &poolInfo, NULL, &vk.commandPool) != VK_SUCCESS) {
        printf("Failed creating command pool\n");
        DebugBreak();
    }
}

void CreateCommandBuffers() {
    ArraySetLength(vk.commandBuffers, INFLIGHT_FRAME_COUNT);
    VkCommandBufferAllocateInfo allocInfo = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = vk.commandPool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = ArrayLen(vk.commandBuffers),
    };

    if (vkAllocateCommandBuffers(vk.device, &allocInfo, vk.commandBuffers) != VK_SUCCESS) {
        printf("Failed to allocate command buffer!\n");
        DebugBreak();
    }
}

void CreateSyncObjects() {
    VkSemaphoreCreateInfo semaphoreInfo = {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
    };

    VkFenceCreateInfo fenceInfo = {
        .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
        .flags = VK_FENCE_CREATE_SIGNALED_BIT,
    };

    ArraySetLength(vk.imageAvailableSemaphores, INFLIGHT_FRAME_COUNT);
    ArraySetLength(vk.renderFinishedSemaphores, INFLIGHT_FRAME_COUNT);
    ArraySetLength(vk.inFlightFences, INFLIGHT_FRAME_COUNT);

    for (usize i = 0; i < INFLIGHT_FRAME_COUNT; ++i) {
        if (vkCreateSemaphore(vk.device, &semaphoreInfo, NULL, &vk.imageAvailableSemaphores[i]) != VK_SUCCESS 
            || vkCreateSemaphore(vk.device, &semaphoreInfo, NULL, &vk.renderFinishedSemaphores[i]) != VK_SUCCESS 
            || vkCreateFence(vk.device, &fenceInfo, NULL, &vk.inFlightFences[i]) != VK_SUCCESS) {
            printf("Failed to create semaphores\n");
            DebugBreak();
        }
    }
}

u32 FindMemoryType(u32 typeFilter, VkMemoryPropertyFlags properties) {
    VkPhysicalDeviceMemoryProperties memProperties;
    vkGetPhysicalDeviceMemoryProperties(vk.physicalDevice, &memProperties);

    for (u32 i = 0; i < memProperties.memoryTypeCount; ++i) {
        if ((typeFilter & (1 << i)) && (memProperties.memoryTypes[i].propertyFlags & properties) == properties) {
            return i;
        }
    }

    printf("Failed to find suitable memory type!\n");
    DebugBreak();

    return 0;
}

void R_CreateBuffer( VkDevice device, R_VK_Buffer *buffer, b32 map ) {
    buffer->device = device;

    VkBufferCreateInfo bufferInfo = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = buffer->size,
        .usage = buffer->usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };

    if (vkCreateBuffer(device, &bufferInfo, NULL, &buffer->buffer) != VK_SUCCESS) {
        printf("Failed to create buffer\n");
        DebugBreak();
    }

    VkMemoryRequirements memRequirements;
    vkGetBufferMemoryRequirements(device, buffer->buffer, &memRequirements);

    VkMemoryAllocateInfo allocInfo = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = memRequirements.size,
        .memoryTypeIndex = FindMemoryType(memRequirements.memoryTypeBits, buffer->properties),
    };

    if (vkAllocateMemory(device, &allocInfo, NULL, &buffer->memory) != VK_SUCCESS) {
        printf("Failed to allocate buffer memory!\n");
        DebugBreak();
    }

    vkBindBufferMemory(device, buffer->buffer, buffer->memory, 0);

    if (map) {
        vkMapMemory(device, buffer->memory, 0, buffer->size, 0, &buffer->mapped);
    } else {
        buffer->mapped = NULL;
    }
}

void R_UnmapBuffer(R_VK_Buffer *buffer) {
    if (buffer->mapped) {
        vkUnmapMemory(buffer->device, buffer->memory);
        buffer->mapped = NULL;
    }
}

void R_DestroyBuffer(R_VK_Buffer buffer) {
    R_UnmapBuffer(&buffer);

    vkDestroyBuffer(buffer.device, buffer.buffer, NULL);
    vkFreeMemory(buffer.device, buffer.memory, NULL);
}

void R_ReallocBuffer(R_VK_Buffer *buffer) {
    b32 wasMapped = !buffer->mapped;
    R_DestroyBuffer(*buffer);
    R_CreateBuffer(buffer->device, buffer, wasMapped);
}

VkCommandBuffer BeginSingleTimeCommands() { // TODO: Change this
    VkCommandBufferAllocateInfo allocInfo = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandPool = vk.commandPool,
        .commandBufferCount = 1,
    };

    VkCommandBuffer commandBuffer;
    vkAllocateCommandBuffers(vk.device, &allocInfo, &commandBuffer);

    VkCommandBufferBeginInfo beginInfo = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
    };

    vkBeginCommandBuffer(commandBuffer, &beginInfo);

    return commandBuffer;
}

void EndSingleTimeCommands(VkCommandBuffer commandBuffer) { // TODO: Change this
    vkEndCommandBuffer(commandBuffer);

    VkSubmitInfo submitInfo = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .commandBufferCount = 1,
        .pCommandBuffers = &commandBuffer,
    };

    vkQueueSubmit(vk.graphicsQueue, 1, &submitInfo, VK_NULL_HANDLE);
    vkQueueWaitIdle(vk.graphicsQueue);

    vkFreeCommandBuffers(vk.device, vk.commandPool, 1, &commandBuffer);
}

void R_CopyBuffer(R_VK_Buffer src, R_VK_Buffer dst, size_t size) {
    VkCommandBuffer commandBuffer = BeginSingleTimeCommands();

    VkBufferCopy copyRegion = {
        .srcOffset = 0,
        .dstOffset = 0,
        .size = size,
    };
    vkCmdCopyBuffer(commandBuffer, src.buffer, dst.buffer, 1, &copyRegion);

    EndSingleTimeCommands(commandBuffer);    
}

void CreateVertexBuffer() { // NOTE: Idk
    VkDeviceSize bufferSize = sizeof(vertexBuffer);

    R_VK_Buffer stagingBuffer = {0};
    stagingBuffer.size = sizeof(vertexBuffer);
    stagingBuffer.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    stagingBuffer.properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    R_CreateBuffer(vk.device, &stagingBuffer, true);

    MemoryCopy(vertexBuffer, stagingBuffer.mapped, sizeof(vertexBuffer));
    R_UnmapBuffer(&stagingBuffer);

    vk.vertexBuffer.size = sizeof(vertexBuffer);
    vk.vertexBuffer.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    vk.vertexBuffer.properties = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    R_CreateBuffer(vk.device, &vk.vertexBuffer, false);

    R_CopyBuffer(stagingBuffer, vk.vertexBuffer, bufferSize);

    R_DestroyBuffer(stagingBuffer);
}

void CreateIndexBuffer() { // NOTE: Idk
    VkDeviceSize bufferSize = sizeof(indexBuffer);

    R_VK_Buffer stagingBuffer = {0};
    stagingBuffer.size = sizeof(indexBuffer);
    stagingBuffer.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    stagingBuffer.properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    R_CreateBuffer(vk.device, &stagingBuffer, true);

    MemoryCopy(indexBuffer, stagingBuffer.mapped, sizeof(indexBuffer));
    R_UnmapBuffer(&stagingBuffer);
    
    vk.indexBuffer.size = sizeof(indexBuffer);
    vk.indexBuffer.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
    vk.indexBuffer.properties = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    R_CreateBuffer(vk.device, &vk.indexBuffer, false);

    R_CopyBuffer(stagingBuffer, vk.indexBuffer, bufferSize);

    R_DestroyBuffer(stagingBuffer);
}

void CreateUniformBuffers() {
    VkDeviceSize bufferSize = sizeof(Vector2);

    ArraySetLength(vk.uniformBuffers, INFLIGHT_FRAME_COUNT);

    for (usize i = 0; i < INFLIGHT_FRAME_COUNT; ++i) {
        vk.uniformBuffers[i].size = bufferSize;
        vk.uniformBuffers[i].usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
        vk.uniformBuffers[i].properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        R_CreateBuffer(vk.device, &vk.uniformBuffers[i], true);
    }

    bufferSize = sizeof(DrawCmd)*MAX_COMMAND_COUNT;

    for (usize i = 0; i < INFLIGHT_FRAME_COUNT; ++i) {
        vk.drawCmdBuffers[i].size = bufferSize;
        vk.drawCmdBuffers[i].usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
        vk.drawCmdBuffers[i].properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        R_CreateBuffer(vk.device, &vk.drawCmdBuffers[i], true);
    }

    // Some reasonable defaults for the tile buffers, they may change(grow) during runtime

    u32 width, height;
    GetFramebufferSize(&width, &height);

    usize strideW = (usize)Ceil((f32)width/(f32)TILE_SIZE);
    usize strideH = (usize)Ceil((f32)height/(f32)TILE_SIZE);

    ArraySetLength(vk.tiles, strideH*strideW);
    ArraySetLength(vk.tileIndices, ArrayLen(vk.tiles)*INITIAL_TILE_CAP);

    ArraySetLength(vk.tiles, 0);
    ArraySetLength(vk.tileIndices, 0);

    bufferSize = sizeof(Tile) * ArrayCap(vk.tiles);
    printf("%llu\n", bufferSize);
    for (usize i = 0; i < INFLIGHT_FRAME_COUNT; ++i) {
        vk.tileBuffers[i].size = bufferSize;
        vk.tileBuffers[i].usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
        vk.tileBuffers[i].properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        R_CreateBuffer(vk.device, &vk.tileBuffers[i], true);
    }

    bufferSize = sizeof(u32) * ArrayCap(vk.tileIndices);
    for (usize i = 0; i < INFLIGHT_FRAME_COUNT; ++i) {
        vk.tileIndexBuffers[i].size = bufferSize;
        vk.tileIndexBuffers[i].usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
        vk.tileIndexBuffers[i].properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        R_CreateBuffer(vk.device, &vk.tileIndexBuffers[i], true);
    }

    bufferSize = sizeof(TileMetadata);
    for (usize i = 0; i < INFLIGHT_FRAME_COUNT; ++i) {
        vk.tileMetadataBuffers[i].size = bufferSize;
        vk.tileMetadataBuffers[i].usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
        vk.tileMetadataBuffers[i].properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        R_CreateBuffer(vk.device, &vk.tileMetadataBuffers[i], true);
    }
}

void CreateDescriptorPool() { // TODO: Change, will be handled differently
    VkDescriptorPoolSize poolSize = {
        .type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
        .descriptorCount = (u32)INFLIGHT_FRAME_COUNT,
    };

    VkDescriptorPoolSize drawCmdPoolSize = {
        .type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
        .descriptorCount = (u32)INFLIGHT_FRAME_COUNT,
    };

    VkDescriptorPoolSize tilePoolSize = {
        .type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
        .descriptorCount = (u32)INFLIGHT_FRAME_COUNT * 3,
    };

    VkDescriptorPoolSize fontSamplerSize = {
        .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = (u32)INFLIGHT_FRAME_COUNT,
    };

    VkDescriptorPoolSize poolSizes[] = {poolSize, drawCmdPoolSize, tilePoolSize, fontSamplerSize };

    VkDescriptorPoolCreateInfo poolInfo = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .poolSizeCount = ArrayCount(poolSizes),
        .pPoolSizes = poolSizes,
        .maxSets = (u32)INFLIGHT_FRAME_COUNT,
    };

    if (vkCreateDescriptorPool(vk.device, &poolInfo, NULL, &vk.descriptorPool) != VK_SUCCESS) {
        printf("Failed to create descriptor pool!\n");
        DebugBreak();
    }
}

void UpdateDescriptorSets(u32 frame) { // NOTE: This will also change, become more generic
    VkDescriptorBufferInfo bufferInfo = {
        .buffer = vk.uniformBuffers[frame].buffer,
        .offset = 0,
        .range = sizeof(Vector2),
    };

    VkDescriptorBufferInfo drawCmdListBufferInfo = {
        .buffer = vk.drawCmdBuffers[frame].buffer,
        .offset = 0,
        .range = vk.drawCmdBuffers[frame].size,
    };

    VkDescriptorBufferInfo tileBufferInfo = {
        .buffer = vk.tileBuffers[frame].buffer,
        .offset = 0,
        .range = vk.tileBuffers[frame].size,
    };

    VkDescriptorBufferInfo tileIndexBufferInfo = {
        .buffer = vk.tileIndexBuffers[frame].buffer,
        .offset = 0,
        .range = vk.tileIndexBuffers[frame].size,
    };


    VkDescriptorBufferInfo tileMetadataBufferInfo = {
        .buffer = vk.tileMetadataBuffers[frame].buffer,
        .offset = 0,
        .range = vk.tileMetadataBuffers[frame].size,
    };

    VkDescriptorImageInfo fontInfo = {
        .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        .imageView = vk.fontTexture.buffer.view,
        .sampler = vk.fontTexture.sampler,
    };

    VkWriteDescriptorSet descWrite[] = {
        {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = vk.descriptorSets[frame],
            .dstBinding = 0,
            .dstArrayElement = 0,
            .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
            .descriptorCount = 1,
            .pBufferInfo = &bufferInfo,
            .pImageInfo = NULL,
            .pTexelBufferView = NULL,
        },
        {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = vk.descriptorSets[frame],
            .dstBinding = 1,
            .dstArrayElement = 0,
            .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
            .descriptorCount = 1,
            .pBufferInfo = &drawCmdListBufferInfo,
            .pImageInfo = NULL,
            .pTexelBufferView = NULL,
        },
        {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = vk.descriptorSets[frame],
            .dstBinding = 4,
            .dstArrayElement = 0,
            .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
            .descriptorCount = 1,
            .pBufferInfo = &tileBufferInfo,
            .pImageInfo = NULL,
            .pTexelBufferView = NULL,
        },
        {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = vk.descriptorSets[frame],
            .dstBinding = 5,
            .dstArrayElement = 0,
            .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
            .descriptorCount = 1,
            .pBufferInfo = &tileIndexBufferInfo,
            .pImageInfo = NULL,
            .pTexelBufferView = NULL,
        },
        {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = vk.descriptorSets[frame],
            .dstBinding = 3,
            .dstArrayElement = 0,
            .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
            .descriptorCount = 1,
            .pBufferInfo = &tileMetadataBufferInfo,
            .pImageInfo = NULL,
            .pTexelBufferView = NULL,
        },
        {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = vk.descriptorSets[frame],
            .dstBinding = 2,
            .dstArrayElement = 0,
            .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .descriptorCount = 1,
            .pImageInfo = &fontInfo,
        },
    };

    vkUpdateDescriptorSets(vk.device, ArrayCount(descWrite), descWrite, 0, NULL);
}

void CreateDescriptorSets() { // TODO: This will also change
    {
        VkDescriptorSetLayout layouts[INFLIGHT_FRAME_COUNT] = { vk.descriptorSetLayout, vk.descriptorSetLayout, };

        VkDescriptorSetAllocateInfo allocInfo = {
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
            .descriptorPool = vk.descriptorPool,
            .descriptorSetCount = (s32)INFLIGHT_FRAME_COUNT,
            .pSetLayouts = layouts,
        };

        ArraySetLength(vk.descriptorSets, INFLIGHT_FRAME_COUNT);
        if (vkAllocateDescriptorSets(vk.device, &allocInfo, vk.descriptorSets) != VK_SUCCESS) {
            printf("Failed to allocate descriptor sets!\n");
            DebugBreak();
        }

        for (usize i = 0; i < INFLIGHT_FRAME_COUNT; ++i) {
            UpdateDescriptorSets(i);
        }
    }
}

void R_CreateImageBuffer(VkDevice device, R_VK_ImageBuffer *imageBuffer) {
    imageBuffer->device = device;

    VkImageCreateInfo imageInfo = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .extent.width = imageBuffer->width,
        .extent.height = imageBuffer->height,
        .extent.depth = 1,
        .mipLevels = 1,
        .arrayLayers = 1,
        .format = imageBuffer->format,
        .tiling = imageBuffer->tiling,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        .usage = imageBuffer->usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .samples = 1,
    };

    if (vkCreateImage(device, &imageInfo, NULL, &imageBuffer->image) != VK_SUCCESS) {
        printf("Failed to create font image\n");
        DebugBreak();
    }

    VkMemoryRequirements memRequirements;
    vkGetImageMemoryRequirements(device, imageBuffer->image, &memRequirements);

    VkMemoryAllocateInfo allocInfo = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = memRequirements.size,
        .memoryTypeIndex = FindMemoryType(memRequirements.memoryTypeBits, imageBuffer->properties),
    };

    if (vkAllocateMemory(device, &allocInfo, NULL, &imageBuffer->memory) != VK_SUCCESS) {
        printf("Failed to allocate font image memory\n");
        DebugBreak();
    }

    vkBindImageMemory(vk.device, imageBuffer->image, imageBuffer->memory, 0);

    VkImageViewCreateInfo createInfo = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = imageBuffer->image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = imageBuffer->format,
        .subresourceRange = {
            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
            .baseMipLevel = 0,
            .levelCount = 1,
            .baseArrayLayer = 0,
            .layerCount = 1,
        },
    };

    if (vkCreateImageView(device, &createInfo, NULL, &imageBuffer->view) != VK_SUCCESS) {
        printf("Failed to create font image view\n");
        DebugBreak();
    }

    imageBuffer->layout = VK_IMAGE_LAYOUT_UNDEFINED;
}

void R_TransitionImageBufferLayout(R_VK_ImageBuffer *imageBuffer, VkImageLayout layout) {
    VkCommandBuffer commandBuffer = BeginSingleTimeCommands();

    VkImageMemoryBarrier barrier = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .oldLayout = imageBuffer->layout,
        .newLayout = layout,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = imageBuffer->image,
        .subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
        .subresourceRange.baseMipLevel = 0,
        .subresourceRange.levelCount = 1,
        .subresourceRange.baseArrayLayer = 0,
        .subresourceRange.layerCount = 1,
        .srcAccessMask = 0,
        .dstAccessMask = 0,
    };

    VkPipelineStageFlags srcStage = {0};
    VkPipelineStageFlags dstStage = {0};

    if (imageBuffer->layout == VK_IMAGE_LAYOUT_UNDEFINED && layout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;

        srcStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        dstStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    } else if (imageBuffer->layout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL && layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

        srcStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        dstStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    } else {
        printf("Unsupported layout transition\n");
        DebugBreak();
    }

    vkCmdPipelineBarrier(commandBuffer, srcStage, dstStage, 0, 0, NULL, 0, NULL, 1, &barrier);

    EndSingleTimeCommands(commandBuffer);
    
    imageBuffer->layout = layout;
}

void R_CopyBufferToImageBuffer(R_VK_Buffer buffer, R_VK_ImageBuffer imageBuffer) {
    VkCommandBuffer commandBuffer = BeginSingleTimeCommands();

    VkBufferImageCopy region = {
        .bufferOffset = 0,
        .bufferRowLength = 0,
        .bufferImageHeight = 0,
        .imageSubresource = {
            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
            .mipLevel = 0,
            .baseArrayLayer = 0,
            .layerCount = 1,
        },
        .imageOffset = { 0, 0, 0 },
        .imageExtent = {
            imageBuffer.width,
            imageBuffer.height,
            1
        },
    };

    vkCmdCopyBufferToImage(commandBuffer, buffer.buffer, imageBuffer.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);

    EndSingleTimeCommands(commandBuffer);
}

// You must set the buffer format, tiling, usage, props and width and height in the texture before creation
void R_CreateTexture(VkDevice device, R_VK_Texture *texture, void *bitmap, size_t pixelSize) {
    texture->device = device;

    R_VK_Buffer stagingBuffer;
    stagingBuffer.size = texture->buffer.width * texture->buffer.height * pixelSize;
    stagingBuffer.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    stagingBuffer.properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    R_CreateBuffer(device, &stagingBuffer, true);

    memcpy(stagingBuffer.mapped, bitmap, stagingBuffer.size);
    
    R_CreateImageBuffer(device, &texture->buffer);

    R_TransitionImageBufferLayout(&texture->buffer, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    R_CopyBufferToImageBuffer(stagingBuffer, texture->buffer);
    R_TransitionImageBufferLayout(&texture->buffer, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

    R_DestroyBuffer(stagingBuffer);

    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(vk.physicalDevice, &properties);

    // TODO: Expose this
    VkSamplerCreateInfo samplerInfo = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT,
        .anisotropyEnable = VK_TRUE,
        .maxAnisotropy = properties.limits.maxSamplerAnisotropy,
        .borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK,
        .unnormalizedCoordinates = VK_FALSE,
        .compareEnable = VK_FALSE,
        .compareOp = VK_COMPARE_OP_ALWAYS,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,
        .mipLodBias = 0,
        .minLod = 0,
        .maxLod = 0,
    };

    if (vkCreateSampler(device, &samplerInfo, NULL, &texture->sampler) != VK_SUCCESS) {
        printf("Failed to create font sampler!\n");
        DebugBreak();
    }
}

void CreateFontTexture() { // NOTE: Will be changed, cause font atlas will be geneated based on the glyph cache
    usize fontFileSize = 0;
    u8 *fontFile = LoadFile(&vk.fontArena, "JetBrainsMono-Regular.ttf", &fontFileSize);

    stbtt_InitFont(&vk.fontInfo, fontFile, stbtt_GetFontOffsetForIndex(fontFile, 0));

    u8 *bitmap = ArenaAlloc(&scratchSpace, 512*512);

    stbtt_BakeFontBitmap(fontFile, 0, BAKED_FONT_HEIGHT, bitmap, 512, 512, 32, 96, vk.charData);

    VkDeviceSize bitmapSize = 512*512;

    vk.fontTexture.buffer.format = VK_FORMAT_R8_SRGB;
    vk.fontTexture.buffer.tiling = VK_IMAGE_TILING_OPTIMAL;
    vk.fontTexture.buffer.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    vk.fontTexture.buffer.properties = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    vk.fontTexture.buffer.width = 512;
    vk.fontTexture.buffer.height = 512;

    R_CreateTexture(vk.device, &vk.fontTexture, bitmap, sizeof(*bitmap));
}

void RendererBegin(void) {
    ArenaInit(&vk.tileArena, MB(1));
    ArenaInit(&vk.fontArena, MB(4));

    vk.tileMetadata.tileMaskGain = 5;
    vk.tileMetadata.tileMaskOpacity = 0.5;

    CreateInstance();
    CreateSurface();
    PickPhysicalDevice();    
    CreateLogicalDevice();
    
    CreateSwapchain();
    CreateImageViews();

    CreateRenderPass();    
    CreateDescriptorSetLayout();
    CreatePipeline();

    CreateFramebuffers();

    CreateCommandPool();

    CreateFontTexture();
    CreateVertexBuffer();
    CreateIndexBuffer();
    CreateUniformBuffers();

    CreateDescriptorPool();
    CreateDescriptorSets();

    CreateCommandBuffers();

    CreateSyncObjects();
}

void UpdateUniformBuffer() {
    u32 width, height;

    GetFramebufferSize(&width, &height);

    Vector2 resolution = {width, height};

    MemoryCopy(&resolution, vk.uniformBuffers[vk.currentFrame].mapped, sizeof(resolution));
}

static u64 HashXY(u32 x, u32 y) {
    u64 x64 = x;
    u64 y64 = y;

    u64 xMasked = (x64 & 0xAAAAAAAA) | ((x64 & 0x55555555)<<32);
    u64 yMasked = (y64 & 0x55555555) | ((y64 & 0xAAAAAAAA)<<32);

    // return (x64 | (y64<<32));// ^ (x64+y64);
    return (xMasked | yMasked);
}

static TileEntry *FindTileEntry(TileEntryHashSet *set, u32 x, u32 y) {
    u64 hash = HashXY(x,y);

    TileEntryHashSetEntry *row = &set->hashSet[hash%1024];
    TileEntry *current = row->first;
    
    while (current) {
        if (current->hash == hash) return current;
        current = current->next;
    }

    return NULL;
}

static TileEntry *GetTileEntry(TileEntryHashSet *set, u32 x, u32 y) {
    TileEntry *entry = FindTileEntry(set, x, y);
    if (entry) return entry;
    
    u64 hash = HashXY(x,y);

    TileEntryHashSetEntry *row = &set->hashSet[hash%1024];
    TileEntry *current = row->first;

    entry = ArenaAlloc(&vk.tileArena, sizeof(TileEntry));
    MemorySet(entry, sizeof(*entry), 0);
    entry->hash = hash;
    entry->x = x;
    entry->y = y;

    DLLPushBack(row->first, row->last, entry);

    return entry;
}

static void TileEntryAddCmdIndex(TileEntry *entry, u32 idx) {
    if (!entry->first) {
        TileEntryIndexBucket *bucket = ArenaAlloc(&vk.tileArena, sizeof(TileEntryIndexBucket));
        MemorySet(bucket, sizeof(*bucket), 0);
        DLLPushBack(entry->first, entry->last, bucket);
    }

    TileEntryIndexBucket *current = entry->first;

    while (current) {
        if (current->count < ArrayCount(current->indices)) {
            current->indices[current->count++] = idx;
            return;
        } else if (!current->next) {
            TileEntryIndexBucket *bucket = ArenaAlloc(&vk.tileArena, sizeof(TileEntryIndexBucket));
            MemorySet(bucket, sizeof(*bucket), 0);
            DLLPushBack(entry->first, entry->last, bucket);
        }

        current = current->next;
    }
}

void CreateTiles() {
    ArraySetLength(vk.tiles, 0);
    ArraySetLength(vk.tileIndices, 0);

    u32 width, height;
    GetFramebufferSize(&width, &height);

    usize strideW = (usize)Ceil((f32)width/(f32)TILE_SIZE);
    usize strideH = (usize)Ceil((f32)height/(f32)TILE_SIZE);

    vk.tileMetadata.resolution = (Vector2){width, height};
    vk.tileMetadata.tileDims = (Vector2){TILE_SIZE, TILE_SIZE};
    vk.tileMetadata.tileStride = strideW;

    TileEntryHashSet tiles = {0};

    b32 groupEnd = false;
    b32 groupStarted = false;
    b32 groupInit = false;
    u32 groupBeginIdx = 0;

    Vector2 groupAreaP1 = {0};
    Vector2 groupAreaP2 = {0};
    
    for (usize i = 0; i < ArrayLen(vk.drawCmdList); ++i) {
        DrawCmd cmd = vk.drawCmdList[i];

        Vector2 cmdPos = {0};
        Vector2 cmdDims = {0};

        switch (cmd.type) {
            case DrawCmdCircle: {
                cmdPos = Vector2Sub(cmd.positions[0], (Vector2){cmd.radii.x+cmd.glowDistance, cmd.radii.x+cmd.glowDistance});
                cmdDims = (Vector2){2*(cmd.radii.x+cmd.glowDistance), 2*(cmd.radii.x+cmd.glowDistance)};
            } break;
            case DrawCmdLine: {
                Vector2 p1 = {Min(cmd.positions[0].x, cmd.positions[1].x), Min(cmd.positions[0].y, cmd.positions[1].y)};
                Vector2 p2 = {Max(cmd.positions[0].x, cmd.positions[1].x), Max(cmd.positions[0].y, cmd.positions[1].y)};

                cmdPos = Vector2Sub(p1, (Vector2){cmd.radii.x+cmd.glowDistance, cmd.radii.x+cmd.glowDistance});
                cmdDims = Vector2Add(Vector2Abs(Vector2Sub(p2, p1)), (Vector2){2*(cmd.radii.x+cmd.glowDistance), 2*(cmd.radii.x+cmd.glowDistance)});
            } break;
            case DrawCmdRect:
            case DrawCmdRectWithTexture:
            case DrawCmdRectWithFont: {
                cmdPos = Vector2Sub(cmd.positions[0], (Vector2){cmd.glowDistance, cmd.glowDistance});
                cmdDims = (Vector2){2*cmd.glowDistance + cmd.dimensions.x, 2*cmd.glowDistance + cmd.dimensions.y};
            } break;
            case DrawCmdRectLoop: {
                cmdPos = Vector2Sub(cmd.positions[0], (Vector2){cmd.glowDistance+cmd.radii.x, cmd.glowDistance+cmd.radii.x});
                cmdDims = (Vector2){2*(cmd.glowDistance+cmd.radii.x) + cmd.dimensions.x, 2*(cmd.glowDistance+cmd.radii.x) + cmd.dimensions.y};
            } break;
            case DrawCmdGroupBegin: {
                groupStarted = true;
                groupInit = true;
                groupBeginIdx = i;
                continue;
            } break;
            case DrawCmdGroupEnd: {
                groupStarted = false;
                groupEnd = true;
            } break;
            default: continue;
        }

        Vector2 cmdPos2 = Vector2Add(cmdPos, cmdDims);

        if (groupEnd) {
            cmdPos = groupAreaP1;
            cmdPos2 = groupAreaP2;
            groupEnd = false;
        } else if (groupInit) {
            groupAreaP1 = cmdPos;
            groupAreaP2 = cmdPos2;
            groupInit = false;
        } else {
            groupAreaP1 = (Vector2){Min(cmdPos.x, groupAreaP1.x), Min(cmdPos.y, groupAreaP1.y)};
            groupAreaP2 = (Vector2){Max(cmdPos2.x, groupAreaP2.x), Max(cmdPos2.y, groupAreaP2.y)};
        }

        u32 p0x = cmdPos.x/TILE_SIZE;
        u32 p0y = cmdPos.y/TILE_SIZE;
        u32 p1x = cmdPos2.x/TILE_SIZE;
        u32 p1y = cmdPos2.y/TILE_SIZE;

        for (u32 y = p0y; y <= p1y; ++y) {
            for (u32 x = p0x; x <= p1x; ++x) {
                TileEntry *entry = GetTileEntry(&tiles, x, y);
                if (groupStarted && !entry->grouping) {
                    TileEntryAddCmdIndex(entry, groupBeginIdx);
                }
                entry->grouping = groupStarted;
                TileEntryAddCmdIndex(entry, i);
            }
        }
    }

    for (usize y = 0; y < strideH; ++y) {
        for (usize x = 0; x < strideW; ++x) {
            Tile tile = {
                .base = ArrayLen(vk.tileIndices),
                .count = 0,
            };

            TileEntry *entry = FindTileEntry(&tiles, x, y);

            if (entry) {
                TileEntryIndexBucket *current = entry->first;

                while (current) {
                    for (usize i = 0; i < current->count; ++i) {
                        ArrayPush(vk.tileIndices, current->indices[i]);
                    }

                    current = current->next;
                }
            }

            tile.count = ArrayLen(vk.tileIndices) - tile.base;

            ArrayPush(vk.tiles, tile);
        }
    }

    ArenaReset(&vk.tileArena);
}

void UpdateDrawCmdList() { // NOTE: This could use a generic helper
    CreateTiles();

    if (ArrayLen(vk.drawCmdList) > vk.drawCmdBuffers[0].size/sizeof(DrawCmd)) {
        vkDeviceWaitIdle(vk.device);

        VkDeviceSize bufferSize = sizeof(DrawCmd) * ArrayCap(vk.drawCmdList);

        for (usize i = 0; i < INFLIGHT_FRAME_COUNT; ++i) {
            vk.drawCmdBuffers[i].size = bufferSize;
            R_ReallocBuffer(&vk.drawCmdBuffers[i]);
        }
    }

    MemoryCopy(vk.drawCmdList, vk.drawCmdBuffers[vk.currentFrame].mapped, sizeof(DrawCmd)*ArrayLen(vk.drawCmdList));

    ArraySetLength(vk.drawCmdList, 0);
}

void UpdateTiles() {
    if (ArrayLen(vk.tiles) > vk.tileBuffers[0].size/sizeof(Tile) || ArrayLen(vk.tileIndices) > vk.tileIndexBuffers[0].size/sizeof(u32)) {
        vkDeviceWaitIdle(vk.device);

        if (ArrayLen(vk.tiles) > vk.tileBuffers[0].size/sizeof(Tile)) {
            VkDeviceSize bufferSize = sizeof(Tile) * ArrayCap(vk.tiles);
            for (usize i = 0; i < INFLIGHT_FRAME_COUNT; ++i) {
                vk.tileBuffers[i].size = bufferSize;
                R_ReallocBuffer(&vk.tileBuffers[i]);
            }
        }

        if (ArrayLen(vk.tileIndices) > vk.tileIndexBuffers[0].size/sizeof(u32)) {
            VkDeviceSize bufferSize = sizeof(u32) * ArrayCap(vk.tileIndices);
            for (usize i = 0; i < INFLIGHT_FRAME_COUNT; ++i) {
                vk.tileIndexBuffers[i].size = bufferSize;
                R_ReallocBuffer(&vk.tileIndexBuffers[i]);
            }
        }
    }

    MemoryCopy(vk.tiles, vk.tileBuffers[vk.currentFrame].mapped, sizeof(Tile)*ArrayLen(vk.tiles));
    MemoryCopy(vk.tileIndices, vk.tileIndexBuffers[vk.currentFrame].mapped, sizeof(u32)*ArrayLen(vk.tileIndices));
    MemoryCopy(&vk.tileMetadata, vk.tileMetadataBuffers[vk.currentFrame].mapped, sizeof(vk.tileMetadata));
}

void RendererSubmitFrame() { // TODO: Change, currently very hardcoded
    vkWaitForFences(vk.device, 1, &vk.inFlightFences[vk.currentFrame], VK_TRUE, UINT64_MAX);

    u32 imageIndex;
    VkResult result = vkAcquireNextImageKHR(vk.device, vk.swapchain, UINT64_MAX, vk.imageAvailableSemaphores[vk.currentFrame], VK_NULL_HANDLE, &imageIndex);

    UpdateDescriptorSets(vk.currentFrame);

    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        RecreateSwapchain();
        return;
    } else if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
        printf("Failed to acquire swapchain image\n");
        DebugBreak();
    }

    vkResetFences(vk.device, 1, &vk.inFlightFences[vk.currentFrame]);

    vkResetCommandBuffer(vk.commandBuffers[vk.currentFrame], 0);
    RecordCommandBuffer(vk.commandBuffers[vk.currentFrame], imageIndex);

    UpdateUniformBuffer();
    UpdateDrawCmdList();
    UpdateTiles();

    VkSemaphore waitSemaphores[] = {vk.imageAvailableSemaphores[vk.currentFrame]};
    VkSemaphore signalSemaphores[] = {vk.renderFinishedSemaphores[vk.currentFrame]};
    VkPipelineStageFlags waitStages[] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};

    VkSubmitInfo submitInfo = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = waitSemaphores,
        .pWaitDstStageMask = waitStages,
        .commandBufferCount = 1,
        .pCommandBuffers = &vk.commandBuffers[vk.currentFrame],

        .signalSemaphoreCount = 1,
        .pSignalSemaphores = signalSemaphores,
    };

    if (vkQueueSubmit(vk.graphicsQueue, 1, &submitInfo, vk.inFlightFences[vk.currentFrame]) != VK_SUCCESS) {
        printf("Failed to submit draw command buffer\n");
        DebugBreak();
    }
    
    VkSwapchainKHR swapChains[] = {vk.swapchain};
    
    VkPresentInfoKHR presentInfo = {
        .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = signalSemaphores,

        .swapchainCount = 1,
        .pSwapchains = swapChains,
        .pImageIndices = &imageIndex,
        
        .pResults = NULL,
    };

    result = vkQueuePresentKHR(vk.presentQueue, &presentInfo);
    
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || DidFramebufferResize()) {
        RecreateSwapchain();
    } else if (result != VK_SUCCESS) {
        printf("Failed to present swapchain\n");
        DebugBreak();
    }

    vk.currentFrame = (vk.currentFrame + 1) % INFLIGHT_FRAME_COUNT;
}

void RendererEnd(void) { // TODO: Cleanup, currently we leak a ton o stuff
    vkDeviceWaitIdle(vk.device);

    for (usize i = 0; i < INFLIGHT_FRAME_COUNT; ++i) {
        R_DestroyBuffer(vk.uniformBuffers[i]);
    }

    ArrayFree(vk.uniformBuffers);

    vkDestroyDescriptorPool(vk.device, vk.descriptorPool, NULL);
    ArrayFree(vk.descriptorSets);
    vkDestroyDescriptorSetLayout(vk.device, vk.descriptorSetLayout, NULL);
    
    R_DestroyBuffer(vk.indexBuffer);
    R_DestroyBuffer(vk.vertexBuffer);

    for (usize i = 0; i < INFLIGHT_FRAME_COUNT; ++i) {
        vkDestroySemaphore(vk.device, vk.imageAvailableSemaphores[i], NULL);
        vkDestroySemaphore(vk.device, vk.renderFinishedSemaphores[i], NULL);
        vkDestroyFence(vk.device, vk.inFlightFences[i], NULL);
    }
    ArrayFree(vk.imageAvailableSemaphores);
    ArrayFree(vk.renderFinishedSemaphores);
    ArrayFree(vk.inFlightFences);

    vkDestroyCommandPool(vk.device, vk.commandPool, NULL);

    CleanupSwapchain();
    ArrayFree(vk.swapchainFramebuffers);
    ArrayFree(vk.swapChainImageViews);

    R_DestroyPipeline(vk.pipeline);
    vkDestroyRenderPass(vk.device, vk.renderPass, NULL);

    vkDestroyDevice(vk.device, NULL);
    vkDestroySurfaceKHR(vk.instance, vk.surface, NULL);
    vkDestroyInstance(vk.instance, NULL);
}

static void AddDrawCmd(DrawCmd cmd) { // NOTE: Helper probably unnecessary
    ArrayPush(vk.drawCmdList, cmd);
}

void SetGlowColor(Vector4 color) {
    vk.glowColor = color;
}

void SetGlowDistance(f32 distance) {
    vk.glowDistance = distance;
}

void DrawCircleEx(Vector2 pos, f32 radius, Vector4 colorInner, Vector4 colorOuter, f32 glowStrength) {
    DrawCmd cmd = {
            .type = DrawCmdCircle,
            .positions = {pos},
            .radii = {radius},
            .colors = {
                    colorInner,
                    colorOuter,
            },
            .glowDistance = vk.glowDistance,
            .glowColor = vk.glowColor,
            .glowStrength = glowStrength,
            .texCoords = {0, 0, 1, 1},
    };

    AddDrawCmd(cmd);
}

void DrawRectangleEx(Vector2 pos, Vector2 dims, Vector4 roundness, Vector4 color, f32 glowStrength) {
    DrawRectangleGradientEx(pos, dims, roundness, color, color, color, color, glowStrength);
}

void DrawRectangleGradientEx(Vector2 pos, Vector2 dims, Vector4 roundness, Vector4 colorUL, Vector4 colorUR, Vector4 colorBL, Vector4 colorBR, f32 glowStrength) {
    DrawCmd cmd = {
            .type = DrawCmdRect,
            .positions = {pos},
            .dimensions = dims,
            .radii = roundness,
            .colors = {
                    colorUL,
                    colorUR,
                    colorBL,
                    colorBR,
            },
            .glowDistance = vk.glowDistance,
            .glowColor = vk.glowColor,
            .glowStrength = glowStrength,
            .texCoords = {0, 0, 1, 1},
    };

    AddDrawCmd(cmd);
}

void DrawRectangleOutlineEx(Vector2 pos, Vector2 dims, Vector4 roundness, f32 thickness, Vector4 color, f32 glowStrength) {
    DrawRectangleOutlineGradientEx(pos, dims, roundness, thickness, color, color, color, color, glowStrength);
}

void DrawRectangleOutlineGradientEx(Vector2 pos, Vector2 dims, Vector4 roundness, f32 thickness, Vector4 colorUL, Vector4 colorUR, Vector4 colorBL, Vector4 colorBR, f32 glowStrength) {
    DrawCmd cmd = {
        .type = DrawCmdRectLoop,
        .positions = {pos, {thickness}},
        .dimensions = dims,
        .radii = roundness,
        .colors = {
            colorUL,
            colorUR,
            colorBL,
            colorBR,
        },
        .glowDistance = vk.glowDistance,
        .glowColor = vk.glowColor,
        .glowStrength = glowStrength,
        .texCoords = {0, 0, 1, 1},
    };

    AddDrawCmd(cmd);
}

void DrawLineEx(Vector2 p1, Vector2 p2, f32 width, Vector4 colorP1, Vector4 colorP2, f32 glowStrength) {
    DrawCmd cmd = {
        .type = DrawCmdLine,
        .positions = {
                p1,
                p2,
        },
        .dimensions = {width},
        .colors = {colorP1, colorP2},
        .glowDistance = vk.glowDistance,
        .glowColor = vk.glowColor,
        .glowStrength = glowStrength,
        .texCoords = {0, 0, 1, 1},
    };

    AddDrawCmd(cmd);
}

Vector2 R_DrawCodepoint(Vector2 position, u32 codepoint, f32 size, Vector4 tint) {
    if (codepoint < 32 || codepoint > 32+96) {
        return (Vector2){0};
    }

    f32 scale = size/BAKED_FONT_HEIGHT;

    Vector2 p = {0};

    stbtt_aligned_quad q;
    stbtt_GetBakedQuad(vk.charData, 512,512, codepoint-32, &p.x,&p.y,&q,1);

    f32 w = (q.x1-q.x0)*scale;
    f32 h = (q.y1-q.y0)*scale;

    if ((w != 0) && (h != 0)) {
        DrawCmd cmd = {
            .type = DrawCmdRectWithFont,
            .positions = {
                {position.x, position.y + q.y0*scale},
            },
            .dimensions = {w, h},
            .colors = {tint, tint, tint, tint},
            .texCoords = {q.s0, q.t0, q.s1, q.t1},
        };

        AddDrawCmd(cmd);
    }

    if (vk.charData[codepoint-32].xadvance == 0) position.x += w;
    else position.x += vk.charData[codepoint-32].xadvance*scale;

    return position;
}

Vector2 R_GetGlyphDimensions(u32 codepoint, f32 size) {
    if (codepoint < 32 || codepoint > 32+96) {
        return (Vector2){0};
    }

    Vector2 p = {0};

    f32 scale = size/BAKED_FONT_HEIGHT;

    stbtt_aligned_quad q;
    stbtt_GetBakedQuad(vk.charData, 512,512, codepoint-32, &p.x,&p.y,&q,1);

    f32 w = (q.x1-q.x0)*scale;
    f32 h = (q.y1-q.y0)*scale;

    return (Vector2){w,h};
}

f32 R_GetGlyphAdvance(u32 codepoint, f32 size) {
    if (codepoint < 32 || codepoint > 32+96) {
        return 0;
    }

    f32 scale = size/BAKED_FONT_HEIGHT;

    return vk.charData[codepoint-32].xadvance*scale; 
}

f32 R_GetFontBaseline(f32 size) {
    int x0, y0, x1, y1;
    stbtt_GetFontBoundingBox(&vk.fontInfo, &x0, &y0, &x1, &y1);

    float SF = stbtt_ScaleForPixelHeight(&vk.fontInfo, fontSize);

    return SF*-y0;
}

void GroupBegin(void) {
    DrawCmd cmd = { .type = DrawCmdGroupBegin, };
    AddDrawCmd(cmd);
}

void GroupEnd(void) {
    DrawCmd cmd = { .type = DrawCmdGroupEnd, };
    AddDrawCmd(cmd);
}

void SetTileMaskEn(b32 en) {
    vk.tileMetadata.tileMask = en;
}

void SetTileMaskGain(f32 gain) {
    vk.tileMetadata.tileMaskGain = gain;
}

void SetTileMaskOpacity(f32 opacity) {
    vk.tileMetadata.tileMaskOpacity = opacity;
}
