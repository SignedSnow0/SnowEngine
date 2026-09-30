#include "VkShader.h"

#include <fstream>

#include <shaderc/shaderc.hpp>
#include <spirv_cross/spirv_glsl.hpp>

#include "RHI/VkCore.h"

namespace SnowEngine::Vulkan {
shaderc_shader_kind getShadercShaderKind(VkShaderStageFlagBits stage) {
    switch (stage) {
    case VK_SHADER_STAGE_VERTEX_BIT:
        return shaderc_glsl_vertex_shader;
    case VK_SHADER_STAGE_FRAGMENT_BIT:
        return shaderc_glsl_fragment_shader;
    case VK_SHADER_STAGE_COMPUTE_BIT:
        return shaderc_glsl_compute_shader;
    case VK_SHADER_STAGE_GEOMETRY_BIT:
        return shaderc_glsl_geometry_shader;
    case VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT:
        return shaderc_glsl_tess_control_shader;
    case VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT:
        return shaderc_glsl_tess_evaluation_shader;
    case VK_SHADER_STAGE_RAYGEN_BIT_KHR:
        return shaderc_glsl_raygen_shader;
    case VK_SHADER_STAGE_ANY_HIT_BIT_KHR:
        return shaderc_glsl_anyhit_shader;
    case VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR:
        return shaderc_glsl_closesthit_shader;
    case VK_SHADER_STAGE_MISS_BIT_KHR:
        return shaderc_glsl_miss_shader;
    case VK_SHADER_STAGE_INTERSECTION_BIT_KHR:
        return shaderc_glsl_intersection_shader;
    case VK_SHADER_STAGE_CALLABLE_BIT_KHR:
        return shaderc_glsl_callable_shader;
    case VK_SHADER_STAGE_TASK_BIT_NV:
        return shaderc_glsl_task_shader;
    case VK_SHADER_STAGE_MESH_BIT_NV:
        return shaderc_glsl_mesh_shader;
    default:
        LOG_WARNING("Unknown shader stage, defaulting to infer from source");
        return shaderc_glsl_infer_from_source;
    }
}

// TODO: Create utils file
std::string readFile(const std::string &filePath) {
    std::ifstream file(filePath, std::ios::ate | std::ios::binary);
    if (!file.is_open()) {
        LOG_ERROR("Failed to open shader file: {}", filePath);
        return "";
    }

    size_t fileSize = static_cast<size_t>(file.tellg());
    std::string buffer(fileSize, '\0');
    file.seekg(0);
    file.read(buffer.data(), fileSize);
    file.close();

    return buffer;
}

VkShader *VkShader::Create(std::shared_ptr<VkCore> vkCore,
                           const std::string &filePath,
                           VkShaderStageFlagBits stage,
                           const std::string &entryPoint) {
    shaderc_shader_kind shaderKind = getShadercShaderKind(stage);
    std::vector<u32> bytecode = CompileShader(filePath, stage, entryPoint);
    if (bytecode.empty()) {
        return nullptr;
    }

    VkShader *shader = new VkShader();
    shader->mVkCore = vkCore;
    shader->mStage = stage;
    shader->mEntryPoint = entryPoint;

    shader->CreateShaderModule(bytecode);
    shader->CreateDescriptorSetLayoutBindings(bytecode);
    return shader;
}

VkShader::~VkShader() {
    vkDestroyShaderModule(mVkCore->GetDevice(), mShaderModule, nullptr);
}

VkPipelineShaderStageCreateInfo
VkShader::GetPipelineShaderStageCreateInfo() const {
    VkPipelineShaderStageCreateInfo shaderStageInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
        .stage = mStage,
        .module = mShaderModule,
        .pName = mEntryPoint.c_str(),
    };

    return shaderStageInfo;
}

