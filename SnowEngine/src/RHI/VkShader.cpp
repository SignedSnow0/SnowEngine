#include "VkShader.h"

#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string_view>
#include <unordered_set>

#include <shaderc/shaderc.hpp>

#include "Core/EnginePaths.h"
#include "RHI/VkCore.h"
#include "RHI/VkShaderManifest.h"

namespace SnowEngine::Vulkan {
namespace {
shaderc_shader_kind GetShadercShaderKind(VkShaderStageFlagBits stage) {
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
    case VK_SHADER_STAGE_TASK_BIT_EXT:
        return shaderc_glsl_task_shader;
    case VK_SHADER_STAGE_MESH_BIT_EXT:
        return shaderc_glsl_mesh_shader;
    default:
        LOG_WARNING("Unknown shader stage, defaulting to infer from source");
        return shaderc_glsl_infer_from_source;
    }
}

std::optional<ShaderStage> GetManifestStage(VkShaderStageFlagBits stage) {
    switch (stage) {
    case VK_SHADER_STAGE_VERTEX_BIT:
        return ShaderStage::Vertex;
    case VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT:
        return ShaderStage::TessControl;
    case VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT:
        return ShaderStage::TessEvaluation;
    case VK_SHADER_STAGE_GEOMETRY_BIT:
        return ShaderStage::Geometry;
    case VK_SHADER_STAGE_FRAGMENT_BIT:
        return ShaderStage::Fragment;
    case VK_SHADER_STAGE_COMPUTE_BIT:
        return ShaderStage::Compute;
    case VK_SHADER_STAGE_TASK_BIT_EXT:
        return ShaderStage::Task;
    case VK_SHADER_STAGE_MESH_BIT_EXT:
        return ShaderStage::Mesh;
    case VK_SHADER_STAGE_RAYGEN_BIT_KHR:
        return ShaderStage::RayGen;
    case VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR:
        return ShaderStage::RayClosestHit;
    case VK_SHADER_STAGE_MISS_BIT_KHR:
        return ShaderStage::RayMiss;
    case VK_SHADER_STAGE_ANY_HIT_BIT_KHR:
        return ShaderStage::RayAnyHit;
    case VK_SHADER_STAGE_INTERSECTION_BIT_KHR:
        return ShaderStage::RayIntersection;
    case VK_SHADER_STAGE_CALLABLE_BIT_KHR:
        return ShaderStage::RayCallable;
    default:
        return std::nullopt;
    }
}

VkDescriptorType GetDescriptorType(ResourceType type) {
    switch (type) {
    case ResourceType::Uniform:
        return VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    case ResourceType::StorageBuffer:
        return VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    case ResourceType::Sampler:
        return VK_DESCRIPTOR_TYPE_SAMPLER;
    case ResourceType::CombinedImageSampler:
        return VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    case ResourceType::SampledImage:
        return VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    case ResourceType::StorageImage:
        return VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    case ResourceType::AccelerationStructure:
        return VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
    }
    return VK_DESCRIPTOR_TYPE_MAX_ENUM;
}

const ShaderEntryPoint *FindEntryPoint(const ShaderManifest &manifest,
                                       ShaderStage stage,
                                       std::string_view entryPoint) {
    for (const ShaderEntryPoint &candidate : manifest.EntryPoints) {
        if (candidate.Stage == stage && candidate.EntryPoint == entryPoint) {
            return &candidate;
        }
    }

    for (const ShaderEntryPoint &candidate : manifest.EntryPoints) {
        if (candidate.Stage == stage) {
            return &candidate;
        }
    }

    return nullptr;
}

u64 HashSource(std::string_view source) {
    constexpr u64 offsetBasis = 14695981039346656037ull;
    constexpr u64 prime = 1099511628211ull;

    u64 hash = offsetBasis;
    for (const unsigned char byte : source) {
        hash ^= byte;
        hash *= prime;
    }
    return hash;
}

std::string ReadShaderText(const std::filesystem::path &path) {
    std::ifstream file(path, std::ios::ate | std::ios::binary);
    if (!file.is_open()) {
        return "";
    }
    const size_t size = static_cast<size_t>(file.tellg());
    std::string buf(size, '\0');
    file.seekg(0);
    file.read(buf.data(), static_cast<std::streamsize>(size));
    return buf;
}

// Resolves local #include directives relative to the requesting shader so
// shared structs (e.g. material.glsl) stay in a single source of truth.
class ShaderIncluder final : public shaderc::CompileOptions::IncluderInterface {
public:
    struct IncludePayload {
        std::string SourceName;
        std::string Content;
    };

