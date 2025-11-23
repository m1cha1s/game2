//
// Created by Michał Sulej on 14/10/2025.
//

#include "platform.h"
#include "platform_vulkan.h"

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

// TODO: Remove these pesky libs
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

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
    ssize lastClipIdx;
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

const Vertex3D vertex3DBuffer[] = {
    { {-0.5, -0.5, 0}, {0, 0}, {1, 0, 0} },
    { {-0.5, 0.5, 0}, {0, 1}, {0, 1, 0} },
    { {0.5, -0.5, 0}, {1, 0}, {0, 0, 1} },
};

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
    
    R_VK_ImageBuffer intermediateImages;
    R_VK_ImageBuffer depthBuffer;
    
    VkRenderPass renderPass;
    
    R_VK_Pipeline pipeline2D;
    R_VK_Pipeline pipeline3D;
    
    VkFramebuffer *swapchainFramebuffers;
    
    VkCommandPool commandPool;
    VkCommandBuffer *commandBuffers;
    
    s32 currentFrame;
    u32 imageIndex;
    
    VkSemaphore *imageAvailableSemaphores;
    VkSemaphore *renderFinishedSemaphores;
    VkFence *inFlightFences;
    
    R_VK_Buffer vertexBuffer;
    R_VK_Buffer indexBuffer;
    
    R_VK_Buffer vertex3DBuffer;
    
    VkDescriptorPool descriptorPool;
    VkDescriptorPool materialDescriptorPool;
    
    MVP mvp;
    R_VK_Buffer *mvpBuffers;
    R_VK_Buffer *uniformBuffers;
    
    R_VK_DescriptorSet descriptorSets2D[INFLIGHT_FRAME_COUNT];
    R_VK_DescriptorSet descriptorSets3D[INFLIGHT_FRAME_COUNT];
    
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
    
    Vector4 *clipRectStack;
    Vector4 clipRect;
    
    Arena tileArena;
    
    Tile *tiles;
    u32 *tileIndices;
    TileMetadata tileMetadata;
    
    R_VK_Buffer tileBuffers[INFLIGHT_FRAME_COUNT];
    R_VK_Buffer tileIndexBuffers[INFLIGHT_FRAME_COUNT];
    R_VK_Buffer tileMetadataBuffers[INFLIGHT_FRAME_COUNT];
    
    R_VK_Texture albedoTexture;
    
    Arena keyStringStore;
    
    Arena meshArena;
    R_VK_Mesh *meshPool;
    R_VK_MeshEntry meshCache[1024];
    
    Arena materialArena;
    R_VK_Material *materialPool;
    R_VK_MaterialEntry materialCache[1024];
    
    Arena modelArena;
    R_VK_Model *modelPool;
    R_VK_ModelEntry modelCache[1024];
    
    Arena textureArena;
    R_VK_TextureCache *texturePool;
    R_VK_TextureCacheEntry textureCache[1024];
} vk = {0};

#include "vulkan_renderer_helpers.c"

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

void RecordBeginCommandBuffer(VkCommandBuffer cmdBuffer, u32 imageIndex) {
    VkCommandBufferBeginInfo beginInfo = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags  = 0,
        .pInheritanceInfo = NULL,
    };
    
    if (vkBeginCommandBuffer(cmdBuffer, &beginInfo) != VK_SUCCESS) {
        printf("Failed to begin command buffer!\n");
        DebugBreak();
    }
    
    VkClearValue clearColor = {{0.0f, 0.0f, 0.0f, 1.0f}};
    VkClearValue clearDepth = {1.f, 0};
    
    VkClearValue clearValues[] = {clearColor, clearColor, clearDepth};
    
    VkRenderPassBeginInfo renderPassInfo = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass = vk.renderPass,
        .framebuffer = vk.swapchainFramebuffers[imageIndex],
        
        .renderArea.offset = { 0, 0 },
        .renderArea.extent = vk.swapChainExtent,
        
        .clearValueCount = ArrayCount(clearValues),
        .pClearValues = clearValues,
    };
    
    vkCmdBeginRenderPass(cmdBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);
    
    vkCmdBindPipeline(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.pipeline3D.pipeline);
    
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
}

