VkCommandBuffer BeginSingleTimeCommands();
void EndSingleTimeCommands(VkCommandBuffer commandBuffer);
u32 FindMemoryType(u32 typeFilter, VkMemoryPropertyFlags properties);
VkShaderModule CreateShaderModule(VkDevice device, u8 *code, usize codeSize);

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
    b32 wasMapped = !!buffer->mapped;
    R_DestroyBuffer(*buffer);
    R_CreateBuffer(buffer->device, buffer, wasMapped);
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
            .aspectMask = imageBuffer->aspect,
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

void R_DestroyImageBuffer(R_VK_ImageBuffer imageBuffer) {
    vkDestroyImageView(imageBuffer.device, imageBuffer.view, NULL);
    vkDestroyImage(imageBuffer.device, imageBuffer.image, NULL);
    vkFreeMemory(imageBuffer.device, imageBuffer.memory, NULL);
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
        .subresourceRange.aspectMask = imageBuffer->aspect,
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
    } else if (imageBuffer->layout == VK_IMAGE_LAYOUT_UNDEFINED && layout == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL) {
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

        srcStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        dstStage = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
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

    if (bitmap) {

        stagingBuffer.size = texture->buffer.width * texture->buffer.height * pixelSize;
        stagingBuffer.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
        stagingBuffer.properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        R_CreateBuffer(device, &stagingBuffer, true);

        memcpy(stagingBuffer.mapped, bitmap, stagingBuffer.size);
    }
    
    R_CreateImageBuffer(device, &texture->buffer);


    R_TransitionImageBufferLayout(&texture->buffer, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    if (bitmap) {
        R_CopyBufferToImageBuffer(stagingBuffer, texture->buffer);
    }
    R_TransitionImageBufferLayout(&texture->buffer, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

    if (bitmap) { 
        R_DestroyBuffer(stagingBuffer);
    }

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

void R_DestroyPipeline(R_VK_Pipeline pipeline) {
    vkDestroyPipeline(pipeline.device, pipeline.pipeline, NULL);
    vkDestroyPipelineLayout(pipeline.device, pipeline.pipelineLayout, NULL);
}

void R_CreatePipeline(VkDevice device, R_VK_Pipeline *pipeline, VkRenderPass renderPass, int subpass, VkVertexInputBindingDescription bindingDesc, VkVertexInputAttributeDescription *attrDesc, int attrDescCount, VkPushConstantRange *pushConstants, size_t pushConstantCount) {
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

    VkPipelineVertexInputStateCreateInfo vertexInputInfo = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = 1,
        .pVertexBindingDescriptions = &bindingDesc,
        .vertexAttributeDescriptionCount = attrDescCount,
        .pVertexAttributeDescriptions = attrDesc,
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

    VkPipelineDepthStencilStateCreateInfo depthStencilInfo = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .depthTestEnable = pipeline->depth_test ? VK_TRUE : VK_FALSE,
        .depthWriteEnable = pipeline->depth_write ? VK_TRUE : VK_FALSE,
        .depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL,
        .depthBoundsTestEnable = VK_FALSE,
        .stencilTestEnable = VK_FALSE,
    };

    VkPipelineColorBlendAttachmentState colorBlendAttachment = {
        .blendEnable = VK_TRUE,
        .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
        .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .colorBlendOp = VK_BLEND_OP_ADD,
        .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
        .dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO,
        .alphaBlendOp = VK_BLEND_OP_ADD,
        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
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
        .pushConstantRangeCount = pushConstantCount,
        .pPushConstantRanges = pushConstants,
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
        .pDepthStencilState = &depthStencilInfo,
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

void R_CreateDescriptorSetLayouts(VkDevice device, R_VK_DescriptorSet **sets, size_t setCount) {
    for (size_t set = 0; set < setCount; ++set) {
        VkDescriptorSetLayoutBinding *bindings = ArenaAlloc(&scratchSpace, sizeof(VkDescriptorSetLayoutBinding)*ArrayLen(sets[set]->descriptors));
        
        for (size_t i = 0; i < ArrayLen(sets[set]->descriptors); ++i) {
            bindings[i].binding = sets[set]->descriptors[i].binding;
            bindings[i].descriptorType = sets[set]->descriptors[i].type;
            bindings[i].descriptorCount = 1;
            bindings[i].stageFlags = sets[set]->descriptors[i].stageFlags;
        }

        VkDescriptorSetLayoutCreateInfo createInfo = {
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
            .bindingCount = ArrayLen(sets[set]->descriptors),
            .pBindings = bindings,
        };

        if (vkCreateDescriptorSetLayout(device, &createInfo, NULL, &sets[set]->layout) != VK_SUCCESS) {
            printf("Failed to create set layout!\n");
            DebugBreak();
        }
    }
}

void R_CreateDescriptorPool(VkDevice device, VkDescriptorPool *pool, R_VK_DescriptorSet **sets, size_t setCount) {
    VkDescriptorPoolSize *sizes = NULL;

    for (size_t set = 0; set < setCount; ++set) {
        for (int i = 0; i < ArrayLen(sets[set]->descriptors); ++i) {
            int j = 0;
            b32 found = false;
            for (; j < ArrayLen(sizes); ++j) {
                if (sizes[j].type == sets[set]->descriptors[i].type) {
                    found = true;
                    break;
                }
            }

            if (found) {
                sizes[j].descriptorCount += 1;
            } else {
                VkDescriptorPoolSize size = {
                    .type = sets[set]->descriptors[i].type,
                    .descriptorCount = 1,
                };
                ArrayPush(sizes, size);
            }
        }
    }

    VkDescriptorPoolCreateInfo createInfo = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .poolSizeCount = ArrayLen(sizes),
        .pPoolSizes = sizes,
        .maxSets = setCount,
    };

    if (vkCreateDescriptorPool(device, &createInfo, NULL, pool) != VK_SUCCESS) {
        printf("Failed to create descriptor pool!\n");
        DebugBreak();
    }

    ArrayFree(sizes);
}

void R_UpdateDescriptorSets(VkDevice device, R_VK_DescriptorSet **sets, size_t setCount) {
    static VkWriteDescriptorSet *writes = NULL;

    for (size_t set = 0; set < setCount; ++set) {
        for (size_t i = 0; i < ArrayLen(sets[set]->descriptors); ++i) {
            switch (sets[set]->descriptors[i].type) {
            case VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:
            case VK_DESCRIPTOR_TYPE_STORAGE_BUFFER: {
                VkDescriptorBufferInfo *bufferInfo = ArenaAlloc(&scratchSpace, sizeof(VkDescriptorBufferInfo));
                memset(bufferInfo, 0, sizeof(*bufferInfo));
                bufferInfo->buffer = sets[set]->descriptors[i].buffer->buffer;
                bufferInfo->offset = 0;
                bufferInfo->range = sets[set]->descriptors[i].buffer->size;

                
                VkWriteDescriptorSet write = {
                    .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                    .dstSet = sets[set]->set,
                    .dstBinding = sets[set]->descriptors[i].binding,
                    .dstArrayElement = 0,
                    .descriptorType = sets[set]->descriptors[i].type,
                    .descriptorCount = 1,
                    .pBufferInfo = bufferInfo,
                };
                
                ArrayPush(writes, write);
            } break;
            case VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER: {
                VkDescriptorImageInfo *imageInfo = ArenaAlloc(&scratchSpace, sizeof(VkDescriptorImageInfo));
                memset(imageInfo, 0, sizeof(*imageInfo));
                imageInfo->imageLayout = sets[set]->descriptors[i].texture->buffer.layout;
                imageInfo->imageView = sets[set]->descriptors[i].texture->buffer.view;
                imageInfo->sampler = sets[set]->descriptors[i].texture->sampler;
                
                VkWriteDescriptorSet write = {
                    .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                    .dstSet = sets[set]->set,
                    .dstBinding = sets[set]->descriptors[i].binding,
                    .dstArrayElement = 0,
                    .descriptorType = sets[set]->descriptors[i].type,
                    .descriptorCount = 1,
                    .pImageInfo = imageInfo,
                };
                
                ArrayPush(writes, write);
            } break;
            case VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT: {
                VkDescriptorImageInfo *imageInfo = ArenaAlloc(&scratchSpace, sizeof(VkDescriptorImageInfo));
                memset(imageInfo, 0, sizeof(*imageInfo));
                imageInfo->imageLayout = sets[set]->descriptors[i].imageBuffer->layout;
                imageInfo->imageView = sets[set]->descriptors[i].imageBuffer->view;
                imageInfo->sampler = VK_NULL_HANDLE;
                
                VkWriteDescriptorSet write = {
                    .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                    .dstSet = sets[set]->set,
                    .dstBinding = sets[set]->descriptors[i].binding,
                    .dstArrayElement = 0,
                    .descriptorType = sets[set]->descriptors[i].type,
                    .descriptorCount = 1,
                    .pImageInfo = imageInfo,
                };
                
                ArrayPush(writes, write);
            } break;
            default: DebugBreak();
            }
        }
    }

    vkUpdateDescriptorSets(device, ArrayLen(writes), writes, 0, NULL);
    
    ArraySetLength(writes, 0);
}

void R_CreateDescriptorSets(VkDevice device, R_VK_DescriptorSet **sets, size_t setCount, VkDescriptorPool pool) {
    for (size_t i = 0; i < setCount; ++i) {
        VkDescriptorSetAllocateInfo allocInfo = {
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
            .descriptorPool = pool,
            .descriptorSetCount = 1,
            .pSetLayouts = &sets[i]->layout,
        };

        if (vkAllocateDescriptorSets(device, &allocInfo, &sets[i]->set) != VK_SUCCESS) {
            printf("Failed to allocate descriptor sets!\n");
            DebugBreak();
        }
    }
    
    /* R_UpdateDescriptorSets(device, sets, setCount); */
}

