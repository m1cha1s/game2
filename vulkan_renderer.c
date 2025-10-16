//
// Created by Michał Sulej on 14/10/2025.
//

#include "platform.h"
#include "platform_vulkan.h"

// TODO: Remove these pesky libs
#include <stdio.h>
#include <stdlib.h>

#include <vulkan/vulkan.h>

#define INFLIGHT_FRAME_COUNT 2

const char *validationLayers[] = {
    "VK_LAYER_KHRONOS_validation",
};

typedef struct {
    b32 graphicsFamilyAvailable;
    u32 graphicsFamily;
    b32 presentFamilyAvailable;
    u32 presentFamily;
} QueueFamilyIndicies;

typedef struct {
    ARRAY_META
    VkSurfaceFormatKHR *data;
} Array_VkSurfaceFormatKHR;

typedef struct {
    ARRAY_META
    VkPresentModeKHR *data;
} Array_VkPresentModeKHR;

typedef struct {
    VkSurfaceCapabilitiesKHR capabilities;
    Array_VkSurfaceFormatKHR formats;
    Array_VkPresentModeKHR presentModes;
} SwapChainSupportDetails;

typedef struct {
    ARRAY_META
    VkImage *data;
} Array_VkImage;

typedef struct {
    ARRAY_META
    VkImageView *data;
} Array_VkImageView;

typedef struct {
    ARRAY_META
    VkFramebuffer *data;
} Array_VkFramebuffer;

ArrayDef(VkSemaphore);
ArrayDef(VkFence);
ArrayDef(VkCommandBuffer);

typedef struct {
    Vector2 pos;
    Vector2 uv;
} Vertex;

const Vertex vertexBuffer[] = {
    { -1, -1, 0, 0, },
    {  3, -1, 2, 0, },
    { -1,  3, 0, 2, },
};

// const Vertex vertexBuffer[] = {
//     { 0, -0.5, 0, 0, },
//     { 0.5,  0.5, 0, 1, },
//     {  -0.5, 1, 1, 0, },
// };

struct {
    VkDebugUtilsMessengerEXT debugMessenger;
    VkInstance instance;
    VkSurfaceKHR surface;
    VkPhysicalDevice physicalDevice;
    VkDevice device;

    VkQueue graphicsQueue;
    VkQueue presentQueue;

    VkSwapchainKHR swapchain;
    Array_VkImage swapChainImages;
    VkFormat swapChainImageFormat;
    VkExtent2D swapChainExtent;

    Array_VkImageView swapChainImageViews;

    VkRenderPass renderPass;
    VkPipelineLayout pipelineLayout;
    VkPipeline graphicsPipeline;
    Array_VkFramebuffer swapchainFramebuffers;

    VkCommandPool commandPool;
    Array(VkCommandBuffer) commandBuffers;

    s32 currentFrame;

    Array(VkSemaphore) imageAvailableSemaphores;
    Array(VkSemaphore) renderFinishedSemaphores;
    Array(VkFence) inFlightFences;

    VkBuffer vertexBuffer;
    VkDeviceMemory vertexBufferMemory;
} vk = {0};

b32 CheckValidationLayerSupport() {
    u32 layerCount = 0;
    vkEnumerateInstanceLayerProperties(&layerCount, NULL);

    VkLayerProperties *properties = malloc(sizeof(VkLayerProperties) * layerCount);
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
            free(properties);
            return false;
        }
    }

    free(properties);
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
    
    VkQueueFamilyProperties *queueFamilies = malloc(sizeof(VkQueueFamilyProperties)*queueFamilyCount);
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
    
    free(queueFamilies);
    
    return indicies;
}

b32 CheckDeviceExtensionSupport(VkPhysicalDevice device) {
    u32 extensionCount = 0;
    vkEnumerateDeviceExtensionProperties(device, NULL, &extensionCount, NULL);

    VkExtensionProperties *extensionProps = malloc(sizeof(VkExtensionProperties)*extensionCount);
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
            free(extensionProps);
            return false;
        }
    }

    free(extensionProps);
    return true;
}