std::vector<u32> VkShader::CompileShader(const std::string &filePath,
                                         VkShaderStageFlagBits stage,
                                         const std::string &entryPoint) {
    shaderc::Compiler compiler;

    std::string sourceCode = readFile(filePath);
    if (sourceCode.empty()) {
        LOG_WARNING("Shader file not found: {}", filePath);
        return std::vector<u32>();
    }

    shaderc::CompileOptions options;
    options.SetTargetEnvironment(shaderc_target_env_vulkan,
                                 shaderc_env_version_vulkan_1_4);

    shaderc::CompilationResult result = compiler.CompileGlslToSpv(
        sourceCode, getShadercShaderKind(stage), filePath.c_str(),
        entryPoint.c_str(), options);

    if (result.GetCompilationStatus() != shaderc_compilation_status_success) {
        LOG_WARNING("Shader compilation failed for file: {}\n\t Error: {}",
                    filePath, result.GetErrorMessage());
        return std::vector<u32>();
    }

    const u32 *spirvData = result.cbegin();
    size_t spirvSize = result.cend() - result.cbegin();
    return std::vector<u32>(spirvData, spirvData + spirvSize);
}

void VkShader::CreateShaderModule(const std::vector<u32> &bytecode) {
    VkShaderModuleCreateInfo createInfo{
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = bytecode.size() * sizeof(u32),
        .pCode = bytecode.data(),
    };

    VK_CHECK(vkCreateShaderModule(mVkCore->GetDevice(), &createInfo, nullptr,
                                  &mShaderModule));
}