    shaderc_include_result *GetInclude(const char *requestedSource,
                                       shaderc_include_type type,
                                       const char *requestingSource,
                                       size_t /*includeDepth*/) override {
        auto *result = new shaderc_include_result{};
        auto *payload = new IncludePayload{};

        std::filesystem::path resolved;
        if (type == shaderc_include_type_relative && requestingSource &&
            *requestingSource) {
            resolved =
                std::filesystem::path(requestingSource).parent_path() /
                requestedSource;
        } else {
            resolved = EnginePaths::Resolve(requestedSource);
        }

        std::error_code ec;
        if (!std::filesystem::exists(resolved, ec)) {
            payload->SourceName = "";
            payload->Content =
                std::string("Failed to open shader include: ") + resolved.string();
            result->source_name = payload->SourceName.c_str();
            result->source_name_length = 0;
            result->content = payload->Content.c_str();
            result->content_length = payload->Content.size();
            result->user_data = payload;
            return result;
        }

        payload->SourceName = resolved.lexically_normal().string();
        payload->Content = ReadShaderText(resolved);
        result->source_name = payload->SourceName.c_str();
        result->source_name_length = payload->SourceName.size();
        result->content = payload->Content.c_str();
        result->content_length = payload->Content.size();
        result->user_data = payload;
        return result;
    }