void RecordEndCommandBuffer(VkCommandBuffer cmdBuffer, u32 imageIndex) {
    vkCmdNextSubpass(cmdBuffer, VK_SUBPASS_CONTENTS_INLINE);
    
    vkCmdBindPipeline(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.pipeline2D.pipeline);
    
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
    
    VkDescriptorSet sets[] = {vk.descriptorSets2D[vk.currentFrame].set};
    vkCmdBindDescriptorSets(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.pipeline2D.pipelineLayout, 0, ArrayCount(sets), sets, 0, NULL);
    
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
    
    /* u32 imageCount = swapChainSupport.capabilities.minImageCount + 1; */
    /* if (swapChainSupport.capabilities.maxImageCount > 0 && imageCount > swapChainSupport.capabilities.maxImageCount) { */
    /* imageCount = swapChainSupport.capabilities.maxImageCount; */
    /* } */
    
    u32 imageCount = Clamp(swapChainSupport.capabilities.minImageCount, INFLIGHT_FRAME_COUNT, swapChainSupport.capabilities.maxImageCount);
    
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
    
    vk.intermediateImages.width = vk.swapChainExtent.width;
    vk.intermediateImages.height = vk.swapChainExtent.height;
    vk.intermediateImages.format = VK_FORMAT_R8G8B8A8_SRGB;
    vk.intermediateImages.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT;
    vk.intermediateImages.properties = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    vk.intermediateImages.aspect = VK_IMAGE_ASPECT_COLOR_BIT;
    R_CreateImageBuffer(vk.device, &vk.intermediateImages);
    vk.intermediateImages.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL; // Note: this is a hack
    
    vk.depthBuffer.width = vk.swapChainExtent.width;
    vk.depthBuffer.height = vk.swapChainExtent.height;
    vk.depthBuffer.format = VK_FORMAT_D32_SFLOAT;
    vk.depthBuffer.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    vk.depthBuffer.properties = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    vk.depthBuffer.aspect = VK_IMAGE_ASPECT_DEPTH_BIT;
    R_CreateImageBuffer(vk.device, &vk.depthBuffer);
    R_TransitionImageBufferLayout(&vk.depthBuffer, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
}

void CreateFramebuffers() {
    ArraySetLength(vk.swapchainFramebuffers, ArrayLen(vk.swapChainImageViews));
    
    for (usize i = 0; i < ArrayLen(vk.swapChainImageViews); ++i) {
        VkImageView attachments[] = {
            vk.swapChainImageViews[i],
            vk.intermediateImages.view,
            vk.depthBuffer.view,
        };
        
        VkFramebufferCreateInfo framebufferInfo = {
            .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
            .renderPass = vk.renderPass,
            .attachmentCount = ArrayCount(attachments),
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
    
    R_DestroyImageBuffer(vk.intermediateImages);
    R_DestroyImageBuffer(vk.depthBuffer);
    
    vkDestroySwapchainKHR(vk.device, vk.swapchain, NULL);
}

void RecreateSwapchain() {
    vkDeviceWaitIdle(vk.device);
    
    CleanupSwapchain();
    CreateSwapchain();
    CreateImageViews();
    CreateFramebuffers();
}

void CreateDescriptorSets() {
    R_VK_DescriptorSet *sets[INFLIGHT_FRAME_COUNT*2] = {NULL};
    
    for (int i = 0; i < INFLIGHT_FRAME_COUNT; ++i) {
        R_VK_Descriptor *descriptors2d = NULL;
        R_VK_Descriptor *descriptors3d = NULL;
        
        ArrayPush(descriptors2d, ((R_VK_Descriptor){
                                      .type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                                      .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
                                      .binding = 0,
                                      .buffer = &vk.uniformBuffers[i],
                                  }));
        ArrayPush(descriptors2d, ((R_VK_Descriptor){
                                      .type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                      .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
                                      .binding = 1,
                                      .buffer = &vk.drawCmdBuffers[i],
                                  }));
        ArrayPush(descriptors2d, ((R_VK_Descriptor){
                                      .type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                      .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
                                      .binding = 4,
                                      .buffer = &vk.tileBuffers[i],
                                  }));
        ArrayPush(descriptors2d, ((R_VK_Descriptor){
                                      .type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                      .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
                                      .binding = 5,
                                      .buffer = &vk.tileIndexBuffers[i],
                                  }));
        ArrayPush(descriptors2d, ((R_VK_Descriptor){
                                      .type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                      .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
                                      .binding = 3,
                                      .buffer = &vk.tileMetadataBuffers[i],
                                  }));
        ArrayPush(descriptors2d, ((R_VK_Descriptor){
                                      .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                                      .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
                                      .binding = 2,
                                      .texture = &vk.fontTexture,
                                  }));
        ArrayPush(descriptors2d, ((R_VK_Descriptor){
                                      .type = VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT,
                                      .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
                                      .binding = 6,
                                      .imageBuffer = &vk.intermediateImages,
                                  }));
        
        vk.descriptorSets2D[i].descriptors = descriptors2d;
        
        ArrayPush(descriptors3d, ((R_VK_Descriptor){
                                      .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                                      .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
                                      .binding = 1,
                                      .texture = &vk.albedoTexture,
                                  }));
        
        vk.descriptorSets3D[i].descriptors = descriptors3d;
        
        sets[i*2] = &vk.descriptorSets2D[i];
        sets[i*2+1] = &vk.descriptorSets3D[i];
    }
    
    R_CreateDescriptorSetLayouts(vk.device, sets, ArrayCount(sets));
    R_CreateDescriptorPool(vk.device, &vk.descriptorPool, sets, ArrayCount(sets));
    R_CreateDescriptorSets(vk.device, sets, ArrayCount(sets), vk.descriptorPool);
}

void CreatePipeline() {
    {
        vk.pipeline2D.vertexPath = "vert.spv";
        vk.pipeline2D.fragmentPath = "frag.spv";
        
        vk.pipeline2D.descriptorSetLayout = vk.descriptorSets2D[0].layout;
        vk.pipeline2D.depth_test = false;
        vk.pipeline2D.depth_write = false;
        
        VkVertexInputBindingDescription bindingDesc = {
            .binding = 0,
            .stride = sizeof(Vertex),
            .inputRate = VK_VERTEX_INPUT_RATE_VERTEX,
        };
        
        VkVertexInputAttributeDescription attrDesc[] = {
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
        
        R_CreatePipeline(vk.device, &vk.pipeline2D, vk.renderPass, 1, bindingDesc, attrDesc, ArrayCount(attrDesc), NULL, 0);
    }
    
    {
        vk.pipeline3D.vertexPath = "shader3D.vert.spv";
        vk.pipeline3D.fragmentPath = "shader3D.frag.spv";
        
        vk.pipeline3D.descriptorSetLayout = vk.descriptorSets3D[0].layout;
        vk.pipeline3D.depth_test = true;
        vk.pipeline3D.depth_write = true;
        
        VkVertexInputBindingDescription bindingDesc = {
            .binding = 0,
            .stride = sizeof(Vertex3D),
            .inputRate = VK_VERTEX_INPUT_RATE_VERTEX,
        };
        
        VkVertexInputAttributeDescription attrDesc[] = {
            {
                .binding = 0,
                .location = 0,
                .format = VK_FORMAT_R32G32B32_SFLOAT,
                .offset = (u32)OffsetOf(Vertex3D, pos),
            },
            {
                .binding = 0,
                .location = 1,
                .format = VK_FORMAT_R32G32_SFLOAT,
                .offset = (u32)OffsetOf(Vertex3D, uv),
            },
            {
                .binding = 0,
                .location = 2,
                .format = VK_FORMAT_R32G32B32_SFLOAT,
                .offset = (uint32_t)offsetof(Vertex3D, normal),
            },
        };
        
        VkPushConstantRange pushConstants[] = {
            {
                .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
                .offset = 0,
                .size = sizeof(MVP),
            }
        };
        
        R_CreatePipeline(vk.device, &vk.pipeline3D, vk.renderPass, 0, bindingDesc, attrDesc, ArrayCount(attrDesc), pushConstants, ArrayCount(pushConstants));
    }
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
    
    const char *baseExtensions[] = {
        "VK_KHR_surface",
        "VK_MVK_macos_surface",
        
#ifdef VK_VALIDATION
        "VK_KHR_get_physical_device_properties2",
        VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME,
#endif
    };
    
    const char **extensions = NULL;
    const char **enabledLayers = NULL;
    
    for (size_t i = 0; i < ArrayCount(baseExtensions); ++i) {
        ArrayPush(extensions, baseExtensions[i]);
    }
    
    VkDebugUtilsMessengerCreateInfoEXT createDebugInfo = {
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
        .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
        .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
        .pfnUserCallback = VKDebugCallback,
    };
    
    void *debugLayer = NULL;
    
    if (!CheckValidationLayerSupport()) {
        printf("Sad validation layer check:(\n");
        /* DebugBreak(); */
    } else {
        ArrayPush(extensions, VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        for (int i = 0; i < ArrayCount(validationLayers); ++i) {
            ArrayPush(enabledLayers, validationLayers[i]);
        }
        debugLayer = &createDebugInfo;
    }
    
    VkInstanceCreateInfo createInfo = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &info,
        .enabledExtensionCount = ArrayLen(extensions),
        .ppEnabledExtensionNames = extensions,
        .enabledLayerCount = ArrayLen(enabledLayers),
        .ppEnabledLayerNames = enabledLayers,
#ifndef VK_VALIDATION
        .flags = 0,
#else
        .flags = VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR,
#endif
        .pNext = debugLayer,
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
    VkAttachmentDescription attachments[] = {
        {
            .format = vk.swapChainImageFormat,
            .samples = VK_SAMPLE_COUNT_1_BIT,
            .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
            .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
            .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
            .finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
        },
        {
            .format = vk.intermediateImages.format,
            .samples = VK_SAMPLE_COUNT_1_BIT,
            .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, // WHY?
            .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE, // WHY?
            .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
            .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
            .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
            .finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        },
        {
            .format = vk.depthBuffer.format,
            .samples = VK_SAMPLE_COUNT_1_BIT,
            .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, // WHY?
            .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE, // WHY?
            .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
            .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
            .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
            .finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
        },
    };
    
    VkSubpassDescription subpasses[2] = {0};
    VkSubpassDependency dependencies[3] = {0};
    
    VkAttachmentReference colorRef = { 1, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
    VkAttachmentReference depth_ref = { 2, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL };
    
    subpasses[0].pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpasses[0].colorAttachmentCount = 1;
    subpasses[0].pColorAttachments = &colorRef;
    subpasses[0].pDepthStencilAttachment = &depth_ref;
    
    VkAttachmentReference viewportRef = { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
    VkAttachmentReference colorInputRef = { 1, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    
    subpasses[1].pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpasses[1].colorAttachmentCount = 1;
    subpasses[1].pColorAttachments = &viewportRef;
    subpasses[1].inputAttachmentCount = 1;
    subpasses[1].pInputAttachments = &colorInputRef;
    // subpasses[1].pDepthStencilAttachemnt = &depthRef; // TODO
    
    // TODO depth testing
    
    dependencies[0].srcSubpass = VK_SUBPASS_EXTERNAL;
    dependencies[0].dstSubpass = 0;
    dependencies[0].srcStageMask = VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    dependencies[0].dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dependencies[0].srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    dependencies[0].dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    
    dependencies[1].srcSubpass = VK_SUBPASS_EXTERNAL;
    dependencies[1].dstSubpass = 0;
    dependencies[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependencies[1].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependencies[1].srcAccessMask = 0;
    dependencies[1].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    
    dependencies[2].srcSubpass = 0;
    dependencies[2].dstSubpass = 1;
    dependencies[2].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependencies[2].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    dependencies[2].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dependencies[2].dstAccessMask = VK_ACCESS_INPUT_ATTACHMENT_READ_BIT;
    dependencies[2].dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;
    
    VkRenderPassCreateInfo renderPassInfo = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
        .attachmentCount = ArrayCount(attachments),
        .pAttachments = attachments,
        .subpassCount = ArrayCount(subpasses),
        .pSubpasses = subpasses,
        .dependencyCount = ArrayCount(dependencies),
        .pDependencies = dependencies,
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

void CreateVertexBuffer() { // NOTE: Idk
    {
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
    {
        VkDeviceSize bufferSize = sizeof(vertex3DBuffer);
        
        R_VK_Buffer stagingBuffer = {0};
        stagingBuffer.size = sizeof(vertex3DBuffer);
        stagingBuffer.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
        stagingBuffer.properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        R_CreateBuffer(vk.device, &stagingBuffer, true);
        
        MemoryCopy(vertex3DBuffer, stagingBuffer.mapped, sizeof(vertex3DBuffer));
        R_UnmapBuffer(&stagingBuffer);
        
        vk.vertex3DBuffer.size = sizeof(vertex3DBuffer);
        vk.vertex3DBuffer.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        vk.vertex3DBuffer.properties = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        R_CreateBuffer(vk.device, &vk.vertex3DBuffer, false);
        
        R_CopyBuffer(stagingBuffer, vk.vertex3DBuffer, bufferSize);
        
        R_DestroyBuffer(stagingBuffer);
    }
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
    
    ArraySetLength(vk.mvpBuffers, INFLIGHT_FRAME_COUNT);
    
    for (usize i = 0; i < INFLIGHT_FRAME_COUNT; ++i) {
        vk.mvpBuffers[i].size = sizeof(MVP);
        vk.mvpBuffers[i].usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
        vk.mvpBuffers[i].properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        R_CreateBuffer(vk.device, &vk.mvpBuffers[i], true);
    }
    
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

void CreateDescriptorPool() {
    VkDescriptorPoolSize albedoSizes = {
        .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = (u32)MAX_MATERIAL_COUNT,
    };
    
    VkDescriptorPoolSize poolSizes[] = {albedoSizes};
    
    VkDescriptorPoolCreateInfo poolInfo = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .poolSizeCount = ArrayCount(poolSizes),
        .pPoolSizes = poolSizes,
        .maxSets = (u32)MAX_MATERIAL_COUNT,
    };
    
    if (vkCreateDescriptorPool(vk.device, &poolInfo, NULL, &vk.materialDescriptorPool) != VK_SUCCESS) {
        printf("Failed to create descriptor pool!\n");
        DebugBreak();
    }
}

void UpdateDescriptorSets(u32 frame) { // NOTE: This will also change, become more generic
    R_VK_DescriptorSet *sets[] = { &vk.descriptorSets2D[frame], &vk.descriptorSets3D[frame] };
    
    R_UpdateDescriptorSets(vk.device, sets, ArrayCount(sets));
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
    vk.fontTexture.buffer.aspect = VK_IMAGE_ASPECT_COLOR_BIT;
    
    R_CreateTexture(vk.device, &vk.fontTexture, bitmap, sizeof(*bitmap));
}

void CreateAlbedoTexture() {
    vk.albedoTexture.buffer.format = VK_FORMAT_R8G8B8A8_SRGB;
    vk.albedoTexture.buffer.tiling = VK_IMAGE_TILING_OPTIMAL;
    vk.albedoTexture.buffer.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    vk.albedoTexture.buffer.properties = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    vk.albedoTexture.buffer.width = 32;
    vk.albedoTexture.buffer.height = 32;
    vk.albedoTexture.buffer.aspect = VK_IMAGE_ASPECT_COLOR_BIT;
    
    R_CreateTexture(vk.device, &vk.albedoTexture, NULL, 0);
}

void RendererBegin(void) {
    ArenaInit(&vk.tileArena, MB(1));
    ArenaInit(&vk.fontArena, MB(4));
    ArenaInit(&vk.meshArena, MB(4));
    ArenaInit(&vk.modelArena, MB(1));
    ArenaInit(&vk.materialArena, MB(4));
    ArenaInit(&vk.textureArena, MB(4));
    ArenaInit(&vk.keyStringStore, MB(1)); // We leak the keys into here
    
    vk.tileMetadata.tileMaskGain = 5;
    vk.tileMetadata.tileMaskOpacity = 0.5;
    
    vk.mvp.model      = Matrix4x4Ident();
    vk.mvp.view       = Matrix4x4Ident();
    vk.mvp.projection = Matrix4x4Ident();
    
    CreateInstance();
    CreateSurface();
    PickPhysicalDevice();    
    CreateLogicalDevice();
    
    CreateCommandPool();
    
    CreateSwapchain();
    CreateImageViews();
    
    CreateFontTexture();
    CreateAlbedoTexture(); // This creates the dummy albedo texture
    CreateVertexBuffer();
    CreateIndexBuffer();
    CreateUniformBuffers();
    
    CreateDescriptorPool();
    CreateDescriptorSets();
    CreateRenderPass();    
    
    CreateFramebuffers();
    CreatePipeline();
    
    CreateCommandBuffers();
    
    CreateSyncObjects();
}

void UpdateUniformBuffer() {
    u32 width, height;
    
    GetFramebufferSize(&width, &height);
    
    Vector2 resolution = {width, height};
    
    MemoryCopy(&resolution, vk.uniformBuffers[vk.currentFrame].mapped, sizeof(resolution));
    
    memcpy(vk.mvpBuffers[vk.currentFrame].mapped, &vk.mvp, sizeof(vk.mvp));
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
    entry->lastClipIdx = -1;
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
    
    ssize clipIdx = -1;
    
    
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
            case DrawCmdSetClip: {
                clipIdx = i;
                continue;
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
                if (clipIdx > 0 && entry->lastClipIdx != clipIdx)
                {
                    TileEntryAddCmdIndex(entry, clipIdx);
                    entry->lastClipIdx = clipIdx;
                }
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

void R_BeginFrame() {
    ArraySetLength(vk.clipRectStack, 0);
    
    vkWaitForFences(vk.device, 1, &vk.inFlightFences[vk.currentFrame], VK_TRUE, UINT64_MAX);
    
    VkResult result = vkAcquireNextImageKHR(vk.device, vk.swapchain, UINT64_MAX, vk.imageAvailableSemaphores[vk.currentFrame], VK_NULL_HANDLE, &vk.imageIndex);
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
    
    RecordBeginCommandBuffer(vk.commandBuffers[vk.currentFrame], vk.imageIndex);
}

void R_EndFrame() { // TODO: Change, currently very hardcoded
    RecordEndCommandBuffer(vk.commandBuffers[vk.currentFrame], vk.imageIndex);
    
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
        .pImageIndices = &vk.imageIndex,
        
        .pResults = NULL,
    };
    
    VkResult result = vkQueuePresentKHR(vk.presentQueue, &presentInfo);
    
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
    ArrayFree(vk.descriptorSets2D);
    /* vkDestroyDescriptorSetLayout(vk.device, vk.descriptorSetLayout2D, NULL); */
    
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
    
    R_DestroyPipeline(vk.pipeline2D);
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

f32 GetGlowDistance(void)
{
    return vk.glowDistance;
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

static void UnionClipRect(void) {
    u32 x, y;
    GetFramebufferSize(&x, &y);
    
    Vector2 p1={0}, p2={x,y};
    
    for (size_t i = 0; i < ArrayLen(vk.clipRectStack); ++i) {
        p1.x = Max(p1.x, vk.clipRectStack[i].x);
        p1.y = Max(p1.y, vk.clipRectStack[i].y);
        p2.x = Min(p2.x, vk.clipRectStack[i].z);
        p2.y = Min(p2.y, vk.clipRectStack[i].w);
    }
    
    vk.clipRect = (Vector4){p1.x, p1.y, p2.x, p2.y};
}

void PushClipRect(Vector4 rect) {
    ArrayPush(vk.clipRectStack, rect);
    UnionClipRect();

    DrawCmd cmd = {
        .type = DrawCmdSetClip,
        .positions = {
            vk.clipRect.x,
            vk.clipRect.y,
            vk.clipRect.z,
            vk.clipRect.w,
        },
    };
    AddDrawCmd(cmd);
}

void PopClipRect(void) {
    ArrayPop(vk.clipRectStack);
    UnionClipRect();
    
    DrawCmd cmd = {
        .type = DrawCmdSetClip,
        .positions = {
            vk.clipRect.x,
            vk.clipRect.y,
            vk.clipRect.z,
            vk.clipRect.w,
        },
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

void SetModelMatrix(Matrix4x4 m) {
    vk.mvp.model = m;
}

void SetViewMatrix(Matrix4x4 m) {
    vk.mvp.view = m;
}

void SetProjectionMatrix(Matrix4x4 m) {
    vk.mvp.projection = m;
}

r_key_t r_key_from_string(String str) {
    return (r_key_t) {
        .string = str,
        .hash = HashString(str),
    };
}

typedef struct {
    u32 v, n, t, i;
} r_vertex_index_combo_t;

static void load_mesh_from_file(R_VK_Mesh *mesh) {
    u8* data = NULL;
    usize data_size = 0;
    
    char *tpath = ArenaAlloc(&scratchSpace, mesh->key.string.length+1);
    memcpy(tpath, mesh->key.string.data, mesh->key.string.length);
    tpath[mesh->key.string.length] = '\0';
    data = LoadFile(&scratchSpace, tpath, &data_size);
    
    usize i = 0;
    
    Vector3* pos = NULL;
    Vector3* norms= NULL;
    Vector2* uvs = NULL;
    
    u32 current_vertex_index = 0;
    
    r_vertex_index_combo_t *combos = NULL;
    
    Vertex3D* verts = NULL;
    u32* indices = NULL;
    
    int face_count = 0;
    
    while (i < data_size) {
        switch (data[i]) {
            case '#': {
                while (i < data_size && data[i] != '\n' && data[i] != '\r') ++i;
                while (i < data_size && is_space(data[i])) ++i;
            } break;
            case 'v': {
                if (data[i + 1] == 'n') {
                    i += 2;
                    Vector3 norm;
                    usize offset = 0;
                    
                    while (i < data_size && is_space(data[i])) ++i;
                    norm.x = string_to_f64((String) { .data = &data[i], .length = data_size - i }, & offset);
                    Assert(offset);
                    i += offset;
                    offset = 0;
                    
                    while (i < data_size && is_space(data[i])) ++i;
                    norm.y = string_to_f64((String) { .data = &data[i], .length = data_size - i }, & offset);
                    Assert(offset);
                    i += offset;
                    offset = 0;
                    
                    while (i < data_size && is_space(data[i])) ++i;
                    norm.z = string_to_f64((String) { .data = &data[i], .length = data_size - i }, & offset);
                    Assert(offset);
                    i += offset;
                    offset = 0;
                    
                    ArrayPush(norms, norm);
                }
                else if (data[i + 1] == 't') {
                    i += 2;
                    Vector2 uv;
                    usize offset = 0;
                    
                    while (i < data_size && is_space(data[i])) ++i;
                    uv.x = string_to_f64((String) { .data = &data[i], .length = data_size - i }, & offset);
                    Assert(offset);
                    i += offset;
                    offset = 0;
                    
                    while (i < data_size && is_space(data[i])) ++i;
                    uv.y = string_to_f64((String) { .data = &data[i], .length = data_size - i }, & offset);
                    Assert(offset);
                    i += offset;
                    offset = 0;
                    
                    ArrayPush(uvs, uv);
                }
                else {
                    i += 1;
                    Vector3 vert;
                    usize offset = 0;
                    
                    while (i < data_size && is_space(data[i])) ++i;
                    vert.x = string_to_f64((String) { .data = &data[i], .length = data_size - i }, & offset);
                    Assert(offset);
                    i += offset;
                    offset = 0;
                    
                    while (i < data_size && is_space(data[i])) ++i;
                    vert.y = string_to_f64((String) { .data = &data[i], .length = data_size - i }, & offset);
                    Assert(offset);
                    i += offset;
                    offset = 0;
                    
                    while (i < data_size && is_space(data[i])) ++i;
                    vert.z = string_to_f64((String) { .data = &data[i], .length = data_size - i }, & offset);
                    Assert(offset);
                    i += offset;
                    offset = 0;
                    
                    ArrayPush(pos, vert);
                }
                
            } break;
            case 'f': {
                ++i;
                
                usize offset = 0;
                while (i < data_size && data[i] != '\n' && data[i] != '\r') {
                    while (i < data_size && is_space(data[i])) ++i;
                    u64 pos_idx = string_to_u64((String) { .data = &data[i], .length = data_size - i }, & offset) - 1;
                    Assert(offset);
                    i += offset;
                    offset = 0;
                    ++i;
                    while (i < data_size && is_space(data[i])) ++i;
                    u64 uv_idx = string_to_u64((String) { .data = &data[i], .length = data_size - i }, & offset) - 1;
                    Assert(offset);
                    i += offset;
                    offset = 0;
                    ++i;
                    while (i < data_size && is_space(data[i])) ++i;
                    u64 normal_idx = string_to_u64((String) { .data = &data[i], .length = data_size - i }, & offset) - 1;
                    Assert(offset);
                    i += offset;
                    offset = 0;
                    
                    s32 found_idx = -1;
                    
                    for (usize id = 0; id < ArrayLen(combos); ++id) {
                        if (combos[id].v == pos_idx 
                            && combos[id].n == normal_idx 
                            && combos[id].t == uv_idx) {
                            found_idx = id;
                            break;
                        }
                    }
                    
                    if (found_idx < 0) {
                        Vertex3D vert = {
                            .pos = pos[pos_idx],
                            .normal = norms[normal_idx],
                            .uv = uvs[uv_idx],
                        };
                        
                        ArrayPush(verts, vert);
                        
                        found_idx = ArrayLen(verts) - 1;
                        
                        r_vertex_index_combo_t c = {
                            .i = found_idx,
                            .n = normal_idx,
                            .v = pos_idx,
                            .t = uv_idx,
                        };
                        
                        ArrayPush(combos, c);
                    }
                    else {
                        found_idx = combos[found_idx].i;
                    }
                    
                    ArrayPush(indices, found_idx);
                    
                    ++current_vertex_index;
                }
                
                face_count++;
                
                while (i < data_size && is_space(data[i])) ++i;
                
                break;
            }
            default: {
                while (i < data_size && data[i] != '\n' && data[i] != '\r') ++i;
                while (i < data_size && is_space(data[i])) ++i;
                break;
            }
        }
    }
    
    {
        VkDeviceSize bufferSize = sizeof(Vertex3D)*ArrayLen(verts);
        
        R_VK_Buffer stagingBuffer = {0};
        stagingBuffer.size = bufferSize;
        stagingBuffer.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
        stagingBuffer.properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        R_CreateBuffer(vk.device, &stagingBuffer, true);
        
        memcpy(stagingBuffer.mapped, verts, bufferSize);
        R_UnmapBuffer(&stagingBuffer);
        
        mesh->vertexBuffer.size = bufferSize;
        mesh->vertexBuffer.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        mesh->vertexBuffer.properties = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        R_CreateBuffer(vk.device, &mesh->vertexBuffer, false);
        
        R_CopyBuffer(stagingBuffer, mesh->vertexBuffer, bufferSize);
        
        R_DestroyBuffer(stagingBuffer);
    }
    
    {
        VkDeviceSize bufferSize = sizeof(u32) * ArrayLen(indices);
        
        R_VK_Buffer stagingBuffer = {0};
        stagingBuffer.size = bufferSize;
        stagingBuffer.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
        stagingBuffer.properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        R_CreateBuffer(vk.device, &stagingBuffer, true);
        
        memcpy(stagingBuffer.mapped, indices, bufferSize);
        R_UnmapBuffer(&stagingBuffer);
        
        mesh->indexBuffer.size = bufferSize;
        mesh->indexBuffer.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
        mesh->indexBuffer.properties = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        R_CreateBuffer(vk.device, &mesh->indexBuffer, false);
        
        R_CopyBuffer(stagingBuffer, mesh->indexBuffer, bufferSize);
        
        R_DestroyBuffer(stagingBuffer);
    }
    
    mesh->indexCount = ArrayLen(indices);
    
    ArrayFree(indices);
    ArrayFree(verts);
    ArrayFree(combos);
    ArrayFree(pos);
    ArrayFree(norms);
    ArrayFree(uvs);
}

static R_VK_Mesh *get_mesh(r_key_t key) {
    R_VK_Mesh *mesh = r_hm_find(key, vk.meshCache);
    
    if (!mesh) {
        mesh = PoolAlloc(&vk.meshArena, vk.meshPool);
        r_hm_insert(key, mesh, vk.meshCache);
        
        load_mesh_from_file(mesh);
    }
    
    return mesh;
}

String GetMaterialFileNameFromOBJ(String objPath, b32 *found) {
    char *tpath = ArenaAlloc(&scratchSpace, objPath.length+1);
    memcpy(tpath, objPath.data, objPath.length);
    tpath[objPath.length] = '\0';
    
    size_t len = 0;
    u8 *data = LoadFile(&scratchSpace, tpath, &len);
    String obj = { .data = data, .length = len };
    StringParser parser = {.src = obj};
    
    while (!StringParserEOF(&parser)) {
        String lineStart = StringParserGetWord(&parser);
        if (StringEq(lineStart, S("mtllib"))) {
            StringParserSkip(&parser);
            *found = true;
            return StringParserGetWord(&parser);
        }
        StringParserGetLine(&parser);
        StringParserSkip(&parser);
    }
    
    *found = false;
    return S("");
}

void load_model_from_file(R_VK_Model *model) {
    // Assuming obj.
    
    model->mesh = model->key;
    String folderPath = GetFolderFromPath(model->key.string);
    b32 found = false;
    String materialFileName = GetMaterialFileNameFromOBJ(model->key.string, &found);
    if (found) {
        String materialPathTemp = TempStringFmt("%.*s%.*s", SFmt(folderPath), SFmt(materialFileName));
        String materialPath = StringToArena(&vk.keyStringStore, materialPathTemp);
        printf("materialPath: %.*s\n", SFmt(materialPath));
        model->material = r_key_from_string(materialPath);
    } else {
        DebugBreak(); // TODO: Use a default material
    }
}

static R_VK_Model *get_model(r_key_t key) {
    R_VK_Model *model = r_hm_find(key, vk.modelCache);
    
    if (!model) {
        model = PoolAlloc(&vk.modelArena, vk.modelPool);
        r_hm_insert(key, model, vk.modelCache);
        
        load_model_from_file(model);
    }
    
    return model;
}

static void load_texture_from_file(R_VK_TextureCache *textureCache) {
    const char *path = StringToCStr(&scratchSpace, textureCache->key.string);
    
    int x,y,n;
    u8 *data = stbi_load(path, &x, &y, &n, 0);
    Assert(data);
    
    textureCache->texture.buffer.format = VK_FORMAT_R8G8B8A8_SRGB;
    textureCache->texture.buffer.tiling = VK_IMAGE_TILING_OPTIMAL;
    textureCache->texture.buffer.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    textureCache->texture.buffer.properties = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    textureCache->texture.buffer.width = x;
    textureCache->texture.buffer.height = y;
    textureCache->texture.buffer.aspect = VK_IMAGE_ASPECT_COLOR_BIT;
    
    R_CreateTexture(vk.device, &textureCache->texture, data, x*y*n);
    
    stbi_image_free(data);
}

static R_VK_Texture *GetTexture(r_key_t key) {
    R_VK_TextureCache *textureCache = r_hm_find(key, vk.textureCache);
    
    if (!textureCache) {
        textureCache = PoolAlloc(&vk.textureArena, vk.texturePool);
        r_hm_insert(key, textureCache, vk.textureCache);
        
        load_texture_from_file(textureCache);
    }
    
    return &textureCache->texture;
}

static void load_material_from_file(R_VK_Material *material) {
    usize file_size = 0;
    
    String materialFolder = GetFolderFromPath(material->key.string);
    
    char *tpath = ArenaAlloc(&scratchSpace, material->key.string.length+1);
    memcpy(tpath, material->key.string.data, material->key.string.length);
    tpath[material->key.string.length] = '\0';
    u8 *file = LoadFile(&scratchSpace, tpath, &file_size);
    
    String mtllib = { .data = file, .length = file_size };
    StringParser p = { .src = mtllib };
    
    while (!StringParserEOF(&p)) {
        String w = StringParserGetWord(&p);
        if (StringEq(w, S("map_Kd"))) {
            StringParserSkip(&p);
            String texFile = StringParserGetWord(&p);
            String texPath = StringToArena(&vk.keyStringStore, TempStringFmt("%.*s%.*s", SFmt(materialFolder), SFmt(texFile)));
            material->albedo = r_key_from_string(texPath);
            printf("albedo: %.*s\n", SFmt(texPath));
        }
        StringParserGetLine(&p);
        StringParserSkip(&p);
    }
    
    material->set.descriptors = NULL;
    
    ArrayPush(material->set.descriptors, ((R_VK_Descriptor){
                                              .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                                              .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
                                              .binding = 1,
                                              .texture = GetTexture(material->albedo),
                                          }));
    
    R_VK_DescriptorSet *sets[] = {&material->set};
    
    R_CreateDescriptorSetLayouts(vk.device, sets, 1);
    R_CreateDescriptorSets(vk.device, sets, 1, vk.materialDescriptorPool);
    R_UpdateDescriptorSets(vk.device, sets, 1);
}

static R_VK_Material *get_material(r_key_t key) {
    R_VK_Material *material = r_hm_find(key, vk.materialCache);
    
    if (!material) {
        material = PoolAlloc(&vk.materialArena, vk.materialPool);
        r_hm_insert(key, material, vk.materialCache);
        
        load_material_from_file(material);
    }
    
    return material;
}

void r_draw_model(r_key_t key) {
    R_VK_Model *model = get_model(key);
    R_VK_Mesh *mesh = get_mesh(model->mesh);
    R_VK_Material *material = get_material(model->material);
    R_VK_Texture *albedo = GetTexture(material->albedo);
    
    if (!mesh) {
        printf("Could not find mesh: %.*s(%llu)\n", SFmt(key.string), key.hash);
        DebugBreak();
    }
    
    VkCommandBuffer cmdBuffer = vk.commandBuffers[vk.currentFrame];
    
    VkBuffer vertex3DBuffers[] = {mesh->vertexBuffer.buffer};
    VkDeviceSize offsets3D[] = {0};
    vkCmdBindVertexBuffers(cmdBuffer, 0, 1, vertex3DBuffers, offsets3D);
    vkCmdBindIndexBuffer(cmdBuffer, mesh->indexBuffer.buffer, 0, VK_INDEX_TYPE_UINT32);
    
    vkCmdPushConstants(cmdBuffer, vk.pipeline3D.pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(MVP), &vk.mvp);
    
    VkDescriptorSet sets[] = {material->set.set};
    vkCmdBindDescriptorSets(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.pipeline3D.pipelineLayout, 0, ArrayCount(sets), sets, 0, NULL);
    
    vkCmdDrawIndexed(cmdBuffer, mesh->indexCount, 1, 0, 0, 0);
}

void *r_hm_find_proc(r_key_t key, r_hm_entry_t *hme, size_t hme_count) {
    r_hm_entry_t *entry = &hme[key.hash%hme_count];
    
    r_hm_value_t *current = entry->first;
    while (current) {
        if (current->key.hash == key.hash) {
            return (void*)current;
        }
        current = current->next;
    }
    
    return NULL;
}

void r_hm_insert_proc(r_key_t key, r_hm_value_t *value, r_hm_entry_t *hme, size_t hme_count) {
    r_hm_entry_t *entry = &hme[key.hash%hme_count];
    value->key = key;
    
    DLLPushBack(entry->first, entry->last, value);
}