void VkShader::CreateDescriptorSetLayoutBindings(
    const std::vector<u32> &bytecode) {
    spirv_cross::Compiler glslCompiler(bytecode);
    spirv_cross::ShaderResources resources =
        glslCompiler.get_shader_resources();

    std::vector<VkDescriptorSetLayoutBinding> bindings;
    for (const spirv_cross::Resource &resource : resources.storage_buffers) {
        u32 binding =
            glslCompiler.get_decoration(resource.id, spv::DecorationBinding);
        u32 set = glslCompiler.get_decoration(resource.id,
                                              spv::DecorationDescriptorSet);

        std::string resourceName = glslCompiler.get_name(resource.base_type_id);

        auto &type = glslCompiler.get_type(resource.type_id);

        u32 descriptorCount = 1;
        if (!type.array.empty()) {
            if (type.array[0] == 0 || !type.array_size_literal[0]) {
                descriptorCount = MaxBindlessDescriptorCount;
                mDescriptorBindingFlags[set][binding] =
                    VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT |
                    VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT;
            } else {
                descriptorCount = type.array[0];
            }
        }

        VkDescriptorSetLayoutBinding layoutBinding = {};
        layoutBinding.binding = binding;
        layoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        layoutBinding.descriptorCount = descriptorCount;
        layoutBinding.stageFlags = mStage;
        bindings.push_back(layoutBinding);

        mDescriptorSetLayoutBindings[set][binding] = layoutBinding;
        mBindingMap[resourceName] = {set, binding};
    }

    for (const spirv_cross::Resource &resource : resources.sampled_images) {
        u32 binding =
            glslCompiler.get_decoration(resource.id, spv::DecorationBinding);
        u32 set = glslCompiler.get_decoration(resource.id,
                                              spv::DecorationDescriptorSet);

        std::string resourceName = glslCompiler.get_name(resource.id);

        auto &type = glslCompiler.get_type(resource.type_id);

        u32 descriptorCount = 1;
        if (!type.array.empty()) {
            if (type.array[0] == 0 || !type.array_size_literal[0]) {
                descriptorCount = MaxBindlessDescriptorCount;
                mDescriptorBindingFlags[set][binding] =
                    VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT |
                    VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT;
            } else {
                descriptorCount = type.array[0];
            }
        }

        VkDescriptorSetLayoutBinding layoutBinding = {};
        layoutBinding.binding = binding;
        layoutBinding.descriptorType =
            VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        layoutBinding.descriptorCount = descriptorCount;
        layoutBinding.stageFlags = mStage;
        bindings.push_back(layoutBinding);

        mDescriptorSetLayoutBindings[set][binding] = layoutBinding;
        mBindingMap[resourceName] = {set, binding};
    }

    for (const spirv_cross::Resource &resource : resources.uniform_buffers) {
        u32 binding =
            glslCompiler.get_decoration(resource.id, spv::DecorationBinding);
        u32 set = glslCompiler.get_decoration(resource.id,
                                              spv::DecorationDescriptorSet);

        std::string resourceName = glslCompiler.get_name(resource.base_type_id);

        auto &type = glslCompiler.get_type(resource.type_id);

        u32 descriptorCount = 1;
        if (!type.array.empty()) {
            if (type.array[0] == 0 || !type.array_size_literal[0]) {
                descriptorCount = MaxBindlessDescriptorCount;
                mDescriptorBindingFlags[set][binding] =
                    VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT |
                    VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT;
            } else {
                descriptorCount = type.array[0];
            }
        }

        VkDescriptorSetLayoutBinding layoutBinding = {};
        layoutBinding.binding = binding;
        layoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        layoutBinding.descriptorCount = descriptorCount;
        layoutBinding.stageFlags = mStage;
        bindings.push_back(layoutBinding);

        mDescriptorSetLayoutBindings[set][binding] = layoutBinding;
        mBindingMap[resourceName] = {set, binding};
    }

    for (const spirv_cross::Resource &resource : resources.storage_images) {
        u32 binding =
            glslCompiler.get_decoration(resource.id, spv::DecorationBinding);
        u32 set = glslCompiler.get_decoration(resource.id,
                                              spv::DecorationDescriptorSet);

        std::string resourceName = glslCompiler.get_name(resource.id);

        auto &type = glslCompiler.get_type(resource.type_id);

        u32 descriptorCount = 1;
        if (!type.array.empty()) {
            if (type.array[0] == 0 || !type.array_size_literal[0]) {
                descriptorCount = MaxBindlessDescriptorCount;
                mDescriptorBindingFlags[set][binding] =
                    VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT |
                    VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT;
            } else {
                descriptorCount = type.array[0];
            }
        }

        VkDescriptorSetLayoutBinding layoutBinding = {};
        layoutBinding.binding = binding;
        layoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
        layoutBinding.descriptorCount = descriptorCount;
        layoutBinding.stageFlags = mStage;
        bindings.push_back(layoutBinding);

        mDescriptorSetLayoutBindings[set][binding] = layoutBinding;
        mBindingMap[resourceName] = {set, binding};
    }

    for (const spirv_cross::Resource &resource :
         resources.acceleration_structures) {
        u32 binding =
            glslCompiler.get_decoration(resource.id, spv::DecorationBinding);
        u32 set = glslCompiler.get_decoration(resource.id,
                                              spv::DecorationDescriptorSet);

        std::string resourceName = glslCompiler.get_name(resource.id);

        VkDescriptorSetLayoutBinding layoutBinding = {};
        layoutBinding.binding = binding;
        layoutBinding.descriptorType =
            VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
        layoutBinding.descriptorCount = 1;
        layoutBinding.stageFlags = mStage;
        bindings.push_back(layoutBinding);

        mDescriptorSetLayoutBindings[set][binding] = layoutBinding;
        mBindingMap[resourceName] = {set, binding};
    }

    for (const spirv_cross::Resource &resource :
         resources.push_constant_buffers) {
        const spirv_cross::SPIRType &resourceType =
            glslCompiler.get_type(resource.base_type_id);
        u32 resourceSize = glslCompiler.get_declared_struct_size(resourceType);
        u32 offset = glslCompiler.type_struct_member_offset(resourceType, 0);

        std::string resourceName = glslCompiler.get_name(resource.base_type_id);

        VkPushConstantRange range{};
        range.stageFlags = mStage;
        range.offset = offset;
        range.size = resourceSize - offset;
        mPushConstantRanges[resourceName] = range;
    }
}
} // namespace SnowEngine::Vulkan