SwapChainSupportDetails QuerySwapChainSupport(VkPhysicalDevice device) {
    SwapChainSupportDetails details = {0};

    u32 formatCount = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(device, vk.surface, &formatCount, NULL);

    if (formatCount) {
        ArraySetLength(details.formats, formatCount);
        vkGetPhysicalDeviceSurfaceFormatsKHR(device, vk.surface, &formatCount, details.formats.data);
    }

    u32 presentModeCount = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(device, vk.surface, &presentModeCount, NULL);

    if (presentModeCount) {
        ArraySetLength(details.presentModes, presentModeCount);
        vkGetPhysicalDeviceSurfacePresentModesKHR(device, vk.surface, &presentModeCount, details.presentModes.data);
    }

    if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, vk.surface, &details.capabilities) != VK_SUCCESS) {
        printf("Failed to get capabilities\n");
        DebugBreak();
    }

    return details;
}

VkSurfaceFormatKHR ChooseSwapSurfaceFormat(Array_VkSurfaceFormatKHR availableFormats) {
    for (usize i = 0; i < availableFormats.length; ++i) {
        if (availableFormats.data[i].format == VK_FORMAT_B8G8R8A8_SRGB && availableFormats.data[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            return availableFormats.data[i];
        }
    }

    return availableFormats.data[0];
}

VkPresentModeKHR ChooseSwapPresentMode(Array_VkPresentModeKHR presentModes) {
    for (usize i = 0; i < presentModes.length; ++i) {
        if (presentModes.data[i] == VK_PRESENT_MODE_MAILBOX_KHR) {
            return presentModes.data[i];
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
        swapChainAdequate = swapChainSupport.formats.length && swapChainSupport.presentModes.length;

        ArrayFree(swapChainSupport.formats);
        ArrayFree(swapChainSupport.presentModes);
    }

    return QueueFamilyComplete(idx) && extensionsSupported && swapChainAdequate;
    return deviceProperties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU && deviceFeatures.geometryShader;
}

VkShaderModule CreateShaderModule(u8 *code, usize codeSize) {
    VkShaderModuleCreateInfo createInfo = {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = codeSize,
        .pCode = (const u32*)code,
    };

    VkShaderModule shaderModule;
    if (vkCreateShaderModule(vk.device, &createInfo, NULL, &shaderModule) != VK_SUCCESS) {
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
        .framebuffer = vk.swapchainFramebuffers.data[imageIndex],

        .renderArea.offset = { 0, 0 },
        .renderArea.extent = vk.swapChainExtent,

        .clearValueCount = 1,
        .pClearValues = &clearColor,
    };

    vkCmdBeginRenderPass(cmdBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);

    vkCmdBindPipeline(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.graphicsPipeline);

    VkBuffer vertexBuffers[] = {vk.vertexBuffer};
    VkDeviceSize offsets[] = {0};
    vkCmdBindVertexBuffers(cmdBuffer, 0, 1, vertexBuffers, offsets);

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

    vkCmdDraw(cmdBuffer, ArrayCount(vertexBuffer), 1, 0, 0);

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

void CreateImageViews() {
    u32 imageCount = 0;
    vkGetSwapchainImagesKHR(vk.device, vk.swapchain, &imageCount, NULL);
    ArraySetLength(vk.swapChainImages, imageCount);
    vkGetSwapchainImagesKHR(vk.device, vk.swapchain, &imageCount, vk.swapChainImages.data);

    ArraySetLength(vk.swapChainImageViews, vk.swapChainImages.length);

    for (usize i = 0; i < vk.swapChainImages.length; ++i) {
        VkImageViewCreateInfo createInfo = {
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image = vk.swapChainImages.data[i],
            .viewType = VK_IMAGE_VIEW_TYPE_2D,
            .format = vk.swapChainImageFormat,
            .components.r = VK_COMPONENT_SWIZZLE_IDENTITY,
            .components.g = VK_COMPONENT_SWIZZLE_IDENTITY,
            .components.b = VK_COMPONENT_SWIZZLE_IDENTITY,
            .components.a = VK_COMPONENT_SWIZZLE_IDENTITY,
            .subresourceRange = {
                .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                .baseMipLevel = 0,
                .levelCount = 1,
                .baseArrayLayer = 0,
                .layerCount = 1,
            },
        };

        if (vkCreateImageView(vk.device, &createInfo, NULL, &vk.swapChainImageViews.data[i]) != VK_SUCCESS) {
            printf("Failed to create image views\n");
            DebugBreak();
        }
    }
}

void CreateFramebuffers() {
    ArraySetLength(vk.swapchainFramebuffers, vk.swapChainImageViews.length);

    for (usize i = 0; i < vk.swapChainImageViews.length; ++i) {
        VkImageView attachments[] = {
            vk.swapChainImageViews.data[i],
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

        if (vkCreateFramebuffer(vk.device, &framebufferInfo, NULL, &vk.swapchainFramebuffers.data[i]) != VK_SUCCESS) {
            printf("Failed to create framebuffer!\n");
            DebugBreak();
        }
    }
}

void CleanupSwapchain() {
    for (usize i = 0; i < vk.swapchainFramebuffers.length; ++i) {
        vkDestroyFramebuffer(vk.device, vk.swapchainFramebuffers.data[i], NULL);
    }

    for (usize i = 0; i < vk.swapChainImageViews.length; ++i) {
        vkDestroyImageView(vk.device, vk.swapChainImageViews.data[i], NULL);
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

void CreatePipeline() {
    usize vertShaderCodeSize = 0;
    u8 *vertShaderCode = LoadFile("vert.spv", &vertShaderCodeSize);

    usize fragShaderCodeSize = 0;
    u8 *fragShaderCode = LoadFile("frag.spv", &fragShaderCodeSize);

    VkShaderModule vertShaderModule = CreateShaderModule(vertShaderCode, vertShaderCodeSize);
    VkShaderModule fragShaderModule = CreateShaderModule(fragShaderCode, fragShaderCodeSize);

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

    // VkViewport viewport = {
    //     .x = 0,
    //     .y = 0,
    //     .width = vk.swapChainExtent.width,
    //     .height = vk.swapChainExtent.height,
    //     .minDepth = 0.0f,
    //     .maxDepth = 1.0f,
    // };

    // VkRect2D scissor = {
    //     .offset = {0, 0},
    //     .extent = vk.swapChainExtent,
    // };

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
        .frontFace = VK_FRONT_FACE_CLOCKWISE,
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

    VkPipelineLayoutCreateInfo pipelineLayoutInfo = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 0,
        .pSetLayouts = NULL,
        .pushConstantRangeCount = 0,
        .pPushConstantRanges = NULL,
    };

    if (vkCreatePipelineLayout(vk.device, &pipelineLayoutInfo, NULL, &vk.pipelineLayout) != VK_SUCCESS) {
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

        .layout = vk.pipelineLayout,
        .renderPass = vk.renderPass,
        .subpass = 0,
        .basePipelineHandle = VK_NULL_HANDLE,
        .basePipelineIndex = -1,
    };

    if (vkCreateGraphicsPipelines(vk.device, VK_NULL_HANDLE, 1, &pipelineInfo, NULL, &vk.graphicsPipeline) != VK_SUCCESS) {
        printf("Failed to create graphics pipeline\n");
        DebugBreak();
    }

    vkDestroyShaderModule(vk.device, vertShaderModule, NULL);
    vkDestroyShaderModule(vk.device, fragShaderModule, NULL);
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
    
    VkPhysicalDevice *devices = malloc(sizeof(VkPhysicalDevice)*deviceCount); // TODO: Things like this should use the temp alloc
    vkEnumeratePhysicalDevices(vk.instance, &deviceCount, devices);
    
    for (usize i = 0; i < deviceCount; ++i) {
        if (VKIsDeviceSuitable(devices[i])) {
            vk.physicalDevice = devices[i];
            break;
        }
    }
    
    free(devices);
    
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
        .commandBufferCount = vk.commandBuffers.length,
    };

    if (vkAllocateCommandBuffers(vk.device, &allocInfo, vk.commandBuffers.data) != VK_SUCCESS) {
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
        if (vkCreateSemaphore(vk.device, &semaphoreInfo, NULL, &vk.imageAvailableSemaphores.data[i]) != VK_SUCCESS 
            || vkCreateSemaphore(vk.device, &semaphoreInfo, NULL, &vk.renderFinishedSemaphores.data[i]) != VK_SUCCESS 
            || vkCreateFence(vk.device, &fenceInfo, NULL, &vk.inFlightFences.data[i]) != VK_SUCCESS) {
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

void CreateVertexBuffer() {
    VkBufferCreateInfo bufferInfo = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = sizeof(vertexBuffer),
        .usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };

    if (vkCreateBuffer(vk.device, &bufferInfo, NULL, &vk.vertexBuffer) != VK_SUCCESS) {
        printf("Failed to create vertex buffer!\n");
        DebugBreak();
    }

    VkMemoryRequirements memRequirements;
    vkGetBufferMemoryRequirements(vk.device, vk.vertexBuffer, &memRequirements);

    VkMemoryAllocateInfo allocInfo = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = memRequirements.size,
        .memoryTypeIndex = FindMemoryType(memRequirements.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT),
    };

    if (vkAllocateMemory(vk.device, &allocInfo, NULL, &vk.vertexBufferMemory) != VK_SUCCESS) {
        printf("Failed to allocate GPU memory!\n");
        DebugBreak();
    }

    vkBindBufferMemory(vk.device, vk.vertexBuffer, vk.vertexBufferMemory, 0);

    void *data;
    vkMapMemory(vk.device, vk.vertexBufferMemory, 0, bufferInfo.size, 0, &data);
    MemoryCopy(vertexBuffer, data, sizeof(vertexBuffer));
    vkUnmapMemory(vk.device, vk.vertexBufferMemory);
}

void InitializeVulkan(void) {
    CreateInstance();
    CreateSurface();
    PickPhysicalDevice();    
    CreateLogicalDevice();   
    CreateSwapchain();
    CreateImageViews();
    CreateRenderPass();    
    CreatePipeline();
    CreateFramebuffers();
    CreateCommandPool();
    CreateVertexBuffer();
    CreateCommandBuffers();
    CreateSyncObjects();
}

void DrawFrame() {
    vkWaitForFences(vk.device, 1, &vk.inFlightFences.data[vk.currentFrame], VK_TRUE, UINT64_MAX);

    u32 imageIndex;
    VkResult result = vkAcquireNextImageKHR(vk.device, vk.swapchain, UINT64_MAX, vk.imageAvailableSemaphores.data[vk.currentFrame], VK_NULL_HANDLE, &imageIndex);

    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        RecreateSwapchain();
        return;
    } else if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
        printf("Failed to acquire swapchain image\n");
        DebugBreak();
    }

    vkResetFences(vk.device, 1, &vk.inFlightFences.data[vk.currentFrame]);

    vkResetCommandBuffer(vk.commandBuffers.data[vk.currentFrame], 0);
    RecordCommandBuffer(vk.commandBuffers.data[vk.currentFrame], imageIndex);

    VkSemaphore waitSemaphores[] = {vk.imageAvailableSemaphores.data[vk.currentFrame]};
    VkSemaphore signalSemaphores[] = {vk.renderFinishedSemaphores.data[vk.currentFrame]};
    VkPipelineStageFlags waitStages[] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};

    VkSubmitInfo submitInfo = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = waitSemaphores,
        .pWaitDstStageMask = waitStages,
        .commandBufferCount = 1,
        .pCommandBuffers = &vk.commandBuffers.data[vk.currentFrame],

        .signalSemaphoreCount = 1,
        .pSignalSemaphores = signalSemaphores,
    };

    if (vkQueueSubmit(vk.graphicsQueue, 1, &submitInfo, vk.inFlightFences.data[vk.currentFrame]) != VK_SUCCESS) {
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

void CloseVulkan(void) {
    vkDeviceWaitIdle(vk.device);
    
    vkDestroyBuffer(vk.device, vk.vertexBuffer, NULL);
    vkFreeMemory(vk.device, vk.vertexBufferMemory, NULL);

    for (usize i = 0; i < INFLIGHT_FRAME_COUNT; ++i) {
        vkDestroySemaphore(vk.device, vk.imageAvailableSemaphores.data[i], NULL);
        vkDestroySemaphore(vk.device, vk.renderFinishedSemaphores.data[i], NULL);
        vkDestroyFence(vk.device, vk.inFlightFences.data[i], NULL);
    }
    ArrayFree(vk.imageAvailableSemaphores);
    ArrayFree(vk.renderFinishedSemaphores);
    ArrayFree(vk.inFlightFences);

    vkDestroyCommandPool(vk.device, vk.commandPool, NULL);

    CleanupSwapchain();
    ArrayFree(vk.swapchainFramebuffers);
    ArrayFree(vk.swapChainImageViews);

    vkDestroyPipeline(vk.device, vk.graphicsPipeline, NULL);
    vkDestroyPipelineLayout(vk.device, vk.pipelineLayout, NULL);
    vkDestroyRenderPass(vk.device, vk.renderPass, NULL);

    vkDestroyDevice(vk.device, NULL);
    vkDestroySurfaceKHR(vk.instance, vk.surface, NULL);
    vkDestroyInstance(vk.instance, NULL);
}
