#include "VkShader.h"

#include <fstream>
#include <shaderc/shaderc.hpp>

namespace SnowEngine {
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

std::string readFile(const std::string &filePath) {
    std::ifstream file(filePath, std::ios::ate | std::ios::binary);
    if (!file.is_open()) {
        LOG_ERROR("Failed to open shader file: " + filePath);
        return "";
    }

    size_t fileSize = static_cast<size_t>(file.tellg());
    std::string buffer(fileSize, '\0');
    file.seekg(0);
    file.read(buffer.data(), fileSize);
    file.close();

    return buffer;
}

VkShader::VkShader(const std::string &filePath, VkCore *vkCore,
                   VkShaderStageFlagBits stage, const std::string &entryPoint)
    : mVkCore(vkCore), mStage(stage), mEntryPoint(entryPoint) {
    shaderc_shader_kind shaderKind = getShadercShaderKind(stage);
    std::vector<uint32_t> bytecode = CompileShader(filePath, stage);
    CreateShaderModule(bytecode);
}

VkShader::~VkShader() {
    vkDestroyShaderModule(mVkCore->Device(), mShaderModule, nullptr);
}

VkPipelineShaderStageCreateInfo
VkShader::PipelineShaderStageCreateInfo() const {
    VkPipelineShaderStageCreateInfo shaderStageInfo{};
    shaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    shaderStageInfo.stage = mStage;
    shaderStageInfo.module = mShaderModule;
    shaderStageInfo.pName = mEntryPoint.c_str();

    return shaderStageInfo;
}

std::vector<uint32_t> VkShader::CompileShader(const std::string &filePath,
                                              VkShaderStageFlagBits stage) {
    shaderc::Compiler compiler;

    std::string sourceCode = readFile(filePath);
    if (sourceCode.empty()) {
        LOG_WARNING("Shader source code is empty for file: " + filePath);
        return std::vector<uint32_t>();
    }

    shaderc::CompileOptions options;
    options.SetTargetEnvironment(shaderc_target_env_vulkan,
                                 shaderc_env_version_vulkan_1_2);
    options.SetOptimizationLevel(shaderc_optimization_level_performance);

    shaderc::CompilationResult result = compiler.CompileGlslToSpv(
        sourceCode, getShadercShaderKind(stage), filePath.c_str(),
        mEntryPoint.c_str(), options);

    if (result.GetCompilationStatus() != shaderc_compilation_status_success) {
        LOG_WARNING("Shader compilation failed for file: " + filePath +
                    "\nError: " + result.GetErrorMessage());
        return std::vector<uint32_t>();
    }

    const uint32_t *spirvData = result.cbegin();
    size_t spirvSize = result.cend() - result.cbegin();
    return std::vector<uint32_t>(spirvData, spirvData + spirvSize);
}

void VkShader::CreateShaderModule(const std::vector<uint32_t> &bytecode) {
    VkShaderModuleCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    createInfo.codeSize = bytecode.size() * sizeof(uint32_t);
    createInfo.pCode = reinterpret_cast<const uint32_t *>(bytecode.data());

    VK_CHECK(vkCreateShaderModule(mVkCore->Device(), &createInfo, nullptr,
                                  &mShaderModule));
}
} // namespace SnowEngine