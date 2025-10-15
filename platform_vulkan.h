#ifndef PLATFORM_VULKAN_H
#define PLATFORM_VULKAN_H

#include <vulkan/vulkan.h>

VkResult CreateWindowSurface(VkInstance instance, const VkAllocationCallbacks *allocator, VkSurfaceKHR *surface);

#endif

