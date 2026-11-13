#include "VkShaderManifest.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
#include <span>
#include <spirv_cross/spirv_cross.hpp>
#include <stdexcept>
#include <vector>

#include "Core/Logger.h"
#include "Core/Types.h"
#include "Graphics/Renderer/Shader.h"

namespace SnowEngine {
std::optional<ShaderStage>
GetStageFromExtension(std::string_view ext) noexcept {
    if (ext == ".vert")
        return ShaderStage::Vertex;
    if (ext == ".tesc")
        return ShaderStage::TessControl;
    if (ext == ".tese")
        return ShaderStage::TessEvaluation;
    if (ext == ".geom")
        return ShaderStage::Geometry;
    if (ext == ".frag")
        return ShaderStage::Fragment;
    if (ext == ".comp")
        return ShaderStage::Compute;
    if (ext == ".task")
        return ShaderStage::Task;
    if (ext == ".mesh")
        return ShaderStage::Mesh;
    if (ext == ".rgen")
        return ShaderStage::RayGen;
    if (ext == ".rchit")
        return ShaderStage::RayClosestHit;
    if (ext == ".rmiss")
        return ShaderStage::RayMiss;
    if (ext == ".rahit")
        return ShaderStage::RayAnyHit;
    if (ext == ".rint")
        return ShaderStage::RayIntersection;
    if (ext == ".rcall")
        return ShaderStage::RayCallable;
    return std::nullopt;
}

std::optional<ShaderStage> GetShaderStage(spv::ExecutionModel model) noexcept {
    switch (model) {
    case spv::ExecutionModelVertex:
        return ShaderStage::Vertex;
    case spv::ExecutionModelTessellationControl:
        return ShaderStage::TessControl;
    case spv::ExecutionModelTessellationEvaluation:
        return ShaderStage::TessEvaluation;
    case spv::ExecutionModelGeometry:
        return ShaderStage::Geometry;
    case spv::ExecutionModelFragment:
        return ShaderStage::Fragment;
    case spv::ExecutionModelGLCompute:
    case spv::ExecutionModelKernel:
        return ShaderStage::Compute;
    case spv::ExecutionModelTaskEXT:
    case spv::ExecutionModelTaskNV:
        return ShaderStage::Task;
    case spv::ExecutionModelMeshEXT:
    case spv::ExecutionModelMeshNV:
        return ShaderStage::Mesh;
    case spv::ExecutionModelRayGenerationKHR:
        return ShaderStage::RayGen;
    case spv::ExecutionModelIntersectionKHR:
        return ShaderStage::RayIntersection;
    case spv::ExecutionModelAnyHitKHR:
        return ShaderStage::RayAnyHit;
    case spv::ExecutionModelClosestHitKHR:
        return ShaderStage::RayClosestHit;
    case spv::ExecutionModelMissKHR:
        return ShaderStage::RayMiss;
    case spv::ExecutionModelCallableKHR:
        return ShaderStage::RayCallable;
    default:
        return std::nullopt;
    }
}

ImageDimension GetImageDimension(spv::Dim dim) {
    switch (dim) {
    case spv::Dim1D:
        return ImageDimension::Dim1D;
    case spv::Dim2D:
        return ImageDimension::Dim2D;
    case spv::Dim3D:
        return ImageDimension::Dim3D;
    case spv::DimCube:
        return ImageDimension::Cube;
    case spv::DimBuffer:
        return ImageDimension::Buffer;
    default:
        LOG_ERROR("Unknown SPIR-V image dimension: {}", static_cast<u32>(dim));
        return ImageDimension::Undefined;
    }
}

ImageFormat GetImageFormat(spv::ImageFormat format) {
    switch (format) {
    case spv::ImageFormatRgba32f:
        return ImageFormat::R32G32B32A32_SFLOAT;
    case spv::ImageFormatRgba16f:
        return ImageFormat::R16G16B16A16_SFLOAT;
    case spv::ImageFormatRgba16:
        return ImageFormat::R16G16B16A16_UNORM;
    case spv::ImageFormatRgba16ui:
        return ImageFormat::R16G16B16A16_UINT;
    case spv::ImageFormatRgba8:
        return ImageFormat::R8G8B8A8_UNORM;
    case spv::ImageFormatR11fG11fB10f:
        return ImageFormat::R11G11B10_UFLOAT;
    case spv::ImageFormatRg16f:
        return ImageFormat::R16G16_SFLOAT;
    case spv::ImageFormatR16f:
        return ImageFormat::R16_SFLOAT;
    case spv::ImageFormatR32f:
        return ImageFormat::R32_SFLOAT;
    case spv::ImageFormatR32ui:
        return ImageFormat::R32_UINT;
    case spv::ImageFormatR32i:
        return ImageFormat::R32_SINT;
    case spv::ImageFormatRgba32ui:
        return ImageFormat::R32G32B32A32_UINT;
    case spv::ImageFormatRgba32i:
        return ImageFormat::R32G32B32A32_SINT;
    case spv::ImageFormatR8:
        return ImageFormat::R8_UNORM;
    case spv::ImageFormatR8ui:
        return ImageFormat::R8_UINT;
    default:
        return ImageFormat::Undefined;
    }
}

ImageFormat GetVertexFormat(const spirv_cross::SPIRType &type) {
    const u32 vec = type.vecsize;

    if (type.basetype == spirv_cross::SPIRType::Float) {
        if (type.width == 16) {
            if (vec == 1)
                return ImageFormat::R16_SFLOAT;
            if (vec == 2)
                return ImageFormat::R16G16_SFLOAT;
            if (vec == 3)
                return ImageFormat::R16G16B16_SFLOAT;
            if (vec == 4)
                return ImageFormat::R16G16B16A16_SFLOAT;
        } else if (type.width == 32) {
            if (vec == 1)
                return ImageFormat::R32_SFLOAT;
            if (vec == 2)
                return ImageFormat::R32G32_SFLOAT;
            if (vec == 3)
                return ImageFormat::R32G32B32_SFLOAT;
            if (vec == 4)
                return ImageFormat::R32G32B32A32_SFLOAT;
        }
    } else if (type.basetype == spirv_cross::SPIRType::UInt) {
        if (type.width == 8 && vec == 1)
            return ImageFormat::R8_UINT;
        if (type.width == 32) {
            if (vec == 1)
                return ImageFormat::R32_UINT;
            if (vec == 2)
                return ImageFormat::R32G32_UINT;
            if (vec == 3)
                return ImageFormat::R32G32B32_UINT;
            if (vec == 4)
                return ImageFormat::R32G32B32A32_UINT;
        }
    } else if (type.basetype == spirv_cross::SPIRType::Int) {
        if (type.width == 32) {
            if (vec == 1)
                return ImageFormat::R32_SINT;
            if (vec == 2)
                return ImageFormat::R32G32_SINT;
            if (vec == 3)
                return ImageFormat::R32G32B32_SINT;
            if (vec == 4)
                return ImageFormat::R32G32B32A32_SINT;
        }
    }

    return ImageFormat::Undefined;
}

u32 GetTypeSize(const spirv_cross::SPIRType &type) {
    return (type.width / 8) * type.vecsize * type.columns;
}

u32 GetArrayCount(const spirv_cross::SPIRType &type) {
    if (type.array.empty()) {
        return 1;
    }

    if (!type.array_size_literal.empty() && type.array_size_literal[0] &&
        type.array[0] == 0) {
        return 0;
    }
    u32 total = 1;
    for (u32 dim : type.array) {
        if (dim == 0)
            return 0;
        total *= dim;
    }
    return total;
}

ImageData ExtractImageData(const spirv_cross::SPIRType &baseType) {
    ImageData img{};
    img.Dimension = GetImageDimension(baseType.image.dim);
    img.IsArray = baseType.image.arrayed;
    img.IsMultisampled = baseType.image.ms;
    img.Format = GetImageFormat(baseType.image.format);
    return img;
}
ShaderEntryPoint CreateShaderEntryPoint(spirv_cross::Compiler &comp,
                                        std::span<const u32> spirv,
                                        const std::string &entryPointName,
                                        spv::ExecutionModel executionModel,
                                        ShaderStage expectedStage) {
    comp.set_entry_point(entryPointName, executionModel);

    const auto entryPoints = comp.get_entry_points_and_stages();
    if (entryPoints.empty()) {
        LOG_WARNING("SPIR-V bytecode contains no entry points");
        return {};
    }

    const spirv_cross::EntryPoint *targetEp = nullptr;
    for (const auto &ep : entryPoints) {
        const bool nameMatches = (ep.name == entryPointName);
        if (nameMatches) {
            targetEp = &ep;
            break;
        }
    }
    if (!targetEp && entryPoints.size() == 1) {
        targetEp = &entryPoints[0];
    }
    if (!targetEp) {
        LOG_WARNING("Requested entry point not found in SPIR-V: {}",
                    entryPointName);
        return {};
    }

    comp.set_entry_point(targetEp->name, targetEp->execution_model);

    ShaderEntryPoint out{};
    out.Stage = expectedStage;
    out.EntryPoint = entryPointName;
    out.Bytecode.assign(spirv.begin(), spirv.end());

    const auto activeVars = comp.get_active_interface_variables();
    const spirv_cross::ShaderResources resources =
        comp.get_shader_resources(activeVars);
    auto addBufferResource = [&](const spirv_cross::Resource &res,
                                 ResourceType type) {
        const auto &handleType = comp.get_type(res.type_id);
        const auto &baseType = comp.get_type(res.base_type_id);

        ShaderResource entry{};
        entry.Name = comp.get_name(res.base_type_id);
        if (entry.Name.empty())
            entry.Name = res.name;
        if (entry.Name.empty())
            entry.Name = comp.get_fallback_name(res.id);
        entry.Set = comp.get_decoration(res.id, spv::DecorationDescriptorSet);
        entry.Binding = comp.get_decoration(res.id, spv::DecorationBinding);
        entry.Type = type;
        entry.Count = GetArrayCount(handleType);
        entry.ByteSize =
            static_cast<u32>(comp.get_declared_struct_size(baseType));

        if (type == ResourceType::Uniform) {
            entry.Access = AccessFlags::Read;
        } else {
            const spirv_cross::Bitset flags =
                comp.get_buffer_block_flags(res.id);
            const bool nonWritable = flags.get(spv::DecorationNonWritable);
            const bool nonReadable = flags.get(spv::DecorationNonReadable);
            if (!nonReadable)
                entry.Access = entry.Access | AccessFlags::Read;
            if (!nonWritable)
                entry.Access = entry.Access | AccessFlags::Write;
        }

        out.Resources.push_back(std::move(entry));
    };

    auto addOpaqueResource = [&](const spirv_cross::Resource &res,
                                 ResourceType type,
                                 bool isStorageImage = false) {
        const auto &handleType = comp.get_type(res.type_id);
        const auto &baseType = comp.get_type(res.base_type_id);

        ShaderResource entry{};
        entry.Name =
            !res.name.empty() ? res.name : comp.get_fallback_name(res.id);
        entry.Set = comp.get_decoration(res.id, spv::DecorationDescriptorSet);
        entry.Binding = comp.get_decoration(res.id, spv::DecorationBinding);
        entry.Type = type;
        entry.Count = GetArrayCount(handleType);

        if (type == ResourceType::CombinedImageSampler ||
            type == ResourceType::SampledImage ||
            type == ResourceType::StorageImage) {
            entry.Image = ExtractImageData(baseType);
        }

        if (isStorageImage) {
            const bool nonWritable =
                comp.has_decoration(res.id, spv::DecorationNonWritable);
            const bool nonReadable =
                comp.has_decoration(res.id, spv::DecorationNonReadable);
            if (!nonReadable)
                entry.Access = entry.Access | AccessFlags::Read;
            if (!nonWritable)
                entry.Access = entry.Access | AccessFlags::Write;
        } else {
            entry.Access = AccessFlags::Read;
        }

        out.Resources.push_back(std::move(entry));
    };

    for (const auto &ubo : resources.uniform_buffers)
        addBufferResource(ubo, ResourceType::Uniform);
    for (const auto &ssbo : resources.storage_buffers)
        addBufferResource(ssbo, ResourceType::StorageBuffer);
    for (const auto &cis : resources.sampled_images)
        addOpaqueResource(cis, ResourceType::CombinedImageSampler);
    for (const auto &tex : resources.separate_images)
        addOpaqueResource(tex, ResourceType::SampledImage);
    for (const auto &smp : resources.separate_samplers)
        addOpaqueResource(smp, ResourceType::Sampler);
    for (const auto &img : resources.storage_images)
        addOpaqueResource(img, ResourceType::StorageImage, true);
    for (const auto &as : resources.acceleration_structures)
        addOpaqueResource(as, ResourceType::AccelerationStructure);

    for (const auto &pc : resources.push_constant_buffers) {
        const auto &baseType = comp.get_type(pc.base_type_id);
        const u32 declaredSize =
            static_cast<u32>(comp.get_declared_struct_size(baseType));
        const u32 offset = comp.type_struct_member_offset(baseType, 0);

        std::string pushConstantName = comp.get_name(pc.base_type_id);
        if (pushConstantName.empty())
            pushConstantName = pc.name;
        if (pushConstantName.empty())
            pushConstantName = "PushConstants";

        out.PushConstants.push_back(PushConstant{
            .Name = std::move(pushConstantName),
            .Offset = offset,
            .Size = declaredSize - offset,
        });
    }

    for (const auto &sc : comp.get_specialization_constants()) {
        const auto &constant = comp.get_constant(sc.id);
        const auto &constType = comp.get_type(constant.constant_type);
        const u32 byteSize = constType.width / 8;

        u64 defaultBits = 0;
        if (byteSize == 4) {
            const u32 val = constant.scalar();
            std::memcpy(&defaultBits, &val, sizeof(u32));
        } else if (byteSize == 8) {
            defaultBits = constant.scalar_u64();
        }

        out.SpecializationConstants.push_back(SpecializationConstant{
            .Name = comp.get_name(sc.id),
            .ID = sc.constant_id,
            .Size = byteSize,
            .DefaultValue = defaultBits,
        });
    }

    const spirv_cross::Bitset execModes = comp.get_execution_mode_bitset();

    auto getLocalSize = [&]() -> std::array<u32, 3> {
        return {
            comp.get_execution_mode_argument(spv::ExecutionModeLocalSize, 0),
            comp.get_execution_mode_argument(spv::ExecutionModeLocalSize, 1),
            comp.get_execution_mode_argument(spv::ExecutionModeLocalSize, 2),
        };
    };

    switch (out.Stage) {
    case ShaderStage::Vertex: {
        VertexInfo info{};
        for (const auto &inVar : resources.stage_inputs) {
            if (comp.has_decoration(inVar.id, spv::DecorationBuiltIn))
                continue;
            const auto &type = comp.get_type(inVar.type_id);
            info.Attributes.push_back(VertexAttribute{
                .Location =
                    comp.get_decoration(inVar.id, spv::DecorationLocation),
                .Format = GetVertexFormat(type),
                .ByteSize = GetTypeSize(type),
                .Name = inVar.name,
            });
        }
        std::sort(info.Attributes.begin(), info.Attributes.end(),
                  [](const auto &a, const auto &b) {
                      return a.Location < b.Location;
                  });
        out.StageSpecificInfo = std::move(info);
        break;
    }

    case ShaderStage::Fragment: {
        FragmentInfo info{};
        info.EarlyFragmentTests =
            execModes.get(spv::ExecutionModeEarlyFragmentTests);

        if (execModes.get(spv::ExecutionModeDepthReplacing))
            info.DepthWriteMode = DepthMode::DepthReplacing;
        else if (execModes.get(spv::ExecutionModeDepthGreater))
            info.DepthWriteMode = DepthMode::DepthGreater;
        else if (execModes.get(spv::ExecutionModeDepthLess))
            info.DepthWriteMode = DepthMode::DepthLess;
        else if (execModes.get(spv::ExecutionModeDepthUnchanged))
            info.DepthWriteMode = DepthMode::DepthUnchanged;

        for (const auto &cap : comp.get_declared_capabilities()) {
            if (cap == spv::CapabilityDemoteToHelperInvocation) {
                info.DiscardEnabled = true;
            }
        }

        for (const auto &outVar : resources.stage_outputs) {
            if (comp.has_decoration(outVar.id, spv::DecorationBuiltIn))
                continue;
            const auto &type = comp.get_type(outVar.type_id);
            info.RenderTargets.push_back(RenderTargetInfo{
                .Location =
                    comp.get_decoration(outVar.id, spv::DecorationLocation),
                .Format = GetVertexFormat(type),
                .Name = outVar.name,
            });
        }
        std::sort(info.RenderTargets.begin(), info.RenderTargets.end(),
                  [](const auto &a, const auto &b) {
                      return a.Location < b.Location;
                  });
        out.StageSpecificInfo = std::move(info);
        break;
    }

    case ShaderStage::Compute: {
        const auto [x, y, z] = getLocalSize();
        out.StageSpecificInfo = ComputeInfo{
            .LocalSizeX = std::max(1u, x),
            .LocalSizeY = std::max(1u, y),
            .LocalSizeZ = std::max(1u, z),
        };
        break;
    }

    case ShaderStage::Task: {
        const auto [x, y, z] = getLocalSize();
        u32 payloadSize = 0;
        for (const auto &varId : activeVars) {
            if (comp.get_storage_class(varId) ==
                spv::StorageClassTaskPayloadWorkgroupEXT) {
                const auto &varType = comp.get_type_from_variable(varId);
                payloadSize = std::max(
                    payloadSize,
                    static_cast<u32>(comp.get_declared_struct_size(varType)));
            }
        }
        out.StageSpecificInfo = TaskInfo{
            .LocalSizeX = std::max(1u, x),
            .LocalSizeY = std::max(1u, y),
            .LocalSizeZ = std::max(1u, z),
            .TaskPayloadByteSize = payloadSize,
        };
        break;
    }

    case ShaderStage::Mesh: {
        const auto [x, y, z] = getLocalSize();
        u32 payloadSize = 0;
        for (const auto &varId : activeVars) {
            if (comp.get_storage_class(varId) ==
                spv::StorageClassTaskPayloadWorkgroupEXT) {
                const auto &varType = comp.get_type_from_variable(varId);
                payloadSize = std::max(
                    payloadSize,
                    static_cast<u32>(comp.get_declared_struct_size(varType)));
            }
        }

        Topology outTopo = Topology::Triangles;
        if (execModes.get(spv::ExecutionModeOutputPoints))
            outTopo = Topology::Points;
        else if (execModes.get(spv::ExecutionModeOutputLinesEXT))
            outTopo = Topology::Lines;

        out.StageSpecificInfo = MeshInfo{
            .LocalSizeX = std::max(1u, x),
            .LocalSizeY = std::max(1u, y),
            .LocalSizeZ = std::max(1u, z),
            .TaskPayloadByteSize = payloadSize,
            .MaxVertices = comp.get_execution_mode_argument(
                spv::ExecutionModeOutputVertices, 0),
            .MaxPrimitives = comp.get_execution_mode_argument(
                spv::ExecutionModeOutputPrimitivesEXT, 0),
            .OutputTopology = outTopo,
        };
        break;
    }

    case ShaderStage::TessControl: {
        out.StageSpecificInfo = TesselationControlInfo{
            .PatchControlPoints = comp.get_execution_mode_argument(
                spv::ExecutionModeOutputVertices, 0),
        };
        break;
    }

    case ShaderStage::TessEvaluation: {
        TesselationEvaluationInfo info{};
        if (execModes.get(spv::ExecutionModeQuads))
            info.InputTopology = Topology::Quads;
        else if (execModes.get(spv::ExecutionModeIsolines))
            info.InputTopology = Topology::Isolines;
        else
            info.InputTopology = Topology::Triangles;

        if (execModes.get(spv::ExecutionModeSpacingFractionalEven))
            info.Spacing = TesselationSpacing::FractionalEven;
        else if (execModes.get(spv::ExecutionModeSpacingFractionalOdd))
            info.Spacing = TesselationSpacing::FractionalOdd;
        else
            info.Spacing = TesselationSpacing::Equal;

        info.Winding = execModes.get(spv::ExecutionModeVertexOrderCw)
                           ? WindingOrder::Clockwise
                           : WindingOrder::CounterClockwise;
        out.StageSpecificInfo = info;
        break;
    }

    case ShaderStage::Geometry: {
        GeometryInfo info{};
        if (execModes.get(spv::ExecutionModeInputPoints))
            info.InputTopology = Topology::Points;
        else if (execModes.get(spv::ExecutionModeInputLines))
            info.InputTopology = Topology::Lines;
        else if (execModes.get(spv::ExecutionModeInputLinesAdjacency))
            info.InputTopology = Topology::LinesAdjacency;
        else if (execModes.get(spv::ExecutionModeInputTrianglesAdjacency))
            info.InputTopology = Topology::TrianglesAdjacency;
        else
            info.InputTopology = Topology::Triangles;

        if (execModes.get(spv::ExecutionModeOutputPoints))
            info.OutputTopology = Topology::Points;
        else if (execModes.get(spv::ExecutionModeOutputLineStrip))
            info.OutputTopology = Topology::LineStrip;
        else
            info.OutputTopology = Topology::TriangleStrip;

        info.MaxOutputVertices = comp.get_execution_mode_argument(
            spv::ExecutionModeOutputVertices, 0);
        info.Invocations = execModes.get(spv::ExecutionModeInvocations)
                               ? comp.get_execution_mode_argument(
                                     spv::ExecutionModeInvocations, 0)
                               : 1u;
        out.StageSpecificInfo = info;
        break;
    }

    case ShaderStage::RayGen:
    case ShaderStage::RayClosestHit:
    case ShaderStage::RayMiss:
    case ShaderStage::RayAnyHit:
    case ShaderStage::RayIntersection:
    case ShaderStage::RayCallable: {
        RayTracingInfo info{};
        for (const auto &varId : activeVars) {
            const auto storage = comp.get_storage_class(varId);
            const auto &varType = comp.get_type_from_variable(varId);
            const u32 size =
                (varType.basetype == spirv_cross::SPIRType::Struct)
                    ? static_cast<u32>(comp.get_declared_struct_size(varType))
                    : GetTypeSize(varType);

            if (storage == spv::StorageClassRayPayloadKHR ||
                storage == spv::StorageClassIncomingRayPayloadKHR) {
                info.RayPayloadSize = std::max(info.RayPayloadSize, size);
            } else if (storage == spv::StorageClassHitAttributeKHR) {
                info.RayAttributeSize = std::max(info.RayAttributeSize, size);
            } else if (storage == spv::StorageClassCallableDataKHR ||
                       storage == spv::StorageClassIncomingCallableDataKHR) {
                info.CallableDataSize = std::max(info.CallableDataSize, size);
            }
        }
        out.StageSpecificInfo = info;
        break;
    }
    }

    return out;
}

ShaderManifest VkShaderManifest::Create(const std::string &path, u64 sourceHash,
                                        std::span<const u32> bytecode) {
    spirv_cross::Compiler comp(bytecode.data(), bytecode.size());
    const auto entryPoints = comp.get_entry_points_and_stages();

    if (entryPoints.empty()) {
        LOG_WARNING("SPIR-V bytecode contains no entry points: {}", path);
        return {};
    }

    ShaderManifest manifest{};
    manifest.Path = path;
    manifest.Hash = sourceHash;
    manifest.EntryPoints.reserve(entryPoints.size());

    const auto fileExtension = std::filesystem::path(path).extension().string();
    const std::optional<ShaderStage> extensionStage =
        GetStageFromExtension(fileExtension);

    for (const auto &ep : entryPoints) {
        const std::optional<ShaderStage> epStage =
            GetShaderStage(ep.execution_model);
        if (!epStage.has_value()) {
            LOG_WARNING(
                "Unable to determine shader stage from SPIR-V execution model "
                "in: {}",
                path);
            return {};
        }

        if (extensionStage.has_value() && *epStage != *extensionStage) {
            LOG_WARNING(
                "SPIR-V entry point stage ({}) does not match file extension "
                "stage ({}) in: {}",
                static_cast<u32>(*epStage), static_cast<u32>(*extensionStage),
                path);
            continue;
        }

        manifest.EntryPoints.push_back(CreateShaderEntryPoint(
            comp, bytecode, ep.name, ep.execution_model, *epStage));
    }

    if (manifest.EntryPoints.empty()) {
        LOG_WARNING(
            "No SPIR-V entry points matched the expected stage for file: {}",
            path);
        return {};
    }

    return manifest;
}
} // namespace SnowEngine