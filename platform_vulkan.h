#ifndef PLATFORM_VULKAN_H
#define PLATFORM_VULKAN_H

#include <vulkan/vulkan.h>

#define INFLIGHT_FRAME_COUNT 3
#define MAX_MATERIAL_COUNT 64

typedef struct {
    VkDevice device;

    VkFormat format;
    VkImageTiling tiling;
    VkImageUsageFlags usage;
    VkImageAspectFlags aspect;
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

    b32 depth_test;
    b32 depth_write;
    
    VkDescriptorSetLayout descriptorSetLayout;
    VkDescriptorSet *descriptorSets;

    VkPipelineLayout pipelineLayout;
    VkPipeline pipeline;
    VkDevice device;
} R_VK_Pipeline;

typedef struct {
    VkDescriptorType type;
    VkShaderStageFlags stageFlags;
    uint32_t binding;
    union {
        R_VK_Buffer *buffer;
        R_VK_ImageBuffer *imageBuffer;
        R_VK_Texture *texture;
    };
} R_VK_Descriptor;

typedef struct {
    R_VK_Descriptor *descriptors;
    VkDescriptorSetLayout layout;
    VkDescriptorSet set;
} R_VK_DescriptorSet;

typedef struct {
    VkImageView view;
    VkAttachmentDescription description;
} R_VK_Attachment;

typedef struct {
    Vector3 pos;
    Vector2 uv;
    Vector3 normal;
} Vertex3D;

typedef struct {
    Matrix4x4 model;
    Matrix4x4 view;
    Matrix4x4 projection;
} MVP;

typedef struct R_VK_Mesh R_VK_Mesh;
struct R_VK_Mesh {
    R_VK_Mesh *next;
    R_VK_Mesh *prev;

    r_key_t key;

    u32 indexCount;
    R_VK_Buffer vertexBuffer;
    R_VK_Buffer indexBuffer;
};

typedef struct {
    R_VK_Mesh *first, *last;
} R_VK_MeshEntry;

typedef struct R_VK_TextureCache R_VK_TextureCache;
struct R_VK_TextureCache {
    R_VK_TextureCache *next, *prev;
    r_key_t key;

    R_VK_Texture texture;
};

typedef struct {
    R_VK_TextureCache *first, *last;
} R_VK_TextureCacheEntry;

typedef struct R_VK_Material R_VK_Material;
struct R_VK_Material {
    R_VK_Material *next, *prev;

    r_key_t key;

    r_key_t albedo;
    R_VK_DescriptorSet set;
};

typedef struct {
    R_VK_Material *first, *last;
} R_VK_MaterialEntry;

typedef struct R_VK_Model R_VK_Model;
struct R_VK_Model {
    R_VK_Model *next, *prev;
    r_key_t key;

    r_key_t mesh;
    r_key_t material;
};

typedef struct {
    R_VK_Model *first, *last;
} R_VK_ModelEntry;

typedef struct r_hm_value_t r_hm_value_t;
struct r_hm_value_t {
    r_hm_value_t *next, *prev;
    r_key_t key;
};

typedef struct {
    r_hm_value_t *first, *last;
} r_hm_entry_t;

void *r_hm_find_proc(r_key_t key, r_hm_entry_t *hme, size_t hme_count);
void r_hm_insert_proc(r_key_t key, r_hm_value_t *value, r_hm_entry_t *hme, size_t hme_count);

#define r_hm_find(key, hm) r_hm_find_proc((key), (r_hm_entry_t*)(hm), ArrayCount(hm))
#define r_hm_insert(key, valuep, hm) r_hm_insert_proc((key), (r_hm_value_t*)(valuep), (r_hm_entry_t*)(hm), ArrayCount(hm))

VkResult CreateWindowSurface(VkInstance instance, const VkAllocationCallbacks *allocator, VkSurfaceKHR *surface);

#endif