    void ReleaseInclude(shaderc_include_result *data) override {
        if (!data) {
            return;
        }
        delete static_cast<IncludePayload *>(data->user_data);
        delete data;
    }
};

// Recursively hashes a shader and any #include "..." files it depends on so
// editing material.glsl automatically invalidates cached SPIR-V artifacts.
u64 HashShaderWithIncludes(const std::filesystem::path &path,
                           const std::string &sourceCode,
                           std::unordered_set<std::string> &visited) {
    const std::string key = path.lexically_normal().string();
    if (!visited.insert(key).second) {
        return 0;
    }

    u64 hash = HashSource(sourceCode);
    size_t pos = 0;
    while ((pos = sourceCode.find("#include", pos)) != std::string::npos) {
        const size_t lineEnd = sourceCode.find('\n', pos);
        const size_t openQuote = sourceCode.find('"', pos);
        if (openQuote != std::string::npos &&
            (lineEnd == std::string::npos || openQuote < lineEnd)) {
            const size_t closeQuote = sourceCode.find('"', openQuote + 1);
            if (closeQuote != std::string::npos &&
                (lineEnd == std::string::npos || closeQuote < lineEnd)) {
                const std::string incRel =
                    sourceCode.substr(openQuote + 1, closeQuote - openQuote - 1);
                const std::filesystem::path incPath =
                    (path.parent_path() / incRel).lexically_normal();
                const std::string incCode = ReadShaderText(incPath);
                if (!incCode.empty()) {
                    hash ^= HashShaderWithIncludes(incPath, incCode, visited) +
                            0x9e3779b97f4a7c15ull + (hash << 6) + (hash >> 2);
                }
            }
        }
        pos = (lineEnd == std::string::npos) ? sourceCode.size() : lineEnd + 1;
    }
    return hash;
}
} // namespace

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
    const std::filesystem::path resolvedPath = EnginePaths::Resolve(filePath);
    const std::string resolvedStr = resolvedPath.string();
    const std::string sourceCode = readFile(resolvedStr);
    if (sourceCode.empty()) {
        return nullptr;
    }

    const std::filesystem::path cacheBase = GetShaderCacheBasePath(resolvedPath);
    std::unordered_set<std::string> visitedIncludes;
    const u64 sourceHash =
        HashShaderWithIncludes(resolvedPath, sourceCode, visitedIncludes);

    std::optional<ShaderManifest> manifest;
    if (IsShaderCacheUpToDate(resolvedPath, cacheBase)) {
        manifest = LoadShaderArtifacts(cacheBase, sourceHash);
    }

    if (!manifest.has_value()) {
        // Compile unoptimized SPIR-V for SPIRV-Cross reflection because
        // shaderc's performance optimizer strips OpName debug symbols, then
        // swap in the optimized SPIR-V bytecode for GPU execution & caching.
        const std::vector<u32> reflectionBytecode =
            CompileShader(resolvedStr, sourceCode, stage, entryPoint, false);
        if (reflectionBytecode.empty()) {
            return nullptr;
        }

        const std::vector<u32> optimizedBytecode =
            CompileShader(resolvedStr, sourceCode, stage, entryPoint, true);
        if (optimizedBytecode.empty()) {
            return nullptr;
        }

        manifest = VkShaderManifest::Create(resolvedStr, sourceHash,
                                            reflectionBytecode);
        if (manifest->EntryPoints.empty()) {
            return nullptr;
        }

        for (ShaderEntryPoint &ep : manifest->EntryPoints) {
            ep.Bytecode = optimizedBytecode;
        }

        LOG_TRACE("Compiled shader into cache: {}", cacheBase.string());
        if (!SaveShaderArtifacts(cacheBase, *manifest)) {
            LOG_WARNING("Failed to save shader artifacts for: {}", filePath);
        }
    }

    const std::optional<ShaderStage> manifestStage = GetManifestStage(stage);
    if (!manifestStage.has_value()) {
        LOG_ERROR("Unable to determine manifest stage for shader: {}",
                  filePath);
        return nullptr;
    }

    VkShader *shader = new VkShader();
    shader->mVkCore = vkCore;
    shader->mStage = stage;
    shader->mEntryPoint = entryPoint;
    shader->mShaderManifest = std::move(*manifest);

    const ShaderEntryPoint *entryPointInfo =
        FindEntryPoint(shader->mShaderManifest, *manifestStage, entryPoint);
    if (entryPointInfo == nullptr || entryPointInfo->Bytecode.empty()) {
        LOG_ERROR("Shader manifest has no entry point '{}' for stage in: {}",
                  entryPoint, filePath);
        delete shader;
        return nullptr;
    }

    shader->mEntryPoint = entryPointInfo->EntryPoint;
    shader->CreateShaderModule(entryPointInfo->Bytecode);
    shader->CreateDescriptorSetLayoutBindings();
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
                                         const std::string &sourceCode,
                                         VkShaderStageFlagBits stage,
                                         const std::string &entryPoint,
                                         b8 optimize) {
    static thread_local shaderc::Compiler compiler;

    shaderc::CompileOptions options;
    options.SetTargetEnvironment(shaderc_target_env_vulkan,
                                 shaderc_env_version_vulkan_1_4);
    options.SetOptimizationLevel(optimize
                                     ? shaderc_optimization_level_performance
                                     : shaderc_optimization_level_zero);
    options.SetIncluder(std::make_unique<ShaderIncluder>());

    shaderc::CompilationResult result = compiler.CompileGlslToSpv(
        sourceCode, GetShadercShaderKind(stage), filePath.c_str(),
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

void VkShader::CreateDescriptorSetLayoutBindings() {
    const std::optional<ShaderStage> manifestStage = GetManifestStage(mStage);
    if (!manifestStage.has_value()) {
        return;
    }

    const ShaderEntryPoint *entryPoint =
        FindEntryPoint(mShaderManifest, *manifestStage, mEntryPoint);
    if (entryPoint == nullptr) {
        LOG_WARNING("No manifest entry point found for shader: {}",
                    mShaderManifest.Path);
        return;
    }

    for (const ShaderResource &resource : entryPoint->Resources) {
        const VkDescriptorType descriptorType =
            GetDescriptorType(resource.Type);
        if (descriptorType == VK_DESCRIPTOR_TYPE_MAX_ENUM) {
            LOG_WARNING("Unsupported shader resource type for '{}' in: {}",
                        resource.Name, mShaderManifest.Path);
            continue;
        }

        u32 descriptorCount = resource.Count;
        if (descriptorCount == 0) {
            descriptorCount = MaxBindlessDescriptorCount;
            mDescriptorBindingFlags[resource.Set][resource.Binding] =
                VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT |
                VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT |
                VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT;
        }

        VkDescriptorSetLayoutBinding layoutBinding{};
        layoutBinding.binding = resource.Binding;
        layoutBinding.descriptorType = descriptorType;
        layoutBinding.descriptorCount = descriptorCount;
        layoutBinding.stageFlags = mStage;

        mDescriptorSetLayoutBindings[resource.Set][resource.Binding] =
            layoutBinding;
        mBindingMap[resource.Name] = {resource.Set, resource.Binding};
    }

    for (const PushConstant &pushConstant : entryPoint->PushConstants) {
        VkPushConstantRange range{};
        range.stageFlags = mStage;
        range.offset = pushConstant.Offset;
        range.size = pushConstant.Size;
        mPushConstantRanges[pushConstant.Name] = range;
    }
}
} // namespace SnowEngine::Vulkan
